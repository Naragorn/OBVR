#pragma once

#include "ui/FirstStart.h"
#include "vr/InventoryPractice.h"

namespace obvr::ui {

inline const char* PracticeMessage(vr::PracticeStep step) {
	switch (step) {
	case vr::PracticeStep::Retry:
		return "Let go of both grips.\n\n"
		       "Bring your hands together in the gold ring.\n"
		       "Squeeze both grips at once and hold them.";
	case vr::PracticeStep::Pull:
		return "Keep holding both grips.\n\n"
		       "<---    Pull your hands apart    --->";
	case vr::PracticeStep::Open:
		return "Practice inventory\n"
		       "Iron Sword, Apple, Healing Potion\n\n"
		       "Keep holding both grips.\n"
		       "--->    Bring your hands together to close it    <---";
	case vr::PracticeStep::Done:
		return "Inventory closed. Well done!";
	default:
		return ui::FirstStartTextFor(ui::FirstStartPage::Practice).message;
	}
}

}  // namespace obvr::ui
