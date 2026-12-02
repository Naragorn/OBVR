#pragma once

#include "core/Types.h"
#include "game/NiMath.h"
#include "vr/HandHud.h"

namespace obvr::camera {

// Where the Target row hangs while a hand holds a thing whose name the game's
// info element shows (game/HeldNameLogic.h; docs/hud-on-hands-spec.md, "The
// name of what you hold"). Pure; held_name_test.
//
// No flicker (Nadi, 2026-11-29: "kein flickern!!!"), so the row is decided
// from what the element shows, frame by frame:
//   - Held: the element shows the held thing (HUDInfoMenu+0x54 is it). The row
//     hangs under its bound as the pointing row hangs under a small thing
//     (vr::TargetHangPoint, from the bound's middle), with the bound's radius
//     taken on the first frame and kept for the hold - a bound that grows or
//     shrinks as the object turns does not move the text. The caller eases
//     the point as the pointing row's (game::StepAnchor, kAnchorSeconds), so
//     the body's wobble on the spring is filtered, and the row is one with
//     the pointing row on the same thing: grabbing what one points at keeps
//     the text where it is and lets it ease under the thing in the hand.
//   - Old: the element still shows another thing - the name it had before
//     the grab, while the engine fades it out (0x005A4980 hides an old text
//     before it writes a new one) - or nothing any more after letting go, its
//     last text fading. The row stays where it last was (the caller's anchor)
//     while the element is up; nothing follows the pick's hits meanwhile.
//   - Hidden: a hold is shown but its first correct frame has not come (the
//     element not on it yet and nothing old up, or no bound read yet).
//   - None: no hold is being shown; the pointing row decides as before.
enum class HeldRowMode : UInt8 { None, Held, Old, Hidden };

struct HeldRowInput {
	UInt32 heldNameRef = 0;   // what the info call was given for a hold (0: no hold shown)
	UInt32 infoRef = 0;       // what the element shows now (HUDInfoMenu+0x54)
	bool infoUp = false;      // the element is lifted this frame (its tiles visible)
	bool haveBound = false;   // the held thing's world bound, read this frame
	NiPoint3 centre{0.0f, 0.0f, 0.0f};
	float radius = 0.0f;
};

struct HeldRowState {
	UInt32 ref = 0;            // the thing the kept radius and point are of
	bool haveRadius = false;
	float radius = 0.0f;       // its bound's radius on the first frame it was read
	bool havePoint = false;
	NiPoint3 point{0.0f, 0.0f, 0.0f};
	UInt32 lastShown = 0;      // the last thing shown in Held, for the fade after letting go
};

struct HeldRowOut {
	HeldRowMode mode = HeldRowMode::None;
	UInt32 ref = 0;                     // Held: the held thing; Old: the element's or the last held
	NiPoint3 wanted{0.0f, 0.0f, 0.0f};  // Held: the hang point before the ease
	bool firstHeldFrame = false;        // the first Held frame of this showing (for the log)
};

inline HeldRowOut StepHeldRow(HeldRowState& s, const HeldRowInput& in) {
	HeldRowOut out;
	if (in.heldNameRef == 0) {
		// No hold shown. Just let go with the element still up on nothing new:
		// its last text fades where it was; anything else is the pointing row's.
		s.ref = 0;
		s.haveRadius = false;
		s.havePoint = false;
		if (s.lastShown != 0 && in.infoRef == 0 && in.infoUp) {
			out.mode = HeldRowMode::Old;
			out.ref = s.lastShown;
			return out;
		}
		s.lastShown = 0;
		return out;
	}
	if (in.infoRef != in.heldNameRef) {
		// The element not on the held thing yet: the old text where it was
		// while it is up, else nothing.
		if (in.infoRef != 0 && in.infoUp) {
			out.mode = HeldRowMode::Old;
			out.ref = in.infoRef;
			return out;
		}
		out.mode = HeldRowMode::Hidden;
		return out;
	}
	if (s.ref != in.heldNameRef) {
		s.ref = in.heldNameRef;
		s.haveRadius = false;
		s.havePoint = false;
	}
	if (in.haveBound) {
		if (!s.haveRadius) {
			s.radius = in.radius;
			s.haveRadius = true;
		}
		s.point = vr::TargetHangPoint(in.centre, true, in.centre, s.radius);
		s.havePoint = true;
	}
	if (!s.havePoint) {
		out.mode = HeldRowMode::Hidden;
		return out;
	}
	out.mode = HeldRowMode::Held;
	out.ref = s.ref;
	out.wanted = s.point;
	out.firstHeldFrame = s.lastShown != s.ref;
	s.lastShown = s.ref;
	return out;
}

}  // namespace obvr::camera
