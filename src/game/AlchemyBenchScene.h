#pragma once

// What the alchemy bench shows in the world (docs/alchemy-bench-spec.md):
// copies of OBVR's own, with no collision, hung under the mortar's root node
// so they go wherever the mortar goes (on a table, carried in a hand):
// - each ingredient in the bowl as a copy of its model (game/OwnedNode.h
//   LoadModelCopy, its collision object let go), shrinking as it is ground;
// - the made potion's bottle rising out of the bowl;
// - the pestle in the main hand: the model's own pestle shape hidden (its
//   app-culled bit, as OBVR hides first-person nodes) and a clone of it placed
//   at the hand each frame; put back as it was when let go.
// Each copy carries OBVR's reference, so a mortar whose 3D goes (a cell
// unloaded) only drops the copy.

#include "core/Types.h"
#include "game/AlchemyBenchLogic.h"
#include "game/GameTypes.h"

namespace obvr::game::alchemy_scene {

struct BenchModel {
	UInt32 ref = 0;
	UInt32 formId = 0;
	UInt32 baseForm = 0;
	NiAVObject* root = nullptr;
	alchemy::BowlShape bowl;
	alchemy::GrindTool tool = alchemy::GrindTool::Fist;
	NiAVObject* pestleShape = nullptr;  // the model's own pestle (Pestle benches)
	const char* path = nullptr;
};

// The mortar reference's model read: its root, its bowl, whether its pestle
// is a shape of its own. False when the reference has no 3D.
bool ReadBenchModel(UInt32 ref, BenchModel& out);

// A world point at the bowl's rim middle (for the card) and in the bowl's frame.
NiPoint3 BowlTopWorld(const BenchModel& m);
NiPoint3 ToBowl(const BenchModel& m, const NiPoint3& world, float unitsPerMetre);

// ---- The ingredients' copies ----

// A copy of the ingredient's model put in the bowl's slot `slot` (the model's
// path from its base form); `radiusUnits` its world bound's radius. False with
// `why` when the model would not load or hang.
bool ShowSlot(const BenchModel& m, UInt32 slot, UInt32 baseForm, float radiusUnits, const char*& why);

// The copies kept as the record says: in its order, at their places, each
// shrunk by its ground share; a copy whose kind left the record dropped.
void SyncSlots(const BenchModel& m, const alchemy::BenchRecord& r);

// Every copy dropped (the record forgotten, the bench gone).
void DropSlots();

// How many copies hang now (for the trace).
UInt32 SlotsShown();

// ---- The bottle ----

bool ShowBottle(const BenchModel& m, UInt32 potionForm, const char*& why);
void PlaceBottle(const BenchModel& m, float seconds, float riseSeconds, float unitsPerMetre);
void DropBottle();
bool BottleWorld(NiPoint3& out);

// ---- The pestle ----

// The model's pestle hidden and its clone made; false with `why` when not.
bool TakePestle(const BenchModel& m, const char*& why);
// The clone at the main hand: its grip at `grip`, its axis along the hand's
// weapon node's y (a blade's way out of the fist, the tip out the other end).
// `tipWorld` answers where its tip is.
void PlacePestle(const BenchModel& m, const NiMatrix33& handRot, const NiPoint3& grip, NiPoint3& tipWorld);
// Its grip in the world as it lies in the bowl (where a hand takes it).
NiPoint3 PestleGripWorld(const BenchModel& m);
void PutPestleBack();
bool PestleHeld();

// The novice's split (spec open question 4): its one shape cloned, and said
// whether the clone shares the world's geometry data. For a hand script's mark.
void ProbeSplit(const BenchModel& m);

// Everything of the bench's taken out of the world (the bench off, a load).
void DropAll();

}  // namespace obvr::game::alchemy_scene
