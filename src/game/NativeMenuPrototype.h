#pragma once
#include "obse/PluginInterface.h"
#include "vr/HandMode.h"
#include "game/HandControls.h"

namespace obvr::game {
void InstallNativeMenuPrototype(const obse::Interface* api);
bool NativeMenuSuppressesLegacy();
bool NativeSettingsAvailable();
bool NativeSettingsOpen();
void RequestNativeSettingsToggle();
bool TakeNativeRecenterRequest();
bool QueueNativeControlTaps(vr::HandControlsWanted& controls);
bool QueueNativeMenuInput(const vr::HandModeResult& input,bool menuMode);
}
