#pragma once

#include "core/Types.h"
#include "game/NearbyItems.h"
#include "game/PickHold.h"

namespace obvr::game {

// The name of what a hand holds (Nadi, 2026-11-29: "sÃƒÂ¤mtliche objekte die ich
// aufnehme bekommen den namen des objekts unter dem objekt angezeigt";
// docs/hud-on-hands-spec.md, "The name of what you hold").
//
// The name is the game's own info element (HUDInfoMenu): its font, its
// owner line, whatever a UI mod puts there. The engine builds that text in
// one function, 0x005A4980 (ref, outOfReach, refresh) [read], and the pick
// 0x005806D0 calls it once a frame at 0x00580B60 with what its ray hit
// [read: `push ecx; push esi; call 005A4980; add esp, 0Ch` - cdecl, the
// third argument a 0 pushed before]. The ray aimed at the held thing did not
// bring its name (the tester, 2026-10-07, holding-objects-spec), so while a
// hand holds a thing the call is given the held thing instead
// (game/HeldNameHook.cpp). Only the info call: the activation target
// (InterfaceManager+0xC8, read by 0x00579540 for Activate and the grab key)
// stays the pick's own, so nothing the buttons do changes.

// The verdict for one frame, in order of the refusals.
enum class HeldNameVerdict : UInt8 {
	Off,            // [HandHud] HeldName off, or not Full VR
	NotHolding,     // the engine's grab holds nothing (player+0x57C, +0x578)
	NotAnItem,      // a body, a static, a lamp of the cell: not something one picks up
	EngineRefuses,  // a reference the info update hides itself (kInfoRefusedRefFlag)
	Shown,          // the info call is given the held thing
};

// A reference whose flags carry this bit is hidden by the info update before
// any text is built (0x005A4980: `if ((ref->flags >> 0xD & 1) != 0) hide`)
// [read; what the bit means is not known]. Given such a thing, the element
// would only fade out - so it is not given.
inline constexpr UInt32 kInfoRefusedRefFlag = 0x00002000;

struct HeldNameInput {
	bool enabled = false;         // [HandHud] HeldName, in Full VR
	bool holding = false;         // the engine's grab runs
	UInt32 heldRef = 0;           // what it holds
	UInt8 formType = 0;           // the held thing's base form type
	bool carriableLight = false;  // a light with the carried bit (a torch)
	UInt32 refFlags = 0;          // the held reference's form flags (+0x08)
};

// Everything a hand picks up: the item types a hand takes (IsHandItemType -
// the same list the grab key's handler 0x00671170 puts into the inventory,
// and scrolls are books) - a light only when it is carried, a torch. Not a
// body, a static or an activator the grab can also hold.
inline bool HeldNameForType(UInt8 formType, bool carriableLight) {
	if (formType == 0x1A) {
		return carriableLight;
	}
	return IsHandItemType(formType);
}

inline HeldNameVerdict HeldNameVerdictFor(const HeldNameInput& in) {
	if (!in.enabled) {
		return HeldNameVerdict::Off;
	}
	if (!in.holding || in.heldRef == 0) {
		return HeldNameVerdict::NotHolding;
	}
	if (!HeldNameForType(in.formType, in.carriableLight)) {
		return HeldNameVerdict::NotAnItem;
	}
	if ((in.refFlags & kInfoRefusedRefFlag) != 0) {
		return HeldNameVerdict::EngineRefuses;
	}
	return HeldNameVerdict::Shown;
}

inline const char* HeldNameVerdictName(HeldNameVerdict v) {
	switch (v) {
	case HeldNameVerdict::Off:
		return "off";
	case HeldNameVerdict::NotHolding:
		return "nothing held";
	case HeldNameVerdict::NotAnItem:
		return "not something one picks up";
	case HeldNameVerdict::EngineRefuses:
		return "a reference the game's info hides itself (flag 0x2000)";
	case HeldNameVerdict::Shown:
		return "shown";
	}
	return "?";
}

// What the pick's info call is given this frame: the held thing, in reach,
// when the verdict shows it; the pick's own reference and reach otherwise.
// Pointing and holding never compete: while a hand holds, OBVR's pick is
// aimed from that hand at the held thing (the camera pass's heldRay) and no
// hand points or reaches for another (the near-item search stands down) -
// so whatever else that ray crosses is no choice of the player's.
//
// Letting go: the next frames' pick is not yet on the thing just let go of -
// the near-item search stood down during the hold and starts again - and
// given nothing for a frame the engine would fade the name out and, the pick
// on the thing again a frame later, fade it back in: a blink. So for
// kPickHoldGraceSeconds after the hold (the pick's own grace for a hand at
// the edge of its reach, game/PickHold.h) the call keeps the thing let go of
// while the pick names nothing - never once the pick names anything (pointing
// is the player's intent), the setting is off, another hold begins, or the
// thing is gone (taken into the inventory: its fingerprint, RefFingerprint.h).
enum class InfoCallSource : UInt8 { Pick, Held, LetGo };

struct InfoCallArgs {
	UInt32 ref = 0;
	bool outOfReach = false;
	InfoCallSource source = InfoCallSource::Pick;
};

// What the row under a held thing may read of the reference the info call was
// last given (game::HeldNameGiven): that reference only while it is still the
// one fingerprinted and still there. A held weapon the grab takes and readies
// is deleted in that frame; its memory is the next allocation's, and the row
// read a bound through a float that stood where its 3D node had been (the
// crash of 2026-11-29, RefWorldBound from StepHeldNameRow). Pure,
// held_name_test.
inline UInt32 HeldNameGivenNow(UInt32 given, UInt32 printRef, bool stillThere) {
	return given != 0 && printRef == given && stillThere ? given : 0;
}

// Whether the held thing's fingerprint (game/RefFingerprint.h) is taken at this
// info call: at each hold's first call - the call before showed no hold of
// this reference (`lastHeld`, InfoCallState before the step: nothing, another
// thing, or a grace already over) - and whenever the print is another
// reference's or from before a load. Through one hold it is kept, so a held
// thing deleted mid-hold is caught (HeldNameGivenNow). Taken only for another
// reference until 2026-11-30, a print of an earlier thing at the same address
// stood for every later hold there: a reference taken into the inventory or
// eaten is deleted and the next one made may get its memory (the crash of
// 2026-10-10, RefFingerprint.h); picked up, the row read nothing of it (placed
// as the pointing row, not under it), the let-go's grace never held - the
// name faded out and in again at the let-go - and "is gone" was said every
// frame of the hold (docs/flicker-inventory.md SCAN-1). Pure, held_name_test.
inline bool HeldPrintTakenNow(HeldNameVerdict verdict, UInt32 heldRef, UInt32 printRef, bool printOfThisWorld,
                              UInt32 lastHeld) {
	if (verdict != HeldNameVerdict::Shown || heldRef == 0) {
		return false;
	}
	return printRef != heldRef || !printOfThisWorld || lastHeld != heldRef;
}

struct InfoCallState {
	UInt32 lastHeld = 0;          // what the last hold showed
	float letGoSeconds = 0.0f;    // since it was let go of
};

struct InfoCallFrame {
	HeldNameVerdict verdict = HeldNameVerdict::Off;
	UInt32 heldRef = 0;
	bool lastHeldThere = false;   // the last held thing is still the reference it was
	UInt32 pickRef = 0;           // what the pick's ray hit
	bool pickOutOfReach = false;  // ... beyond the activation reach
	float dt = 0.0f;
};

inline InfoCallArgs StepInfoCall(InfoCallState& s, const InfoCallFrame& f) {
	if (f.verdict == HeldNameVerdict::Shown && f.heldRef != 0) {
		s.lastHeld = f.heldRef;
		s.letGoSeconds = 0.0f;
		return InfoCallArgs{f.heldRef, false, InfoCallSource::Held};
	}
	if (s.lastHeld != 0 && f.verdict == HeldNameVerdict::NotHolding && f.lastHeldThere && f.pickRef == 0) {
		s.letGoSeconds += f.dt > 0.0f ? f.dt : 0.0f;
		if (s.letGoSeconds < kPickHoldGraceSeconds) {
			return InfoCallArgs{s.lastHeld, false, InfoCallSource::LetGo};
		}
	}
	s = InfoCallState{};
	return InfoCallArgs{f.pickRef, f.pickOutOfReach, InfoCallSource::Pick};
}

inline const char* InfoCallSourceName(InfoCallSource source) {
	switch (source) {
	case InfoCallSource::Pick:
		return "the pick's own";
	case InfoCallSource::Held:
		return "the held thing";
	case InfoCallSource::LetGo:
		return "the thing just let go of";
	}
	return "?";
}

}  // namespace obvr::game
