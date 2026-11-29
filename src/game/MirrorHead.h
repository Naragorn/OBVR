#pragma once

// The player's head shown for the mirror's render alone (game/MirrorHeadLogic.h
// for what is switched and why; docs/mirror-spec.md 13). Called around the
// mirror's world render in render/MirrorGlassPass.cpp RenderFromMirror, after
// both eyes' captures: nothing here runs while the mirror does not render.

#include <cstdint>

#include "game/MirrorHeadLogic.h"
#include "game/MirrorHeadTurnLogic.h"

namespace obvr {
struct NiAVObject;
}

namespace obvr::game {

// What was switched, for the putting back.
struct MirrorHeadSwitch {
	bool asked = false;  // ShowPlayerHeadForMirror ran for this pass
	MirrorHeadPlan plan;
	NiAVObject* head = nullptr;
	MirrorHeadSkins skins;
	double ms = 0.0;  // the switch's own time, both ways, for the cost line
	// The head turned with the headset (game/MirrorHeadTurnLogic.h): the plan,
	// the refusal at the pass, and the local turn it had, put back after.
	MirrorHeadTurn turn;
	MirrorHeadTurnRefusal turnRefusal = MirrorHeadTurnRefusal::NoRest;
	bool turned = false;
	NiMatrix33 savedLocal = NiMatrix33::Identity();
	// The face the turn was planned with (game/MirrorHeadFaceLogic.h), and the
	// face's forward as the render draws it, in the world - read back from the
	// head's true transform after the write, for the gaze in the trace and the
	// cost line (render/MirrorGlassPass.cpp).
	MirrorHeadFace face;
	bool faceDrawn = false;
	NiPoint3 faceForward{0.0f, 0.0f, 0.0f};
};

// The body's pose for the head's turn, read right before the lean (game/
// PlayerBody.cpp ShowPlayerBody): the skeleton's root, Bip01 Head, and the
// headset's world turn the body was stood under. Null nodes note nothing.
void NoteMirrorHeadRest(const NiAVObject* skeleton, const NiAVObject* head, bool headsetValid,
                        const NiMatrix33& headset);

// The note forgotten once the frame's mirror passes are done
// (render/MirrorGlassPass.cpp), so no later frame turns the head from it.
void ForgetMirrorHeadRest();

// Before the mirror's render: the head's true transform, turned with the
// headset, the FaceGen bits this code set taken off, the head's skins'
// palettes made again - or nothing, with the refusal in the plan (logged once
// each time it changes). A turn refused leaves the head shown as held.
void ShowPlayerHeadForMirror(MirrorHeadSwitch& s);

// After it, in reverse: the stamps turned again, the head's local turn put
// back, the head collapsed again, the bits put back on. Nothing for a refused
// switch.
void HidePlayerHeadAfterMirror(MirrorHeadSwitch& s);

}  // namespace obvr::game
