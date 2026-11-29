#pragma once

// [HandHud]'s per-element keys - <Element>Place, <Element>Opacity,
// <Element>Size for every HUD element (vr/HandHud.h kHudElementKeys) - read
// as one step of the key table (core/Config.cpp), its keys named there for
// the INI audit. Moved out of Config.cpp unchanged on 2026-11-29 (the size
// ratchet, tests/function-sizes.txt).

namespace obvr {

struct Config;

void ReadHandHudElementsStep(Config& config, const char* path);

}  // namespace obvr
