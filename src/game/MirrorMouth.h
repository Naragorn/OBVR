#pragma once

// The player's mouth in the mirror moving with the voice (game/MirrorMouthLogic.h
// for what is written and why; docs/mirror-spec.md 16). Called from the
// mirror's pass (render/MirrorGlassPass.cpp) on the game's thread; nothing here
// runs while the mirror is not up.

namespace obvr::game {

// Once a frame in the mirror's pass: whether the mouth follows the voice this
// frame ([Tablet] MirrorMouth on, the mirror's page up) and the voice's
// opening, 0 shut to 1 wide.
void StepMirrorMouthFrame(bool wanted, float opening);

// Right before each of the mirror's world renders, after the head was shown
// for it (headShown: game/MirrorHead.h's switch took): the voice's shapes
// into the face, or a shut mouth where this code left an open one.
void WriteMirrorMouthForRender(bool headShown);

// The mirror gone (its page down): an open mouth of this code's shut again.
// Cheap when there is none; safe every frame.
void ShutMirrorMouth();

}  // namespace obvr::game
