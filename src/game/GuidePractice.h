#pragma once

#include "game/NativeMenuHost.h"
#include "core/Log.h"
#include "ui/PracticeMessage.h"
#include "vr/InventoryPractice.h"

namespace obvr::game {

// Owned by the guide. The hand frame can only reach it while this page is up.
vr::InventoryPractice* ActivePractice();

struct GuidePractice {
	vr::InventoryPractice gesture;
	vr::PracticeStep shown = vr::PracticeStep::Ready;

	ui::FirstStartChoice Tick() {
		if (gesture.step != shown) {
			shown = gesture.step;
			const char* words = ui::PracticeMessage(shown);
			const bool ok = native::Text("user1", words);
			OBVR_LOG("Inventory practice: %s%s", words, ok ? "" : " (a UI update command failed)");
		}
		return gesture.doneSeconds >= 0.8f ? ui::FirstStartChoice::Next : ui::FirstStartChoice::None;
	}
};

}  // namespace obvr::game
