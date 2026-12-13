#pragma once

// The alchemy bench's states (docs/alchemy-bench-spec.md, "States and
// transitions"), kept apart from the engine so every flow is tested frame by
// frame (alchemy_bench_test).
//
// Stage 1's route for the content (spec "Ingredients in the bowl", chosen
// 2026-12-03): an ingredient let go over the bowl is taken into the pack the
// game's way at once (its owner and the crime the game's), and the bowl shows
// a copy of its model, OBVR's, with no physics. The bench keeps only a record
// of which kinds lie in the bowl and how far they are ground. So nothing in
// the bowl is ever at Havok's mercy, and nothing can be lost: when the record
// goes (a load, a cell change, the mortar gone, another bowl started) the
// ingredients are simply still in the pack.
//
// One record at a time: the bowl the content lies in. Walking away keeps it;
// coming back finds it as it was.
//
// The machine: Empty -> Filled (an ingredient in) -> Grinding (a share ground)
// -> all ground: the make asked of the game (its own menu, made unseen, for
// one call) -> PotionReady (a bottle waits over the bowl; the potion is in the
// pack already) or Ground (nothing shared: nothing made, nothing lost, the
// ingredients stay and can be taken out; grinding does nothing more). Not in
// combat: the ground bowl waits for the fight to end. While a menu is up
// nothing moves.

#include "core/MathFns.h"
#include "game/AlchemyBenchView.h"
#include "game/AlchemyProbeLogic.h"

