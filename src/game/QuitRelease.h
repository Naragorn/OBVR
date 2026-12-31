#pragma once

namespace obvr::game {

// OBVR's own models let go when the game quits.
//
// OBVR keeps a reference on each model it hangs in the scene (HoldNode): what
// the hips keep, the spell in the hand, the arrow, the reins, the alchemy
// bench. The game's clean-up takes the scene apart, but such a model stays,
// and with it the shader it is drawn with.
//
// Lighting30Shader does not survive that: still held, it keeps its passes
// until the C runtime's exit, which gives them back to a pool that is gone -
// an access violation at 0x0073A5E8, after the game has already closed. The
// engine draws little with that shader; OBNG moves most of the scene to it
// (OBNG issue 4; docs/verification/quit-crash.md).
//
// So the first call after the main loop goes through OBVR, which lets every
// model go while the scene still stands. Put in by HoldNode, before the first
// model is held. Changes nothing when the call is not the one read.
void InstallQuitRelease();

}  // namespace obvr::game
