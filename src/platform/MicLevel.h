#pragma once

// The microphone for the mouth in the mirror (docs/mirror-spec.md 16).
//
// Windows' default recording device, opened through WASAPI in shared mode on
// a thread of its own, only while the mirror wants it (and five seconds after,
// so a glance away does not close and open it again). The thread reads each
// block the device hands over (about every 10 ms), makes it a level
// (platform/MicLevelLogic.h) and the mouth's opening (game/MouthEnvelopeLogic.h),
// and keeps the opening in an atomic the game thread reads. Nothing of the
// sound is kept, written or sent anywhere.
//
// Cost on the game thread: one atomic store and a clock read a frame while
// the mirror is up; the thread's start (CreateThread) once each time it opens.
// The device's opening and every COM call are on the microphone's thread.

namespace obvr::platform {

// Once a frame on the game thread: whether the mouth in the mirror wants the
// microphone now.
void WantMicrophone(bool wanted);

// The mouth's opening from the voice, 0 shut to 1 wide; 0 while the
// microphone is closed, missing or silent. Any thread.
float MicrophoneMouthOpening();

}  // namespace obvr::platform
