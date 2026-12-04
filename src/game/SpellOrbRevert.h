#pragma once

namespace obvr::game {

// The detour that lets the spell orb go before the engine strips the interpolators of the skeleton it
// hangs in (game/SpellOrbRevertLogic.h: the crash at 0x006C6E0E after a load, and what is read).
// Made once, before the first orb (StepSpellOrb); says in the log whether it was made or why not.
void InstallSpellOrbRevert();

}  // namespace obvr::game
