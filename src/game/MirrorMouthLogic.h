#pragma once

// The player's mouth in the mirror moves with the player's voice
// (docs/mirror-spec.md 19; the wish: "It would be cool to have your mouth move
// when you talk. I know some content creators would like that."). The
// voice's opening (game/MouthEnvelopeLogic.h, from the microphone) is written
// into the player's face as two of its speech shapes, right before each of
// the mirror's world renders, and taken out again when the mirror goes.
//
// How the face is written (game/MirrorMouth.cpp; [R] read, [D] derived):
// - The face's animation object is the player's head-tracking object, the
//   process's +0x15C ([R] game/PlayerHeadTrack.cpp; OBNG
//   knowledge/actor-head-tracking.md: "The object also carries the face
//   animation (expressions, phonemes, modifiers)"), xOBSE's
//   BSFaceGenAnimationData (0x1E0 bytes).
// - Its methods 0x1A and 0x1B ([D] xOBSE NiExtraData.h, the table's order,
//   whose neighbours 0x18, 0x23-0x26 and 0x37 OBNG read one for one in
//   0x0055D4C0) take an index of at most 0x0F: the phoneme's weight read and
//   written - but not the same weight ([R] their bytes, 0x0054BF70 and
//   0x0054BFB0, 2026-12-03): the getter reads the current phonemes (the
//   keyframe at +0x100), the setter writes the speech's (+0xC8), which only
//   the face's own update carries into the current ones - and that update is
//   stopped while the body shows (below). The morph reads the current ones
//   through the getter ([R] tes4decomp-public BSFaceGenNiNode
//   ApplyFacialPhonemes), so the weights go straight into the getter's
//   keyframe, through that keyframe's own write (ReadPhonemeMethod,
//   PhonemeAccessFor). Sixteen phonemes are the lip files' set (Aah, BigAah, BMP,
//   ChJSh, DST, Eee, Eh, FV, I, K, N, Oh, OohQ, R, Th, W) [D]; the first two
//   open the jaw.
// - Its byte +0x1DA stops the face with the head tracking ([R] every reader
//   answers zero while it is set); OBVR sets it while the body is shown
//   (PlayerHeadTrack.cpp), so it is lifted around the write and the morph
//   alone, and put back.
// - 0x0055D1B0 (this = a FaceGen node, one dword) is what the FaceGen node's
//   update 0x0055D4C0 calls to carry the face's weights into its shapes ([R]
//   OBNG re/functions/0x0055D4C0.md, step 9); it is called for both of the
//   player's FaceGen nodes (the skinned face, the parts under the head: mouth,
//   teeth, tongue) after the write.
//
// Pure, over plain values: the weights from the opening, what a render
// writes, what the mirror's going writes, and the refusals in their order.
// mirror_mouth_test covers every flow.

#include <cstdint>

#include "game/MouthEnvelopeLogic.h"

