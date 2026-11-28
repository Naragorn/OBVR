#pragma once

// The controllers in the world for an eye's draw, and the room they stand in
// (the tracking space placed in the world: vr/MirrorRoomLogic.h,
// docs/mirror-spec.md 17) - what the headset renderer draws the controllers
// and the tablet with, and what the mirror steadies its glass in.

#include "game/NiMath.h"
#include "render/ControllerModels.h"
#include "vr/Quaternion.h"

namespace obvr::vr {
struct HandModeResult;
}

namespace obvr::camera::hands {

// The head the frame's hands were measured from (HandModeFrame's head and its
// place, OpenXR's axes and metres), noted where the frame reads them
// (ReadFrameHeadAndHands): the hands relative to it, drawn through the
// cyclopean camera, stand on their tracked pose in the room of camera over head.
void NoteHandsHead(bool valid, const vr::Quaternion& head, const NiPoint3& headPosition, float unitsPerMetre);

// The two controllers in the world through the cyclopean camera the hands are
// pinned from (role right the physical right controller unless left-handed
// swapped the roles), and the room: that camera over the noted head.
void PlaceWorldHands(render::ControllerModels::WorldView& view, const NiTransform& camera,
                     const vr::HandModeResult& hand, bool rolesSwapped);

}  // namespace obvr::camera::hands
