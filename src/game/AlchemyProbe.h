#pragma once

namespace obvr::game {

// Debug.AlchemyProbe (docs/alchemy-bench-spec.md, "Probe 1" and "Probe 2"): at
// a hand script's mark named alchemy-* (game/AlchemyProbeLogic.h ActionOfMark):
//   alchemy-tree     every apparatus reference within 300 units of the player:
//                    its node tree with each object's class, name, flags,
//                    local place, world bound, a geometry's vertex count and
//                    data bound, its collision object's class, and the Havok
//                    body's world box ("Alchemy probe: tree ...")
//   alchemy-predict  the nearest mortar's base form and the ingredients the
//                    player carries (up to four kinds, the first in the pack's
//                    order) put into the game's own alchemy menu, made unseen
//                    and taken down within the call: the potion's name, effect
//                    lines and weight as its tiles hold them, the interface's
//                    state before, after the take-down and after the restore
//   alchemy-create   the same, then the menu's own Create (0x00594CA0): the
//                    ingredients' counts before and after, the potion's form
//                    and its count in the pack
//   alchemy-menu     the game's alchemy menu, open: the same ingredients set
//                    as its own selection does, its tiles read the same way
//   alchemy-after    the interface's state now, against the last probe's
// Called every frame in the hand update; does nothing unless the setting is
// on and a mark was reached this frame. Off by default.
void ProbeAlchemyAtMark(const char* mark);

}  // namespace obvr::game
