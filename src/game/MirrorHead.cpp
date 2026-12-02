#include "game/MirrorHead.h"

#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FirstPersonHide.h"
#include "game/GameCamera.h"
#include "game/GameTypes.h"
#include "game/HeadCull.h"
#include "game/PlayerBody.h"
#include "platform/Win32Min.h"

namespace obvr::game {
namespace {

// The engine's hidden bit (NiAVObject +0x18, bit 0; game/FirstPersonHide.h):
// on the third-person root while the body is not drawn in first person.
constexpr UInt16 kHiddenBit = 0x0001;
// NiGeometry's skin instance (+0xB8); NiSkinInstance's skin data (+0x08), its
// bone array (+0x14) and its build stamp (+0x18, read and written by the
// palette builder 0x007655F0 at 0x00765608 and 0x00765638); NiSkinData's bone
// count (+0x40). As BodyView.cpp and ArmStump.cpp read them.
constexpr UInt32 kGeometrySkinInstance = 0xB8;
constexpr UInt32 kSkinInstanceData = 0x08;
constexpr UInt32 kSkinInstanceBones = 0x14;
constexpr UInt32 kSkinInstanceStamp = 0x18;
constexpr UInt32 kSkinDataBoneCount = 0x40;
// NiSkinData's bones' data (+0x44), 0x4C each, the skin-to-bone NiTransform at
// +0x00 of each (game/BodyView.cpp, which reads the same rows).
constexpr UInt32 kSkinDataBones = 0x44;
constexpr UInt32 kSkinBoneSize = 0x4C;
constexpr UInt32 kMaxBones = 96;
// The walk's bounds: the player's tree has a few hundred nodes (Debug.
// BodyTreeProbe logs up to 400) and is a dozen deep.
constexpr UInt32 kMaxDepth = 24;
constexpr UInt32 kMaxNodes = 1024;
constexpr UInt32 kMaxParentSteps = 12;

bool Readable(UInt32 address) { return mem::LooksLikeObjectAddress(address); }
bool Readable(const void* p) { return Readable(reinterpret_cast<UInt32>(p)); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

bool StartsWith(const char* text, const char* prefix) { return std::strncmp(text, prefix, std::strlen(prefix)) == 0; }

// The bone is the head or hangs under it.
bool OnHead(const NiAVObject* bone, const NiAVObject* head) {
	const NiAVObject* at = bone;
	for (UInt32 step = 0; step < kMaxParentSteps && Readable(at); ++step) {
		if (at == head) {
			return true;
		}
		at = at->parent;
	}
	return false;
}

struct Walk {
	const NiAVObject* head = nullptr;
	MirrorHeadSkins* out = nullptr;
	UInt32 nodes = 0;
	// The face skin's skin-to-bone turn for the head bone itself
	// (game/MirrorHeadFaceLogic.h): FaceGenFace's when it is there, else the
	// first skin with the head bone among its bones.
	MirrorHeadFace face;
	bool faceIsFaceGen = false;
	const char* faceShape = nullptr;
};

// The skin-to-bone turn of a skin's bone `b`, the head bone itself, noted as
// the face when none is yet or this is FaceGenFace (the face mesh).
void NoteFaceIfHead(const NiAVObject* geometry, UInt32 data, UInt32 b, Walk& w) {
	const char* const name = geometry->name;
	const bool faceGen = Readable(name) && std::strcmp(name, "FaceGenFace") == 0;
	if (w.face.valid && (w.faceIsFaceGen || !faceGen)) {
		return;
	}
	const UInt32 rows = Read(data + kSkinDataBones);
	if (!Readable(rows) || !Readable(rows + b * kSkinBoneSize + sizeof(NiMatrix33) - 4)) {
		return;
	}
	MirrorHeadFace read;
	read.skinToBone = *reinterpret_cast<const NiMatrix33*>(rows + b * kSkinBoneSize);
	read.valid = UsableFaceRotation(read.skinToBone);
	if (read.valid) {
		w.face = read;
		w.faceIsFaceGen = faceGen;
		w.faceShape = Readable(name) ? name : "?";
	}
}

// A shape's skin, kept when one of its bones is on the head; the face's turn
// read from it when one of its bones is the head bone itself.
void TakeIfOnHead(const NiAVObject* geometry, Walk& w) {
	const UInt32 skin = Read(reinterpret_cast<UInt32>(geometry) + kGeometrySkinInstance);
	if (!Readable(skin)) {
		return;
	}
	const UInt32 data = Read(skin + kSkinInstanceData);
	const UInt32 bones = Read(skin + kSkinInstanceBones);
	if (!Readable(data) || !Readable(bones)) {
		return;
	}
	const UInt32 count = Read(data + kSkinDataBoneCount);
	if (count == 0 || count > kMaxBones || !Readable(bones + (count - 1) * 4)) {
		return;
	}
	bool taken = false;
	for (UInt32 b = 0; b < count; ++b) {
		const NiAVObject* const bone = reinterpret_cast<const NiAVObject*>(Read(bones + b * 4));
		if (bone == w.head) {
			NoteFaceIfHead(geometry, data, b, w);
		}
		if (!taken && OnHead(bone, w.head)) {
			AddMirrorHeadSkin(*w.out, static_cast<std::uintptr_t>(skin));
			taken = true;
		}
	}
}

// Every shape under the root, hidden or not (the FaceGen nodes carry this
// render's hidden bit, which the switch takes off).
void WalkNode(const NiAVObject* node, UInt32 depth, Walk& w) {
	if (!Readable(node) || depth > kMaxDepth || w.nodes >= kMaxNodes || w.out->overflow) {
		return;
	}
	++w.nodes;
	const char* const className = NiClassNameOf(node);
	if (NiClassIsNode(className)) {
		UInt32 count = 0;
		NiAVObject* const* const children = NodeChildren(node, count);
		for (UInt32 i = 0; children != nullptr && i < count; ++i) {
			if (children[i] != nullptr) {
				WalkNode(children[i], depth + 1, w);
			}
		}
		return;
	}
	if (StartsWith(className, "NiTriShape@") || StartsWith(className, "NiTriStrips@")) {
		TakeIfOnHead(node, w);
	}
}

// Every listed skin's stamp turned: its palette is built again at its next draw.
void StaleStamps(const MirrorHeadSkins& skins) {
	for (UInt32 i = 0; i < skins.count; ++i) {
		const UInt32 skin = static_cast<UInt32>(skins.skins[i]);
		if (Readable(skin)) {
			UInt32* const stamp = reinterpret_cast<UInt32*>(skin + kSkinInstanceStamp);
			*stamp = StaleMirrorStamp(*stamp);
		}
	}
}

// PlayerBody.cpp's CollapseForThisDraw, the same three steps: the world
// transforms at scale zero, the local scale put back.
void CollapseAgain(NiAVObject* head) {
	const float saved = head->localTransform.scale;
	head->localTransform.scale = 0.0f;
	UpdateNodeTransforms(head);
	head->localTransform.scale = saved;
}

double MsSince(long long start) {
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	return ticksPerSecond > 0 ? 1000.0 * static_cast<double>(ReadPerformanceCounter() - start) /
	                                static_cast<double>(ticksPerSecond)
	                          : 0.0;
}

// The body's pose for the head's turn, this frame's (NoteMirrorHeadRest).
MirrorHeadRest& Rest() {
	static MirrorHeadRest s;
	return s;
}

// The face read once is kept for its head bone (game/MirrorHeadFaceLogic.h
// KeepMirrorHeadFace): a pass whose read fails turns the head as before.
MirrorHeadFaceKeep& FaceKeep() {
	static MirrorHeadFaceKeep s;
	return s;
}

// The head's turn with the headset for this pass (game/MirrorHeadTurnLogic.h):
// planned from the noted pose and the face, its local under the parent as it
// stands now, written for the render; HidePlayerHeadAfterMirror puts the local
// back. The skeleton noted must be the head's (an ancestor of it) and unturned
// since.
void TurnHeadWithHeadset(MirrorHeadSwitch& s, NiAVObject* head) {
	const MirrorHeadRest& rest = Rest();
	s.turn = PlanMirrorHeadTurn(rest, s.face);
	const NiAVObject* const noted = static_cast<const NiAVObject*>(rest.root);
	const bool under = noted != nullptr && Readable(noted) && OnHead(head, noted);
	const NiAVObject* const parent = head->parent;
	NiMatrix33 local = NiMatrix33::Identity();
	s.turnRefusal = !Readable(parent) ? MirrorHeadTurnRefusal::BodyMoved
	                                  : MirrorHeadLocalFor(s.turn, rest, under ? noted : nullptr,
	                                                       under ? noted->worldTransform.rot : NiMatrix33::Identity(),
	                                                       parent->worldTransform.rot, local);
	if (s.turnRefusal != MirrorHeadTurnRefusal::None) {
		return;
	}
	s.savedLocal = head->localTransform.rot;
	head->localTransform.rot = local;
	s.turned = true;
}

// The turn's first passes of a session, and each change of its refusal: a line.
void NoteTurn(const MirrorHeadSwitch& s) {
	static MirrorHeadTurnRefusal s_said = MirrorHeadTurnRefusal::Count;
	static UInt32 s_turnsSaid = 0;
	static UInt32 s_linesLeft = 24;
	const bool first = s.turnRefusal == MirrorHeadTurnRefusal::None && s_turnsSaid < 3;
	if (s_linesLeft == 0 || (s.turnRefusal == s_said && !first)) {
		return;
	}
	s_said = s.turnRefusal;
	--s_linesLeft;
	if (s.turnRefusal != MirrorHeadTurnRefusal::None) {
		OBVR_LOG("Mirror head: not turned with the headset - %s; shown as the body holds it",
		         MirrorHeadTurnRefusalName(s.turnRefusal));
		return;
	}
	++s_turnsSaid;
	OBVR_LOG("Mirror head: turned with the headset - %.1f degrees from the body's facing (%.1f left, %.1f up, %.1f "
	         "towards the right ear), Bip01 Head turned about its own place for the mirror's render only, its face "
	         "made the headset's frame; the held head's face looked %.1f left, %.1f up, %.1f towards the right ear of "
	         "the body's facing (the turn of 2026-11-28 left the face off the headset by that)",
	         static_cast<double>(s.turn.degrees), static_cast<double>(s.turn.yawDegrees),
	         static_cast<double>(s.turn.pitchDegrees), static_cast<double>(s.turn.rollDegrees),
	         static_cast<double>(s.turn.heldFaceYawDegrees), static_cast<double>(s.turn.heldFacePitchDegrees),
	         static_cast<double>(s.turn.heldFaceRollDegrees));
}

// The FaceGen node the rigid face parts (the eyes among them) hang from,
// straight under the head bone (game/HeadCull.cpp BipedFaceUnder), or null.
const NiAVObject* BipedFaceUnder(const NiAVObject* head) {
	UInt32 count = 0;
	NiAVObject* const* const children = NodeChildren(head, count);
	for (UInt32 i = 0; children != nullptr && i < count; ++i) {
		const NiAVObject* const child = children[i];
		if (Readable(child) && std::strcmp(NiClassNameOf(child), "BSFaceGenNiNode@@") == 0) {
			return child;
		}
	}
	return nullptr;
}

// Once per head, and when its face is found or lost (at most eight lines a
// session): the face the turn uses, where in the head bone it looks, and
// whether the node the eyes hang from has the same frame (its local turn
// against the face skin's skin to bone: 0 when the eyes are the face's).
void NoteFace(const MirrorHeadSwitch& s, const Walk& w, const NiAVObject* head) {
	static const void* s_said = nullptr;
	static bool s_saidValid = false;
	static UInt32 s_linesLeft = 8;
	if ((head == s_said && s.face.valid == s_saidValid) || s_linesLeft == 0) {
		return;
	}
	s_said = head;
	s_saidValid = s.face.valid;
	--s_linesLeft;
	if (!s.face.valid) {
		OBVR_LOG("Mirror head: no face read on the head's skins - the head is not turned with the headset");
		return;
	}
	const NiMatrix33& m = s.face.skinToBone;
	const NiAVObject* const biped = BipedFaceUnder(head);
	const float eyesOff = biped != nullptr ? RotationDegreesBetween(biped->localTransform.rot, m) : -1.0f;
	OBVR_LOG("Mirror head: the face from %s's skin%s - its forward along the head bone's (%.4f %.4f %.4f), its up "
	         "along (%.4f %.4f %.4f); the FaceGen node of the eyes %s %.2f degrees from it",
	         w.faceShape != nullptr ? w.faceShape : "a kept", w.face.valid ? "" : " (kept from an earlier pass)",
	         static_cast<double>(m.data[0][1]), static_cast<double>(m.data[1][1]), static_cast<double>(m.data[2][1]),
	         static_cast<double>(m.data[0][2]), static_cast<double>(m.data[1][2]), static_cast<double>(m.data[2][2]),
	         biped != nullptr ? "turned" : "not found,", static_cast<double>(eyesOff));
}

// The face's forward as the render draws it: the head's true world turn, just
// written, through the face's skin to bone.
void NoteDrawnFace(MirrorHeadSwitch& s, const NiAVObject* head) {
	NiMatrix33 frame = NiMatrix33::Identity();
	s.faceDrawn = s.face.valid && FaceFrameIn(head->worldTransform.rot, s.face.skinToBone, frame);
	if (s.faceDrawn) {
		s.faceForward = NiPoint3{frame.data[0][1], frame.data[1][1], frame.data[2][1]};
	}
}

void NoteRefusal(const MirrorHeadSwitch& s, const Walk& w) {
	static MirrorHeadRefusal s_said = MirrorHeadRefusal::Count;
	static UInt32 s_linesLeft = 24;
	if (s.plan.refusal == s_said || s_linesLeft == 0) {
		return;
	}
	s_said = s.plan.refusal;
	--s_linesLeft;
	OBVR_LOG("Mirror head: %s - %s (%u skin(s) on the head's bones of %u node(s) walked, FaceGen bits lifted %d %d)",
	         MirrorHeadRefusalName(s.plan.refusal),
	         s.plan.refusal == MirrorHeadRefusal::None ? "the head, face, hair and helmet drawn in the mirror's render only"
	                                                    : "the mirror shows what the eyes' renders draw",
	         s.skins.count, w.nodes, s.plan.liftCull[0] ? 1 : 0, s.plan.liftCull[1] ? 1 : 0);
}

}  // namespace

void NoteMirrorHeadRest(const NiAVObject* skeleton, const NiAVObject* head, bool headsetValid,
                        const NiMatrix33& headset) {
	MirrorHeadRest& rest = Rest();
	rest = MirrorHeadRest{};
	if (!Readable(skeleton) || !Readable(head)) {
		return;
	}
	rest.noted = true;
	rest.root = skeleton;
	rest.rootRot = skeleton->worldTransform.rot;
	rest.headRot = head->worldTransform.rot;
	rest.headsetValid = headsetValid;
	rest.headset = headset;
}

void ForgetMirrorHeadRest() { Rest() = MirrorHeadRest{}; }

void ShowPlayerHeadForMirror(MirrorHeadSwitch& s) {
	const long long start = ReadPerformanceCounter();
	s = MirrorHeadSwitch{};
	s.asked = true;
	MirrorHeadInputs in;
	NiAVObject* const root = PlayerBodyRoot();
	in.bodyRead = root != nullptr;
	in.bodyDrawn = in.bodyRead && (root->flags & kHiddenBit) == 0;
	NiAVObject* const head = in.bodyDrawn ? PlayerHeadBone() : nullptr;
	in.headRead = head != nullptr;
	if (head != nullptr) {
		in.headWorldScale = head->worldTransform.scale;
		in.headLocalScale = head->localTransform.scale;
	}
	PlayerHeadCullOurs(in.cullOurs);
	Walk w;
	w.head = head;
	w.out = &s.skins;
	if (head != nullptr && in.headWorldScale == 0.0f) {
		WalkNode(root, 0, w);
	}
	in.skins = s.skins.count;
	in.skinsOverflow = s.skins.overflow;
	s.plan = PlanMirrorHead(in);
	NoteRefusal(s, w);
	if (s.plan.refusal == MirrorHeadRefusal::None) {
		s.head = head;
		s.face = KeepMirrorHeadFace(FaceKeep(), head, w.face);
		NoteFace(s, w, head);
		TurnHeadWithHeadset(s, head);       // (0) its local turn; back there before the collapse (2)
		NoteTurn(s);
		UpdateNodeTransforms(head);         // (1) the true transform; back in HidePlayerHeadAfterMirror (2)
		NoteDrawnFace(s, head);
		LiftPlayerHeadCull(s.plan.liftCull);  // (2) back there (3)
		StaleStamps(s.skins);               // (3) back there (1)
	}
	s.ms = MsSince(start);
}

void HidePlayerHeadAfterMirror(MirrorHeadSwitch& s) {
	if (s.plan.refusal != MirrorHeadRefusal::None || s.head == nullptr) {
		return;
	}
	const long long start = ReadPerformanceCounter();
	StaleStamps(s.skins);                  // (1) the rows now carry the shown head: built again at the next draw
	if (s.turned) {
		s.head->localTransform.rot = s.savedLocal;  // the held turn, as the eyes drew it
		s.turned = false;
	}
	CollapseAgain(s.head);                 // (2) the collapse the eyes drew with
	PutBackPlayerHeadCull(s.plan.liftCull);  // (3) the bits on, until ReleasePlayerHeadCull
	s.head = nullptr;
	s.ms += MsSince(start);
}

}  // namespace obvr::game
