#pragma once

#include "game/NativeMenuHost.h"
#include "core/Log.h"
#include "ui/FirstStart.h"
#include "vr/InventoryPractice.h"

namespace obvr::game {

// Owned by the guide. The hand frame can only reach it while this page is up.
vr::InventoryPractice* ActivePractice();

inline bool WriteGuideSections(const char* message) {
	char lines[6][80];
	if (!ui::GuideLines(message, lines)) return false;
	const char* traits[] = {"user7", "user1", "user8", "user9", "user10", "user11"};
	bool ok = true;
	for (int i = 0; i < 6; ++i) ok = native::Text(traits[i], lines[i]) && ok;
	return ok;
}

inline bool WritePractice(vr::PracticeStep step) {
	const auto words = ui::PracticeMessage(step);
	bool ok = native::Text("user7", words.heading);
	ok = native::Text("user1", words.action) && ok;
	ok = native::Text("user8", words.hint) && ok;
	OBVR_LOG("Inventory practice: %s%s", words.action, ok ? "" : " (a UI update command failed)");
	return ok;
}

struct GuidePractice {
	vr::InventoryPractice gesture;
	vr::PracticeStep shown = vr::PracticeStep::Ready;

	ui::FirstStartChoice Tick() {
		if (gesture.step != shown) {
			shown = gesture.step;
			WritePractice(shown);
		}
		return gesture.doneSeconds >= 0.8f ? ui::FirstStartChoice::Next : ui::FirstStartChoice::None;
	}
};

}  // namespace obvr::game