namespace obvr::game {

// The phonemes' places in the face's list [D: the lip files' order].
inline constexpr std::uint32_t kPhonemeAah = 0;
inline constexpr std::uint32_t kPhonemeBigAah = 1;
inline constexpr std::uint32_t kPhonemeCount = 16;

// One of the face's phoneme methods as its bytes read ([R] 0x0054BF70 and
// 0x0054BFB0): `mov edx,[ecx+K]`, `add ecx,K` - the keyframe K bytes into
// the face - then `mov eax,[edx+S]`, `call eax`: that keyframe's method S.
// Not valid for bytes of another shape.
struct PhonemeMethod {
	bool valid = false;
	std::uint32_t keyframe = 0;  // the keyframe's offset in the face
	std::uint32_t slot = 0;      // the keyframe's method called, as its table's offset
};

inline std::uint32_t ReadLe32(const std::uint8_t* b) {
	return static_cast<std::uint32_t>(b[0]) | (static_cast<std::uint32_t>(b[1]) << 8) |
	       (static_cast<std::uint32_t>(b[2]) << 16) | (static_cast<std::uint32_t>(b[3]) << 24);
}

inline PhonemeMethod ReadPhonemeMethod(const std::uint8_t* b, std::uint32_t n) {
	PhonemeMethod m;
	if (b == nullptr) {
		return m;
	}
	for (std::uint32_t i = 0; i + 12 <= n; ++i) {
		if (b[i] != 0x8B || b[i + 1] != 0x91 || b[i + 6] != 0x81 || b[i + 7] != 0xC1) {
			continue;
		}
		const std::uint32_t loaded = ReadLe32(b + i + 2);
		if (ReadLe32(b + i + 8) != loaded) {
			return m;
		}
		// The keyframe's method: within a few pushes after the add.
		for (std::uint32_t j = i + 12; j + 5 <= n && j < i + 24; ++j) {
			if (b[j] == 0x8B && b[j + 1] == 0x42 && b[j + 3] == 0xFF && b[j + 4] == 0xD0) {
				m.valid = true;
				m.keyframe = loaded;
				m.slot = b[j + 2];
				return m;
			}
		}
		return m;
	}
	return m;
}

// The face's animation object's size ([R] xOBSE, 0x1E0 bytes): a keyframe
// read past it is no keyframe of the face's.
inline constexpr std::uint32_t kFaceAnimationBytes = 0x1E0;

// Where the mouth's weights are written and read back: the keyframe the
// getter reads (the one the morph reads), written through that keyframe's
// own write - the setter's method of its keyframe, the same class.
struct PhonemeAccess {
	bool valid = false;
	std::uint32_t keyframe = 0;
	std::uint32_t getSlot = 0;
	std::uint32_t setSlot = 0;
};

inline PhonemeAccess PhonemeAccessFor(const PhonemeMethod& get, const PhonemeMethod& set) {
	PhonemeAccess a;
	if (!get.valid || !set.valid || get.keyframe >= kFaceAnimationBytes) {
		return a;
	}
	a.valid = true;
	a.keyframe = get.keyframe;
	a.getSlot = get.slot;
	a.setSlot = set.slot;
	return a;
}

struct MouthPhonemes {
	float aah = 0.0f;
	float bigAah = 0.0f;
};

inline bool MouthShut(const MouthPhonemes& p) { return !(p.aah > 0.0f) && !(p.bigAah > 0.0f); }

// The opening as the two jaw shapes: Aah carries the first half (a quiet
// voice moves the mouth a little), BigAah takes over in the second (a loud
// one opens it wide), the two crossing so the sum never passes one.
inline MouthPhonemes MouthPhonemesFor(float opening) {
	const float o = ClampMouth01(opening);
	MouthPhonemes p;
	p.bigAah = ClampMouth01(2.0f * o - 1.0f);
	const float rising = 2.0f * o < 1.0f ? 2.0f * o : 1.0f;
	p.aah = rising * (1.0f - p.bigAah);
	return p;
}

// Why the mouth is not written, in the order asked.
enum class MirrorMouthRefusal : std::uint8_t {
	None,          // written
	NoFace,        // the player's face animation is not read (loading, no body yet)
	SlotsOutside,  // its phoneme methods do not point into the game's code
	NoFaceNode,    // neither of the player's FaceGen nodes is found
	NotFaceGen,    // a node found is not a FaceGen node
	MorphUnknown,  // the FaceGen update does not call the morph where it was read
	ReadBack,      // a weight written did not read back
	Count
};

inline const char* MirrorMouthRefusalName(MirrorMouthRefusal r) {
	switch (r) {
	case MirrorMouthRefusal::None: return "written";
	case MirrorMouthRefusal::NoFace: return "no face animation";
	case MirrorMouthRefusal::SlotsOutside: return "phoneme methods outside the game's code";
	case MirrorMouthRefusal::NoFaceNode: return "no FaceGen node";
	case MirrorMouthRefusal::NotFaceGen: return "a node that is not a FaceGen node";
	case MirrorMouthRefusal::MorphUnknown: return "the morph's call not where it was read";
	case MirrorMouthRefusal::ReadBack: return "a weight did not read back";
	case MirrorMouthRefusal::Count: break;
	}
	return "unknown";
}

// The refusals that say the game is not the one this was written against:
// the mouth stays off for the session. The others pass (a frame while
// loading, the body not built yet).
inline bool MirrorMouthRefusalStops(MirrorMouthRefusal r) {
	return r == MirrorMouthRefusal::SlotsOutside || r == MirrorMouthRefusal::NotFaceGen ||
	       r == MirrorMouthRefusal::MorphUnknown || r == MirrorMouthRefusal::ReadBack;
}

struct MirrorMouthChecks {
	bool face = false;          // the face animation object read
	bool slotsInCode = false;   // its two phoneme methods inside the game's code
	bool nodeFound = false;     // at least one of the two FaceGen nodes
	bool nodesFaceGen = false;  // each found node a FaceGen node (its class, or the FaceGen update in its table)
	bool morphKnown = false;    // the update's call of the morph as read
};

inline MirrorMouthRefusal MirrorMouthRefusalFor(const MirrorMouthChecks& c) {
	if (!c.face) {
		return MirrorMouthRefusal::NoFace;
	}
	if (!c.slotsInCode) {
		return MirrorMouthRefusal::SlotsOutside;
	}
	if (!c.nodeFound) {
		return MirrorMouthRefusal::NoFaceNode;
	}
	if (!c.nodesFaceGen) {
		return MirrorMouthRefusal::NotFaceGen;
	}
	return c.morphKnown ? MirrorMouthRefusal::None : MirrorMouthRefusal::MorphUnknown;
}

// A weight written and read back: the same number (the face keeps floats).
inline bool PhonemeReadsBack(float wrote, float read) {
	const float d = wrote - read;
	return d < 1.0e-4f && d > -1.0e-4f;
}

struct MirrorMouthState {
	bool wanted = false;       // this frame: the mouth follows the voice in the mirror
	float opening = 0.0f;      // this frame's opening, 0 to 1
	MouthPhonemes written;     // what this code left in the face (shut: nothing)
	bool stopped = false;      // off for the session (MirrorMouthRefusalStops)
	bool readBackDone = false; // the first write was read back
	MirrorMouthRefusal refusal = MirrorMouthRefusal::None;
};

struct MirrorMouthPlan {
	bool write = false;
	MouthPhonemes weights;
};

// Once a frame, from the mirror's pass: whether the mouth follows the voice
// this frame (the setting on, the mirror's page up) and the opening.
inline void SetMirrorMouthFrame(MirrorMouthState& s, bool wanted, float opening) {
	s.wanted = wanted;
	s.opening = wanted ? ClampMouth01(opening) : 0.0f;
}

// Right before a mirror's world render, with the head shown in it or not:
// the voice's weights, or a shut mouth where this code left an open one. A
// shut mouth over a shut mouth writes nothing (the silent mirror costs no
// morph); an open one is written at every render, since an update of the
// head between the renders may carry the face's old weights in.
inline MirrorMouthPlan PlanMirrorMouthRender(const MirrorMouthState& s, bool headShown) {
	MirrorMouthPlan plan;
	if (s.stopped) {
		return plan;
	}
	plan.weights = s.wanted && headShown ? MouthPhonemesFor(s.opening) : MouthPhonemes{};
	plan.write = !(MouthShut(plan.weights) && MouthShut(s.written));
	return plan;
}

// The mirror gone (its page down, the setting off): the mouth shut once if
// this code left it open, so no open mouth outlives the mirror.
inline MirrorMouthPlan PlanMirrorMouthClose(const MirrorMouthState& s) {
	MirrorMouthPlan plan;
	plan.write = !s.stopped && !MouthShut(s.written);
	return plan;
}

// After a write was tried: what the face now carries, and the refusal kept.
// A refusal that stops leaves the face as it was before the write (the
// caller put the old weights back), so nothing of this code's stays.
inline void NoteMirrorMouthWrite(MirrorMouthState& s, const MirrorMouthPlan& plan, MirrorMouthRefusal r) {
	s.refusal = r;
	if (r == MirrorMouthRefusal::None) {
		s.written = plan.weights;
		s.readBackDone = true;
		return;
	}
	if (MirrorMouthRefusalStops(r)) {
		s.stopped = true;
		s.written = MouthPhonemes{};
	}
}

}  // namespace obvr::game
