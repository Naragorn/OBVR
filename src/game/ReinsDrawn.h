#pragma once

// The reins drawn, the engine's side (vr/ReinsDrawn.h, docs/riding-reins-spec.md
// section 7): OBVR's strap model (obvr\rein.nif under Meshes, made by
// tools/make-rein-nif.py) loaded by the engine's model loader and cloned
// twice (game/OwnedNode.h LoadModelCopy - the loader caches the file, so it
// is read once), each clone hung under the horse's scene node, as the wound
// caps and the weapons at the hips hang theirs (game/DismemberCaps.cpp,
// game/KeptOnBody.cpp). So the engine draws the straps in both eyes with its
// depth, light and fog.
//
// When the bones are written, and why there (read 2026-12-06):
//   - a skinned shape is drawn from its bones' world transforms as they are at
//     the draw: the renderer builds the bone palette from each bone's world
//     transform at draw time (0x007655F0, OBNG knowledge/bone-palettes.md),
//     and the shape's bound is the bones' (NiGeometry::UpdateWorldBound
//     0x00722AA0 merges each bone's sphere, NiSkinInstance::UpdateModelBound
//     0x0072BB30 - tes4decomp);
//   - on a horse the player's update updates the horse (pHorse->Update, its
//     skeleton brought up by ApplyAnimData) before its camera update
//     (PlayerCharacter::Update 0x00671620, tes4decomp PlayerCharacter.cpp);
//   - OBVR's camera hook is too early for a bone: the engine still advances
//     animation after it, and a first-person bone turned there was
//     overwritten before it was drawn (CameraHook.cpp BeforeFirstScenePass,
//     a headset finding). Before the first scene pass every update of the
//     frame is done: the hands are pinned there and their skinned mesh
//     follows in the same frame (game/HandBones.h).
// So the straps are placed right after the hands' pins, before the first
// scene pass, from this frame's horse bones and drawn hands: the bones'
// locals under the strap's root (its parent's world is the horse's), then the
// engine's own update of the strap (0x00707370, game/GameCamera.h
// UpdateNodeTransforms) brings their world transforms and the bound up. The
// straps are no part of the horse's animation; an engine pass over the horse
// later in the frame gives the same world from the same locals.

#include "core/Types.h"

namespace obvr::game {

struct ReinsDrawnInput {
	bool enabled = false;            // [Hands] Reins
	bool riding = false;             // the reins ride this frame (vr::ReinsRiding: Full VR, in the world, on a horse)
	bool holds[2] = {false, false};  // the reins' hands (0 the right role's) hold a rein
	bool rolesSwapped = false;       // the hands' roles swapped
	float tension = 0.0f;
	float lengthUnits = 0.0f;        // each strap, bit to hand
	float unitsPerMetre = 0.0f;
	float dt = 0.0f;
};

// Each frame before the scene is drawn, after the hands are pinned
// (CameraHook BeforeFirstScenePass): hangs the straps on a mount, places
// them, takes them off on a dismount, a load (a new horse model) or the
// reins switched off. Logs the model loaded or why not, the rings found,
// once a mount the straps' ends, once a second and at a hand script's mark
// each strap's ends and sag.
void StepReinsDrawn(const ReinsDrawnInput& in);

}  // namespace obvr::game
