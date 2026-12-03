#pragma once

// The alchemy bench's reads of the world and its one call into the game's
// alchemy (game/AlchemyBench.cpp is the frame): the mortars near the player,
// the bench in reach, the thing the engine's grab holds and lets go, whether
// the bowl's kinds are still in the pack, the potion made through the game's
// own menu (game/AlchemyUnseenMenu.h), and the harness's placing of a mortar.

#include "core/Types.h"
#include "game/AlchemyBenchLogic.h"
#include "game/AlchemyBenchScene.h"

namespace obvr::game::alchemy_world {

constexpr UInt32 kMaxCandidates = 8;

struct Candidates {
	UInt32 refs[kMaxCandidates] = {};
	UInt32 count = 0;
};

UInt32 PlayerCell();
bool IsMortarRef(UInt32 ref);

// The player's cell walked for mortars within `metres` of `eyes` (once a
// second, never per frame).
void Scan(Candidates& c, const NiPoint3& eyes, float metres, float unitsPerMetre);

// The nearest candidate whose bowl is within `metres` of the eyes; the mortar
// the engine's grab holds is in reach wherever it is.
bool FindInReach(const Candidates& c, const NiPoint3& eyes, float metres, float unitsPerMetre,
                 alchemy_scene::BenchModel& out);

// The reference `ref` still the mortar `formId` with the 3D `root`.
bool StillTheSame(UInt32 ref, UInt32 formId, const NiAVObject* root);

// What the engine's grab held on its last frame.
struct Held {
	UInt32 ref = 0;
	UInt32 base = 0;
	NiPoint3 pos = {0.0f, 0.0f, 0.0f};
	float speed = 0.0f;   // m/s
	float radius = 0.0f;  // its world bound's, units
	bool ingredient = false;
	bool item = false;
};

// The grab followed; answers the reference let go this frame (0 none).
// `ignore`: the bench's own mortar (held to carry it).
UInt32 FollowHeld(Held& held, UInt32 ignore, float dt, float unitsPerMetre);

// Bit i set when the record's slot i's kind is no longer in the pack.
UInt32 MissingMask(const alchemy::BenchRecord& r);

// The potion made through the game's own menu, made unseen for this call,
// with the mortar's own quality: Made with its form id, NothingShared, or
// Refused (a menu up, the engine not as read). Logs its times.
alchemy::MakeAnswer MakePotion(UInt32 mortarBase, const alchemy::BenchRecord& r, UInt32& potionId);

// The menu made and taken down once, unseen, so its file's first read (59 ms)
// lands while the player walks up and not on the drop.
bool WarmMenu(UInt32 mortarBase);

// The harness: the nearest mortar set down `forwardMetres` before the eyes and
// `rightMetres` to their right, on the floor under them (the console's setpos
// and setangle) - beside the spot ahead where the scenarios drop ingredients,
// so a hand pulling one does not take the mortar.
bool PlaceForHarness(const NiPoint3& eyes, const NiMatrix33& eyesRot, float forwardMetres, float rightMetres,
                     float unitsPerMetre);

// The harness: the loose ingredient lying nearest the eyes within `metres`
// (the cell's list walked once), 0 for none.
UInt32 NearestLooseIngredient(const NiPoint3& eyes, float metres, float unitsPerMetre);

}  // namespace obvr::game::alchemy_world