namespace obvr::game::alchemy {

enum class BenchState : UInt8 {
	None = static_cast<UInt8>(AlchemyBenchViewState::None),
	Empty = static_cast<UInt8>(AlchemyBenchViewState::Empty),
	Filled = static_cast<UInt8>(AlchemyBenchViewState::Filled),
	Grinding = static_cast<UInt8>(AlchemyBenchViewState::Grinding),
	PotionReady = static_cast<UInt8>(AlchemyBenchViewState::PotionReady),
	Ground = static_cast<UInt8>(AlchemyBenchViewState::Ground),
};

// The game's answer to a make the bench asked for the frame before.
enum class MakeAnswer : UInt8 {
	None,           // nothing asked, or not answered yet
	Made,           // the game made the potion (CreatePotion ran)
	NothingShared,  // the menu's Create was off: nothing made, nothing lost
	Refused,        // the make could not run (the engine not as read, a menu up)
};

struct BenchSettings {
	float strokesPerIngredient = 4.0f;  // the rival's "three or four" (G)
	float bottleWaitSeconds = 45.0f;    // the bottle's display goes after this (the potion is in the pack)
	float bottleRiseSeconds = 0.9f;     // it rises out of the bowl over this
};

struct BenchSlot {
	UInt32 form = 0;     // the ingredient's base form id
	float ground = 0.0f; // 0 whole .. 1 ground
};

struct BenchRecord {
	UInt32 bench = 0;  // the reference the content lies in (0: none)
	BenchSlot slots[kBowlSlots];
	UInt8 count = 0;
	BenchState state = BenchState::None;
	UInt32 inReach = 0;       // the bench in reach this frame
	UInt32 potion = 0;        // the potion made, while its bottle waits
	float bottleSeconds = 0.0f;
	bool makeAsked = false;   // asked this frame, the answer due the next
	bool waitForPeace = false;
	bool makeRefused = false; // the last make could not run: not asked again until the content changes
	UInt32 revision = 0;
};

struct BenchInput {
	float dt = 0.0f;
	bool live = false;        // the bench enabled, the mode on, the player in the world
	bool menuUp = false;      // a menu is up: nothing moves
	bool inCombat = false;
	UInt32 inReach = 0;       // the bench within reach (0: none)
	bool recordGone = false;  // the record's bench is gone (its 3D unloaded, deleted, a load)
	UInt32 drop = 0;          // the base form of an item let go over the bowl in reach
	bool dropIsIngredient = false;
	bool liftOut = false;     // a closed hand lifted out of the bowl in reach without grinding
	UInt32 strokes = 0;       // strokes ground in the bowl in reach this frame
	UInt32 missing = 0;       // bit i: slot i's kind is no longer in the pack
	MakeAnswer answer = MakeAnswer::None;
	UInt32 madePotion = 0;    // with Made: the potion's form id
	bool bottleTaken = false; // a hand closed on the waiting bottle
	bool potionGone = false;  // the waiting bottle's potion is no longer in the pack
};

struct BenchVerdict {
	bool take = false;          // the dropped one goes in: into the pack, its copy into the bowl
	bool refuse = false;        // it stays where it fell (a short double buzz)
	BowlVerdict why = BowlVerdict::Takes;
	UInt32 giveBack = 0;        // this kind dropped into the lifting hand, its copy gone from the bowl
	bool makeNow = false;       // ask the game to make the potion now
	bool forgotten = false;     // the old record's content forgotten (its copies gone; the items are in the pack)
	UInt32 forgottenBench = 0;  // the bench whose copies go
	UInt32 bottle = 0;          // a bottle to show rising out of the bowl (the potion's form id)
	bool bottleGone = false;    // the waiting bottle's copy goes (taken, left behind, timed out)
	UInt32 bottleToHand = 0;    // the potion dropped into the hand that closed on it
	bool changed = false;       // the content changed (revision bumped)
};

inline float GroundShare(const BenchRecord& r) {
	if (r.count == 0) {
		return 0.0f;
	}
	float sum = 0.0f;
	for (UInt32 i = 0; i < r.count; ++i) {
		sum += r.slots[i].ground < 1.0f ? r.slots[i].ground : 1.0f;
	}
	return sum / static_cast<float>(r.count);
}

inline bool AllGround(const BenchRecord& r) {
	if (r.count == 0) {
		return false;
	}
	for (UInt32 i = 0; i < r.count; ++i) {
		if (r.slots[i].ground < 1.0f) {
			return false;
		}
	}
	return true;
}

inline void BumpRevision(BenchRecord& r, BenchVerdict& v) {
	++r.revision;
	v.changed = true;
	r.makeRefused = false;
}

inline void RemoveSlot(BenchRecord& r, UInt32 index) {
	for (UInt32 i = index; i + 1 < r.count; ++i) {
		r.slots[i] = r.slots[i + 1];
	}
	if (r.count > 0) {
		--r.count;
		r.slots[r.count] = BenchSlot{};
	}
}

inline void ForgetContent(BenchRecord& r, BenchVerdict& v) {
	if (r.count > 0 || r.state == BenchState::PotionReady) {
		v.forgotten = true;
		v.forgottenBench = r.bench;
		if (r.state == BenchState::PotionReady) {
			v.bottleGone = true;
		}
		r.count = 0;
		for (BenchSlot& s : r.slots) {
			s = BenchSlot{};
		}
		BumpRevision(r, v);
	}
	r.bench = 0;
	r.potion = 0;
	r.makeAsked = false;
	r.waitForPeace = false;
	r.state = BenchState::Empty;
}

// The state the content says, outside the made and the asked.
inline BenchState ContentState(const BenchRecord& r) {
	if (r.count == 0) {
		return BenchState::Empty;
	}
	for (UInt32 i = 0; i < r.count; ++i) {
		if (r.slots[i].ground > 0.0f) {
			return BenchState::Grinding;
		}
	}
	return BenchState::Filled;
}

namespace bench_detail {

inline void TakeAnswer(BenchRecord& r, const BenchInput& in, BenchVerdict& v) {
	if (!r.makeAsked || in.answer == MakeAnswer::None) {
		return;
	}
	r.makeAsked = false;
	if (in.answer == MakeAnswer::Made) {
		// The game took one of each kind from the pack: the bowl is empty,
		// the bottle waits over it.
		r.count = 0;
		for (BenchSlot& s : r.slots) {
			s = BenchSlot{};
		}
		BumpRevision(r, v);
		r.state = BenchState::PotionReady;
		r.potion = in.madePotion;
		r.bottleSeconds = 0.0f;
		v.bottle = in.madePotion;
	} else if (in.answer == MakeAnswer::NothingShared) {
		r.state = BenchState::Ground;
		++r.revision;
		v.changed = true;
	} else {
		r.makeRefused = true;
	}
}

inline void TakeDrop(BenchRecord& r, const BenchInput& in, BenchVerdict& v) {
	if (in.drop == 0 || in.inReach == 0) {
		return;
	}
	const UInt32 kinds[kBowlSlots] = {r.slots[0].form, r.slots[1].form, r.slots[2].form, r.slots[3].form};
	const bool otherBench = r.bench != in.inReach;
	const BowlVerdict verdict = BowlTakes(kinds, otherBench ? 0 : r.count, in.drop, in.dropIsIngredient);
	if (verdict != BowlVerdict::Takes) {
		v.refuse = true;
		v.why = verdict;
		return;
	}
	if (otherBench) {
		ForgetContent(r, v);  // another bowl started: the old one's items are in the pack
		r.bench = in.inReach;
	} else if (r.state == BenchState::PotionReady) {
		v.bottleGone = true;  // the next potion begun: the bottle's copy goes, the potion is in the pack
		r.potion = 0;
	}
	r.slots[r.count].form = in.drop;
	r.slots[r.count].ground = 0.0f;
	++r.count;
	r.waitForPeace = false;
	v.take = true;
	BumpRevision(r, v);
	r.state = ContentState(r);
}

inline void TakeLift(BenchRecord& r, const BenchInput& in, BenchVerdict& v) {
	if (!in.liftOut || r.count == 0 || r.bench != in.inReach || r.makeAsked) {
		return;
	}
	v.giveBack = r.slots[r.count - 1].form;
	RemoveSlot(r, r.count - 1);
	BumpRevision(r, v);
	r.waitForPeace = false;
	// A ground bowl stays ground (what is left was ground); otherwise by content.
	r.state = r.state == BenchState::Ground && r.count > 0 ? BenchState::Ground : ContentState(r);
}

inline void TakeMissing(BenchRecord& r, const BenchInput& in, BenchVerdict& v) {
	if (in.missing == 0 || r.count == 0) {
		return;
	}
	for (UInt32 i = r.count; i-- > 0;) {
		if ((in.missing & (1u << i)) != 0) {
			RemoveSlot(r, i);
		}
	}
	BumpRevision(r, v);
	r.state = r.state == BenchState::Ground && r.count > 0 ? BenchState::Ground : ContentState(r);
}

inline void TakeStrokes(BenchRecord& r, const BenchInput& in, const BenchSettings& s, BenchVerdict& v) {
	if (in.strokes == 0 || r.count == 0 || r.bench != in.inReach || r.makeAsked ||
	    (r.state != BenchState::Filled && r.state != BenchState::Grinding)) {
		return;  // a ground bowl that shared nothing: grinding does nothing (Nadi, 2026-12-03)
	}
	const float per = s.strokesPerIngredient > 0.0f
	                      ? static_cast<float>(in.strokes) / (s.strokesPerIngredient * static_cast<float>(r.count))
	                      : 1.0f;
	for (UInt32 i = 0; i < r.count; ++i) {
		BenchSlot& slot = r.slots[i];
		slot.ground = slot.ground + per < 1.0f ? slot.ground + per : 1.0f;
	}
	++r.revision;
	v.changed = true;
	r.state = BenchState::Grinding;
}

inline void AskMake(BenchRecord& r, const BenchInput& in, BenchVerdict& v) {
	const bool due = (r.state == BenchState::Grinding || r.state == BenchState::Filled) && AllGround(r);
	if (!due || r.makeAsked || r.makeRefused) {
		return;
	}
	if (in.inCombat) {
		r.waitForPeace = true;  // the game's rule: no alchemy in combat; the bowl waits
		return;
	}
	r.waitForPeace = false;
	r.makeAsked = true;
	v.makeNow = true;
}

inline void StepBottle(BenchRecord& r, const BenchInput& in, const BenchSettings& s, BenchVerdict& v) {
	if (r.state != BenchState::PotionReady) {
		return;
	}
	r.bottleSeconds += in.dt;
	if (in.potionGone) {
		// Something took the potion from the pack (Ascension's failed brew
		// removes it about 5 s after the make): no bottle to show or hand over.
		v.bottleGone = true;
	} else if (in.bottleTaken && r.inReach == r.bench) {
		v.bottleToHand = r.potion;
		v.bottleGone = true;
	} else if (r.bottleSeconds >= s.bottleWaitSeconds || r.inReach != r.bench) {
		v.bottleGone = true;  // left behind: the potion is in the pack already
	} else {
		return;
	}
	r.potion = 0;
	r.state = BenchState::Empty;
	++r.revision;
	v.changed = true;
}

}  // namespace bench_detail

inline BenchVerdict StepBench(BenchRecord& r, const BenchInput& in, const BenchSettings& s) {
	BenchVerdict v;
	// The answer to the frame before's make is taken whatever happens now: the
	// game has made the potion (or not) already.
	bench_detail::TakeAnswer(r, in, v);
	if (in.recordGone && r.bench != 0) {
		ForgetContent(r, v);
	}
	if (!in.live || in.menuUp) {
		return v;  // nothing moves while a menu is up or the bench is off
	}
	r.inReach = in.inReach;
	bench_detail::TakeMissing(r, in, v);
	bench_detail::TakeDrop(r, in, v);
	bench_detail::TakeLift(r, in, v);
	bench_detail::TakeStrokes(r, in, s, v);
	bench_detail::AskMake(r, in, v);
	bench_detail::StepBottle(r, in, s, v);
	if (r.count == 0 && r.state != BenchState::PotionReady) {
		r.state = BenchState::Empty;
		if (r.bench != 0 && r.bench != in.inReach) {
			r.bench = 0;  // an empty bowl left behind is no record
		}
	}
	return v;
}

// What the card reads (game/AlchemyBenchView.h): the bench in reach and the
// content if it lies in that bench. `bowlTop` and `benchId` are the engine's.
inline AlchemyBenchView ViewOf(const BenchRecord& r, UInt32 benchId, const NiPoint3& bowlTop) {
	AlchemyBenchView view;
	view.up = r.inReach != 0;
	view.revision = r.revision;
	if (!view.up) {
		return view;
	}
	view.benchRef = benchId;
	view.bowlTop = bowlTop;
	const bool here = r.bench == r.inReach;
	view.state = static_cast<UInt8>(here ? r.state : BenchState::Empty);
	if (here) {
		view.count = r.count;
		for (UInt32 i = 0; i < r.count && i < kBowlSlots; ++i) {
			view.ingredientForms[i] = r.slots[i].form;
		}
		view.groundShare = GroundShare(r);
	}
	return view;
}

// ---- The bowl's geometry (spec "Probe 1") ----

// A bowl in its model's own frame, game units: its axis (x, y), its rim and
// its inner floor (z), its inner radius.
struct BowlShape {
	float axisX = -0.43f;
	float axisY = 0.0f;
	float rimZ = 2.37f;
	float floorZ = -5.0f;
	float innerRadius = 4.0f;
};

// The vanilla mortars' bowl, read from the files' vertices (spec Probe 1, D):
// the apprentice to master models and the novice's (its one shape holds the
// same two pieces).
constexpr BowlShape kVanillaBowl{};

// A bowl from its shape's data bound, for a model not read (the mixing bowl, a
// mod's): the ratios of the vanilla bowl's own bound (centre z -1.62, r 5.94:
// the rim 0.67 r over the centre, the floor 0.57 r under it, the inner radius
// 0.67 r). G for any other model.
inline BowlShape BowlOfBound(const NiPoint3& centre, float radius) {
	BowlShape b;
	b.axisX = centre.x;
	b.axisY = centre.y;
	b.rimZ = centre.z + 0.67f * radius;
	b.floorZ = centre.z - 0.57f * radius;
	b.innerRadius = 0.67f * radius;
	return b;
}

// What grinds at a bench: the pestle when the model has it as a shape of its
// own (the apprentice to master mortars: two shapes), else the closed hand
// (the novice's one shape - until the split, spec open question 4 -, the
// mixing bowl, a mod's model). Nadi, 2026-12-03.
enum class GrindTool : UInt8 { Pestle, Fist };

inline char LowerAscii(char c) { return c >= 'A' && c <= 'Z' ? static_cast<char>(c - 'A' + 'a') : c; }

inline bool PathContains(const char* path, const char* lowerWord) {
	if (path == nullptr) {
		return false;
	}
	for (; *path != '\0'; ++path) {
		const char* a = path;
		const char* b = lowerWord;
		while (*a != '\0' && *b != '\0' && LowerAscii(*a) == *b) {
			++a;
			++b;
		}
		if (*b == '\0') {
			return true;
		}
	}
	return false;
}

inline GrindTool ToolOfModel(const char* modelPath, UInt32 shapeCount) {
	return PathContains(modelPath, "mortarpestle") && !PathContains(modelPath, "mortarpestlenovice") && shapeCount == 2
	           ? GrindTool::Pestle
	           : GrindTool::Fist;
}

// Whether the vanilla bowl's numbers hold for a model: the vanilla mortar
// files (all five share the bowl, spec Probe 1).
inline bool VanillaBowlModel(const char* modelPath) {
	return PathContains(modelPath, "clutter\\magesguild\\mortarpestle");
}

// A world point in the bowl's own frame, metres: the origin the middle of the
// rim, z the bowl's up. `rot`, `pos`, `scale`: the mortar's root node's world
// transform; `unitsPerMetre`: the game's units in a metre.
inline NiPoint3 BowlMetres(const NiMatrix33& rot, const NiPoint3& pos, float scale, const BowlShape& bowl,
                           const NiPoint3& world, float unitsPerMetre) {
	const NiPoint3 d = world - pos;
	const float s = scale > 0.0f ? scale : 1.0f;
	// rot^T * d / s: the point in the model's frame, units.
	NiPoint3 local;
	local.x = (rot.data[0][0] * d.x + rot.data[1][0] * d.y + rot.data[2][0] * d.z) / s;
	local.y = (rot.data[0][1] * d.x + rot.data[1][1] * d.y + rot.data[2][1] * d.z) / s;
	local.z = (rot.data[0][2] * d.x + rot.data[1][2] * d.y + rot.data[2][2] * d.z) / s;
	const float k = unitsPerMetre > 0.0f ? s / unitsPerMetre : 0.0f;
	return NiPoint3{(local.x - bowl.axisX) * k, (local.y - bowl.axisY) * k, (local.z - bowl.rimZ) * k};
}

// The bowl's own numbers in metres, for the grind (vr/AlchemyGrind.h).
inline float BowlFloorMetres(const BowlShape& b, float scale, float unitsPerMetre) {
	return unitsPerMetre > 0.0f ? (b.floorZ - b.rimZ) * (scale > 0.0f ? scale : 1.0f) / unitsPerMetre : 0.0f;
}

inline float BowlInnerMetres(const BowlShape& b, float scale, float unitsPerMetre) {
	return unitsPerMetre > 0.0f ? b.innerRadius * (scale > 0.0f ? scale : 1.0f) / unitsPerMetre : 0.0f;
}

// Let go over the bowl's mouth (spec "Ingredient over the bowl"): the held
// thing, on the last frame it was held, within the inner rim plus 2 cm of the
// axis, from 3 cm under the rim to 30 cm over it, not thrown faster than
// 2.5 m/s (the rival's number, G).
struct MouthSettings {
	float slackMetres = 0.02f;
	float belowMetres = 0.03f;
	float aboveMetres = 0.30f;
	float maxSpeed = 2.5f;
};

inline bool OverMouth(const NiPoint3& bowlLocal, float innerMetres, float speed, const MouthSettings& s) {
	const float radial = math::Sqrt(bowlLocal.x * bowlLocal.x + bowlLocal.y * bowlLocal.y);
	return radial <= innerMetres + s.slackMetres && bowlLocal.z >= -s.belowMetres && bowlLocal.z <= s.aboveMetres &&
	       speed <= s.maxSpeed;
}

// Where the copy of slot `i` lies in the bowl, the model's frame (units): the
// four on a ring at 45 % of the inner radius, a quarter of the way up from
// the floor. Its scale: fitted to 35 % of the inner radius, shrinking to 40 %
// as it is ground (spec "The grinding gesture", G).
inline NiPoint3 SlotPlace(const BowlShape& b, UInt32 i) {
	static const float kCos[4] = {1.0f, 0.0f, -1.0f, 0.0f};
	static const float kSin[4] = {0.0f, 1.0f, 0.0f, -1.0f};
	const float r = 0.45f * b.innerRadius;
	return NiPoint3{b.axisX + r * kCos[i & 3], b.axisY + r * kSin[i & 3], b.floorZ + 0.25f * (b.rimZ - b.floorZ)};
}

inline float SlotScale(const BowlShape& b, float modelRadius, float ground) {
	const float fit = modelRadius > 0.0f ? 0.35f * b.innerRadius / modelRadius : 1.0f;
	const float whole = fit < 1.0f ? fit : 1.0f;
	const float g = ground < 0.0f ? 0.0f : (ground > 1.0f ? 1.0f : ground);
	return whole * (1.0f - 0.6f * g);
}

// The bottle's height over the floor while it rises (model units): from the
// floor to 12 cm over the rim in `riseSeconds`, eased out.
inline float BottleRise(const BowlShape& b, float seconds, float riseSeconds, float unitsPerMetre, float scale) {
	const float t = riseSeconds > 0.0f ? (seconds < riseSeconds ? seconds / riseSeconds : 1.0f) : 1.0f;
	const float eased = 1.0f - (1.0f - t) * (1.0f - t);
	const float over = unitsPerMetre > 0.0f ? 0.12f * unitsPerMetre / (scale > 0.0f ? scale : 1.0f) : 0.0f;
	return b.floorZ + eased * (b.rimZ + over - b.floorZ);
}

// The vanilla pestle in its model's frame (spec Probe 1, D from the file's
// vertices): its tip resting near the bowl's floor and its top over the rim.
// Held two thirds of the way up from the tip (G).
constexpr NiPoint3 kPestleTip{-0.52f, -0.07f, -3.76f};
constexpr NiPoint3 kPestleTop{4.51f, -0.02f, 5.36f};
constexpr float kPestleGripFraction = 0.65f;

inline NiPoint3 PestleGripLocal() { return kPestleTip + (kPestleTop - kPestleTip) * kPestleGripFraction; }

// The rotation that turns the unit vector `a` onto +y (Rodrigues), so a model
// whose axis is `a` stands along y; identity when `a` is y already, a half
// turn about z when it is -y.
inline NiMatrix33 TurnOntoY(const NiPoint3& a) {
	const NiPoint3 y{0.0f, 1.0f, 0.0f};
	const NiPoint3 v{a.y * y.z - a.z * y.y, a.z * y.x - a.x * y.z, a.x * y.y - a.y * y.x};  // a x y
	const float c = a.y;
	NiMatrix33 r = NiMatrix33::Identity();
	if (c < -0.9999f) {
		r.data[0][0] = -1.0f;
		r.data[1][1] = -1.0f;
		return r;
	}
	const float k = 1.0f / (1.0f + c);
	r.data[0][0] = 1.0f - k * (v.y * v.y + v.z * v.z);
	r.data[0][1] = -v.z + k * v.x * v.y;
	r.data[0][2] = v.y + k * v.x * v.z;
	r.data[1][0] = v.z + k * v.x * v.y;
	r.data[1][1] = 1.0f - k * (v.x * v.x + v.z * v.z);
	r.data[1][2] = -v.x + k * v.y * v.z;
	r.data[2][0] = -v.y + k * v.x * v.z;
	r.data[2][1] = v.x + k * v.y * v.z;
	r.data[2][2] = 1.0f - k * (v.x * v.x + v.y * v.y);
	return r;
}

inline NiPoint3 Unit(const NiPoint3& v) {
	const float l = math::Sqrt(v.LengthSquared());
	return l > 1e-6f ? v * (1.0f / l) : NiPoint3{0.0f, 0.0f, 1.0f};
}

// The harness's feed mark (game/AlchemyBench.cpp FeedForHarness):
// "alchemy-feed-<form id in hex>[-anything]" names the kind to feed, 0 when
// it names none ("alchemy-feed", "alchemy-feed-x"): any kind then.
inline UInt32 FeedFormOfMark(const char* mark) {
	static const char kPrefix[] = "alchemy-feed-";
	if (!MarkStartsWith(mark, kPrefix)) {
		return 0;
	}
	UInt32 value = 0;
	UInt32 digits = 0;
	for (const char* c = mark + sizeof(kPrefix) - 1; *c != '\0' && *c != '-'; ++c, ++digits) {
		const int nibble = *c >= '0' && *c <= '9'   ? *c - '0'
		                   : *c >= 'a' && *c <= 'f' ? *c - 'a' + 10
		                   : *c >= 'A' && *c <= 'F' ? *c - 'A' + 10
		                                            : -1;
		if (nibble < 0 || digits >= 8) {
			return 0;
		}
		value = (value << 4) | static_cast<UInt32>(nibble);
	}
	return value;
}

// The menu's first make costs 45-48 ms (its file read and build, spec Probe 2);
// made once, unseen and taken down at once, the next make costs about 6 ms.
// Warmed while the view is black (the game's fade after a load, which the
// compositor shows black whatever the frame's length), else as the player walks
// up to a bench, so it never lands on the drop. A load drops what the warm kept
// (harness 20261213-212153-slot2: warmed inside the load, the first make still
// 47 ms), so `warmed` is cleared at every load - and never while a load runs
// (its frames still step: 20261213-213111-slot1 warmed mid-load, for nothing).
// Only with no menu up.
inline bool WarmMenuNow(bool warmed, bool benchNear, bool viewBlack, bool menuUp, bool loading, bool live) {
	return !warmed && (benchNear || viewBlack) && !menuUp && !loading && live;
}

}  // namespace obvr::game::alchemy
