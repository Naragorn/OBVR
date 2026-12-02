#include "game/FirstStartSettings.h"

#include "core/Config.h"
#include "core/Log.h"

namespace obvr::game {

void SaveFirstStartChoice(ui::FirstStartChoice choice) {
	if (choice == ui::FirstStartChoice::Right || choice == ui::FirstStartChoice::Left) {
		const bool left = choice == ui::FirstStartChoice::Left;
		const bool saved = SaveSetting("Hands", "LeftHanded", left ? "1" : "0");
		if (saved) GetConfig().hands.leftHanded = left;
		OBVR_LOG("Native menus: first start - %s-handed %s", left ? "left" : "right", saved ? "saved" : "could not be saved");
	}
	if (choice == ui::FirstStartChoice::RunBySwing || choice == ui::FirstStartChoice::RunByStick) {
		const bool swing = choice == ui::FirstStartChoice::RunBySwing;
		const bool saved = SaveSetting("Hands", "ArmSwingRun", swing ? "1" : "0");
		if (saved) GetConfig().hands.armSwing.enabled = swing;
		OBVR_LOG("Native menus: first start - running by %s %s", swing ? "swung arms" : "the left stick",
		         saved ? "saved" : "could not be saved");
	}
}

}  // namespace obvr::game
