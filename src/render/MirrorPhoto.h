#pragma once

// The photo off the Mirror tab's picture (docs/mirror-spec.md 16): the
// picture copied from the mirror's texture into a system-memory surface at the
// frame it was taken (the copy is the GPU's until read), read back
// vr::kMirrorPhotoLagFrames later - the GPU long done with it, so the read
// does not wait - cut to the glass and handed to a thread of its own, which
// writes it as a PNG into "My Games\Oblivion\OBVR Photos" (beside
// Oblivion.exe when there is no My Games folder). One photo at a time.

#include "core/Types.h"
#include "vr/MirrorCameraLogic.h"

namespace obvr::render {

// Frame N: the texture's surface (side x side, `format`) copied out, the crop
// kept for the read; `mirrored`: the photo flipped left to right, as the
// selfie's glass shows it (vr::MirrorPhotoMirrored). False when it cannot be
// (a format that is not 32 bits of colour, the surface refused, the copy
// refused); nothing is then pending.
bool CopyMirrorPhoto(void* device, void* textureSurface, UInt32 side, UInt32 format, const vr::MirrorPhotoCrop& crop,
                     const char* lens, bool mirrored);

// Frame N + lag: the copy read, cut, and handed to the writer. Logs either way.
void ReadMirrorPhoto();

// The pending copy let go (the photo given up, or the device changed).
void DropMirrorPhoto();

// A photo is being copied or written: a new tap waits.
bool MirrorPhotoBusy();

}  // namespace obvr::render
