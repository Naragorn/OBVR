#pragma once

#include "camera/HeldNameRow.h"

namespace obvr::camera {

// One frame of the Target row's decision for a held thing's name
// (camera/HeldNameRow.h), from the game: what the info call was given for a
// hold (game::HeldNameGiven), the held thing's world bound, and what the
// element shows (`infoRef`, HUDInfoMenu+0x54) and whether it is lifted
// (`infoUp`). The camera pass's Target row calls it once a frame; a line on
// the first frame a held thing's name hangs under it, and when the row waits
// for it.
HeldRowOut StepHeldNameRow(UInt32 infoRef, bool infoUp);

}  // namespace obvr::camera
