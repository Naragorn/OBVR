#pragma once

#include "vr/InventoryPractice.h"

namespace obvr::ui {

struct PracticeWords {
	const char* heading;
	const char* action;
	const char* hint;
};

inline PracticeWords PracticeMessage(vr::PracticeStep step) {
	switch (step) {
	case vr::PracticeStep::Retry:
		return {"Try again", "Let go of both grips.", "Bring your hands back to the gold ring."};
	case vr::PracticeStep::Pull:
		return {"2. Open", "Pull your hands apart.", "Keep holding both grips."};
	case vr::PracticeStep::Open:
		return {"3. Close", "Bring your hands back together.", "Hold both grips until the inventory closes."};
	case vr::PracticeStep::Done:
		return {"Well done!", "Inventory closed.", "You can let go now."};
	default:
		return {"1. Get ready", "Bring both hands together inside the gold ring.", "Squeeze both grips at once and hold."};
	}
}

}  // namespace obvr::ui
