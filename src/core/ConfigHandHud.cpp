#include "core/ConfigHandHud.h"

#include <cstdio>

#include "core/Config.h"
#include "core/ConfigRead.h"
#include "core/Log.h"

namespace obvr {

void ReadHandHudElementsStep(Config& config, const char* path) {
	using config_read::ReadFloat;
	using config_read::ReadText;
	vr::HandHudSettings& hh = config.hands.handHud;
	for (UInt32 e = 0; e < vr::kHudElementCount; ++e) {
		char key[40];
		char word[16] = {};
		std::snprintf(key, sizeof(key), "%sPlace", vr::kHudElementKeys[e]);
		ReadText("HandHud", key, word, sizeof(word), path);
		if (word[0] != 0 && !vr::ParseHudPlace(word, hh.element[e].place)) {
			OBVR_LOG("Config: [HandHud] %s=%s is not view, left, right, sky or off - kept %s", key, word,
			         vr::kHudPlaceNames[static_cast<UInt32>(hh.element[e].place)]);
		}
		std::snprintf(key, sizeof(key), "%sOpacity", vr::kHudElementKeys[e]);
		hh.element[e].opacity = ReadFloat("HandHud", key, hh.element[e].opacity, path);
		std::snprintf(key, sizeof(key), "%sSize", vr::kHudElementKeys[e]);
		hh.element[e].size = ReadFloat("HandHud", key, hh.element[e].size, path);
	}
}

}  // namespace obvr
