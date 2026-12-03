#include "game/MirrorMouth.h"

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FirstPersonHide.h"
#include "game/GameTypes.h"
#include "game/HeadCull.h"
#include "game/MirrorMouthLogic.h"
#include "game/PlayerBody.h"
#include "game/PlayerHeadTrack.h"
#include "game/PlayerTeleport.h"
#include "platform/Win32Min.h"
#include "test/HandScriptRuntime.h"

namespace obvr::game {
namespace {

// The face's animation object (xOBSE's BSFaceGenAnimationData): its methods
// 0x1A and 0x1B, the phoneme's weight read and written, at +0x68 and +0x6C of
// its table (game/MirrorMouthLogic.h says where that comes from).
constexpr UInt32 kGetPhonemeSlot = 0x68;
constexpr UInt32 kSetPhonemeSlot = 0x6C;
// The FaceGen node's update 0x0055D4C0 and the morph 0x0055D1B0 it calls
// (OBNG re/functions/0x0055D4C0.md, step 9 and branch B25): after the menu-mode
// test (0x0055D856) `mov eax,[esp+8]` at 0x0055D858, the push and `mov ecx,ebp`,
// the call, and the base update from 0x0055D864. The call is looked for in
// those bytes, not assumed at one address.
constexpr UInt32 kFaceGenUpdate = 0x0055D4C0;
constexpr UInt32 kFaceGenMorph = 0x0055D1B0;
constexpr UInt32 kMorphCallFirst = 0x0055D858;
constexpr UInt32 kMorphCallEnd = 0x0055D864;
// The game's code: from the image's first section to past its last function
// (tools/oblivion-1.2.0.416-functions.tsv.gz ends at 0x00BAF2ED).
constexpr UInt32 kCodeFirst = 0x00401000;
constexpr UInt32 kCodeEnd = 0x00BB0000;
// How much of a FaceGen node's table is searched for the FaceGen update.
constexpr UInt32 kNodeTableSlots = 64;
// The cost line, every so many writes.
constexpr UInt32 kCostEvery = 90;

using GetPhonemeFn = float(__thiscall*)(void* face, UInt32 index);
// The keyframe's own write (BSFaceGenKeyframeMultiple, the setter's call).
using SetQuantityFn = void(__thiscall*)(void* keyframe, UInt32 index, float weight);
// How many bytes of each phoneme method are read for its keyframe and call.
constexpr UInt32 kPhonemeMethodBytes = 40;
using MorphFn = void(__thiscall*)(void* node, UInt32 changed);

bool Readable(UInt32 address) { return mem::LooksLikeObjectAddress(address); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }
bool InCode(UInt32 address) { return address >= kCodeFirst && address < kCodeEnd; }

struct Mouth {
	MirrorMouthState state;
	UInt32 checkedTable = 0;  // the face's table whose phoneme methods were checked
	bool tableInCode = false;
	PhonemeAccess access;     // where the weights go (MirrorMouthLogic.h PhonemeAccessFor)
	int morphKnown = -1;  // -1 not looked for, 0 not found, 1 found
	MirrorMouthRefusal said = MirrorMouthRefusal::Count;
	UInt32 linesLeft = 24;
	UInt32 writes = 0;
	double msSum = 0.0;
	double msWorst = 0.0;
	float openingSum = 0.0f;
};

Mouth& TheMouth() {
	static Mouth s_mouth;
	return s_mouth;
}

// The phoneme methods point into the game's code (asked once per table).
bool SlotsInCode(Mouth& m, UInt32 face) {
	const UInt32 table = Read(face);
	if (table != m.checkedTable) {
		m.checkedTable = table;
		const bool inCode =
			Readable(table) && InCode(Read(table + kGetPhonemeSlot)) && InCode(Read(table + kSetPhonemeSlot));
		m.access = inCode ? PhonemeAccessFor(ReadPhonemeMethod(reinterpret_cast<const UInt8*>(Read(table + kGetPhonemeSlot)),
		                                                       kPhonemeMethodBytes),
		                                     ReadPhonemeMethod(reinterpret_cast<const UInt8*>(Read(table + kSetPhonemeSlot)),
		                                                       kPhonemeMethodBytes))
		                  : PhonemeAccess{};
		m.tableInCode = inCode && m.access.valid;
		OBVR_LOG("Mirror mouth: the face's animation %08X, its table %08X - the phoneme methods %08X and %08X %s; the "
		         "weights written into its keyframe +0x%X (the getter's, the morph's), through its +0x%X",
		         face, table, Readable(table) ? Read(table + kGetPhonemeSlot) : 0,
		         Readable(table) ? Read(table + kSetPhonemeSlot) : 0,
		         !inCode              ? "not in the game's code: the mouth stays off"
		         : m.tableInCode      ? "in the game's code"
		                              : "in the game's code, but not of the shape read: the mouth stays off",
		         m.access.keyframe, m.access.setSlot);
	}
	return m.tableInCode;
}

// The keyframe's own write, the one the weights go through, points into the game's code.
bool KeyframeWriteInCode(const Mouth& m, UInt32 face) {
	const UInt32 table = Read(face + m.access.keyframe);
	return Readable(table) && InCode(Read(table + m.access.setSlot));
}

// The FaceGen update's call of the morph, where it was read (looked for once).
bool MorphCallKnown(Mouth& m) {
	if (m.morphKnown < 0) {
		m.morphKnown = 0;
		for (UInt32 at = kMorphCallFirst; at + 5 <= kMorphCallEnd; ++at) {
			if (*reinterpret_cast<const UInt8*>(at) != 0xE8) {
				continue;
			}
			const SInt32 rel = *reinterpret_cast<const SInt32*>(at + 1);
			if (at + 5 + static_cast<UInt32>(rel) == kFaceGenMorph) {
				m.morphKnown = 1;
				break;
			}
		}
		OBVR_LOG(m.morphKnown == 1 ? "Mirror mouth: the FaceGen update calls its morph where it was read"
		                           : "Mirror mouth: the FaceGen update's call of its morph is not where it was read "
		                             "- the mouth stays off");
	}
	return m.morphKnown == 1;
}

// One of the FaceGen nodes the morph is made for: its class is
// BSFaceGenNiNode (the name game/HeadCull.cpp finds the parts' node by), or
// its table holds the FaceGen update (which table does is open in OBNG's
// reading, 0x0055D4C0.md question 1).
bool IsFaceGenNode(const NiAVObject* node) {
	if (std::strcmp(NiClassNameOf(node), "BSFaceGenNiNode@@") == 0) {
		return true;
	}
	const UInt32 table = Read(reinterpret_cast<UInt32>(node));
	if (!Readable(table)) {
		return false;
	}
	for (UInt32 i = 0; i < kNodeTableSlots; ++i) {
		if (Read(table + i * 4) == kFaceGenUpdate) {
			return true;
		}
	}
	return false;
}

struct FaceNodes {
	NiAVObject* node[2] = {nullptr, nullptr};
	UInt32 count = 0;
};

// The skinned face (the player's virtual at 0x134) and the parts under the
// head (mouth, teeth, tongue), as game/HeadCull.cpp finds them.
FaceNodes FindFaceNodes() {
	FaceNodes n;
	NiAVObject* const skinned = PlayerFaceNode();
	if (skinned != nullptr && Readable(reinterpret_cast<UInt32>(skinned))) {
		n.node[n.count++] = skinned;
	}
	NiAVObject* const parts = PlayerFaceNodeUnderHead(PlayerHeadBone());
	if (parts != nullptr && parts != skinned && Readable(reinterpret_cast<UInt32>(parts))) {
		n.node[n.count++] = parts;
	}
	return n;
}

// The weights into the face and the face's shapes made from them: the stop
// byte lifted for the write and the morph alone. The first write is read
// back; one that does not read back is undone.
MirrorMouthRefusal WriteFace(Mouth& m, const MouthPhonemes& w) {
	MirrorMouthChecks c;
	const UInt32 faceAddress = PlayerFaceAnimation();
	c.face = faceAddress != 0;
	c.slotsInCode = c.face && SlotsInCode(m, faceAddress) && KeyframeWriteInCode(m, faceAddress);
	const FaceNodes nodes = FindFaceNodes();
	c.nodeFound = nodes.count > 0;
	c.nodesFaceGen = c.nodeFound;
	for (UInt32 i = 0; i < nodes.count; ++i) {
		c.nodesFaceGen = c.nodesFaceGen && IsFaceGenNode(nodes.node[i]);
	}
	c.morphKnown = MorphCallKnown(m);
	const MirrorMouthRefusal refusal = MirrorMouthRefusalFor(c);
	if (refusal != MirrorMouthRefusal::None) {
		return refusal;
	}
	void* const face = reinterpret_cast<void*>(faceAddress);
	const UInt32 table = Read(faceAddress);
	const auto get = reinterpret_cast<GetPhonemeFn>(Read(table + kGetPhonemeSlot));
	// Into the keyframe the getter and the morph read, not the speech's the
	// game's setter writes (MirrorMouthLogic.h): its update, which carries
	// the speech's in, is stopped while the body shows.
	void* const keyframe = reinterpret_cast<void*>(faceAddress + m.access.keyframe);
	const auto put = reinterpret_cast<SetQuantityFn>(Read(Read(faceAddress + m.access.keyframe) + m.access.setSlot));
	const auto set = [keyframe, put](UInt32 index, float weight) { put(keyframe, index, weight); };
	UInt8* const stop = reinterpret_cast<UInt8*>(faceAddress + kPlayerFaceStopOffset);
	const UInt8 stopWas = *stop;
	*stop = 0;
	const bool readBack = !m.state.readBackDone;
	const float before[2] = {readBack ? get(face, kPhonemeAah) : 0.0f, readBack ? get(face, kPhonemeBigAah) : 0.0f};
	set(kPhonemeAah, w.aah);
	set(kPhonemeBigAah, w.bigAah);
	if (readBack) {
		const float after[2] = {get(face, kPhonemeAah), get(face, kPhonemeBigAah)};
		const bool same = PhonemeReadsBack(w.aah, after[0]) && PhonemeReadsBack(w.bigAah, after[1]);
		OBVR_LOG("Mirror mouth: the first write - Aah %.3f and BigAah %.3f written, %.3f and %.3f read back (%.3f and "
		         "%.3f before), the face's stop %u lifted for it, %u FaceGen node(s) to morph%s",
		         static_cast<double>(w.aah), static_cast<double>(w.bigAah), static_cast<double>(after[0]),
		         static_cast<double>(after[1]), static_cast<double>(before[0]), static_cast<double>(before[1]),
		         static_cast<unsigned>(stopWas), nodes.count, same ? "" : " - not the same: undone, the mouth stays off");
		if (!same) {
			set(kPhonemeAah, before[0]);
			set(kPhonemeBigAah, before[1]);
			*stop = stopWas;
			return MirrorMouthRefusal::ReadBack;
		}
	}
	const auto morph = reinterpret_cast<MorphFn>(kFaceGenMorph);
	for (UInt32 i = 0; i < nodes.count; ++i) {
		morph(nodes.node[i], 1);
	}
	*stop = stopWas;
	return MirrorMouthRefusal::None;
}

void NoteRefusal(Mouth& m) {
	const MirrorMouthRefusal r = m.state.refusal;
	if (r == m.said || m.linesLeft == 0) {
		return;
	}
	m.said = r;
	--m.linesLeft;
	OBVR_LOG("Mirror mouth: %s - %s", MirrorMouthRefusalName(r),
	         r == MirrorMouthRefusal::None          ? "the mouth in the mirror moves with the voice"
	         : MirrorMouthRefusalStops(r)            ? "off for this session, the face as it was"
	                                                 : "tried again at the next render");
}

double MsSince(long long start) {
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	return ticksPerSecond > 0 ? 1000.0 * static_cast<double>(ReadPerformanceCounter() - start) /
	                                static_cast<double>(ticksPerSecond)
	                          : 0.0;
}

// One planned write: done, timed, noted.
void Write(Mouth& m, const MirrorMouthPlan& plan) {
	const long long start = ReadPerformanceCounter();
	const MirrorMouthRefusal r = WriteFace(m, plan.weights);
	const double ms = MsSince(start);
	NoteMirrorMouthWrite(m.state, plan, r);
	NoteRefusal(m);
	if (r != MirrorMouthRefusal::None) {
		return;
	}
	++m.writes;
	m.msSum += ms;
	m.msWorst = ms > m.msWorst ? ms : m.msWorst;
	m.openingSum += m.state.opening;
	if (m.writes >= kCostEvery) {
		OBVR_LOG("Mirror mouth: %u writes - %.3f ms mean, %.3f ms worst (the weights and both nodes' morph), the "
		         "opening %.2f on the mean",
		         m.writes, m.msSum / m.writes, m.msWorst, static_cast<double>(m.openingSum / static_cast<float>(m.writes)));
		m.writes = 0;
		m.msSum = 0.0;
		m.msWorst = 0.0;
		m.openingSum = 0.0f;
	}
}

// The harness's evidence at a mark: what the mouth follows and what is in the face.
void NoteMark(const Mouth& m) {
	if (test::HandScriptMarkedThisFrame()) {
		OBVR_LOG("Mirror mouth: at the mark - %s, the opening %.2f, in the face Aah %.3f BigAah %.3f, %s%s",
		         m.state.wanted ? "following the voice" : "not wanted", static_cast<double>(m.state.opening),
		         static_cast<double>(m.state.written.aah), static_cast<double>(m.state.written.bigAah),
		         MirrorMouthRefusalName(m.state.refusal), m.state.stopped ? " (off for the session)" : "");
	}
}

}  // namespace

void StepMirrorMouthFrame(bool wanted, float opening) {
	Mouth& m = TheMouth();
	SetMirrorMouthFrame(m.state, wanted, opening);
	NoteMark(m);
}

void WriteMirrorMouthForRender(bool headShown) {
	Mouth& m = TheMouth();
	const MirrorMouthPlan plan = PlanMirrorMouthRender(m.state, headShown);
	if (plan.write) {
		Write(m, plan);
	}
}

void ShutMirrorMouth() {
	Mouth& m = TheMouth();
	SetMirrorMouthFrame(m.state, false, 0.0f);
	const MirrorMouthPlan plan = PlanMirrorMouthClose(m.state);
	if (plan.write) {
		Write(m, plan);
	}
	if (m.said != MirrorMouthRefusal::Count) {
		NoteMark(m);  // only once the mouth was ever tried: other scenarios' marks stay quiet
	}
}

}  // namespace obvr::game
