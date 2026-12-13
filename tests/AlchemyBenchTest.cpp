// Checks the alchemy bench's state machine (game/AlchemyBenchLogic.h) frame by
// frame: every flow of the spec's states (docs/alchemy-bench-spec.md), and on
// every frame the no-flicker invariants of what the card reads (the view):
// never a state that contradicts the content, never content that changed
// without the revision, never a share going back while the content stays.

#include <cmath>
#include <cstdio>
#include <cstdlib>

#include "game/AlchemyBenchLogic.h"

using namespace obvr;
using namespace obvr::game;
using namespace obvr::game::alchemy;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

constexpr UInt32 kBenchA = 0xA001;
constexpr UInt32 kBenchB = 0xB002;
constexpr UInt32 kApple = 0x3365D;
constexpr UInt32 kCarrot = 0x33666;
constexpr UInt32 kPotato = 0x3368C;
constexpr UInt32 kRice = 0x33690;
constexpr UInt32 kHeart = 0xCD51C;
constexpr UInt32 kPotion = 0xFF000F8E;

// One bench run frame by frame, the view checked on every frame.
struct Run {
	BenchRecord r;
	BenchSettings s;
	AlchemyBenchView last;
	bool haveLast = false;
	UInt32 frames = 0;
	UInt32 broken = 0;  // frames whose view broke an invariant
	float dt = 1.0f / 90.0f;

	BenchInput Base() const {
		BenchInput in;
		in.dt = dt;
		in.live = true;
		in.inReach = kBenchA;
		return in;
	}

	BenchVerdict Step(const BenchInput& in) {
		const BenchVerdict v = StepBench(r, in, s);
		++frames;
		CheckView(ViewOf(r, r.inReach, NiPoint3{1.0f, 2.0f, 3.0f}), v);
		return v;
	}

	BenchVerdict Frame() { return Step(Base()); }

	void CheckView(const AlchemyBenchView& view, const BenchVerdict& v) {
		bool ok = view.count <= kBowlSlots;
		const BenchState st = static_cast<BenchState>(view.state);
		if (view.up) {
			ok = ok && (st == BenchState::PotionReady || st == BenchState::Empty ? view.count == 0 : view.count > 0);
		}
		ok = ok && view.groundShare >= 0.0f && view.groundShare <= 1.0f;
		if (haveLast) {
			bool contentMoved = view.count != last.count;
			for (UInt32 i = 0; i < kBowlSlots; ++i) {
				contentMoved = contentMoved || view.ingredientForms[i] != last.ingredientForms[i];
			}
			const bool sameBench = view.up == last.up && view.benchRef == last.benchRef;
			if (sameBench && contentMoved) {
				ok = ok && view.revision != last.revision && v.changed;
			}
			ok = ok && view.revision >= last.revision;
			if (sameBench && !contentMoved && view.count > 0) {
				ok = ok && view.groundShare >= last.groundShare;  // a share never goes back
			}
		}
		if (!ok) {
			++broken;
			std::printf("    frame %u broke the view: state %u count %u share %.3f rev %u\n", frames, view.state,
			            view.count, static_cast<double>(view.groundShare), view.revision);
		}
		last = view;
		haveLast = true;
	}

	BenchVerdict Drop(UInt32 form, bool ingredient = true) {
		BenchInput in = Base();
		in.drop = form;
		in.dropIsIngredient = ingredient;
		return Step(in);
	}

	BenchVerdict Strokes(UInt32 n, bool combat = false) {
		BenchInput in = Base();
		in.strokes = n;
		in.inCombat = combat;
		return Step(in);
	}

	BenchVerdict Answer(MakeAnswer a, UInt32 potion = 0) {
		BenchInput in = Base();
		in.answer = a;
		in.madePotion = potion;
		return Step(in);
	}
};

void TestFilling() {
	std::printf("filling\n");
	Run run;
	BenchVerdict v = run.Frame();
	Check(run.r.state == BenchState::Empty && !v.take, "a bench in reach, nothing in it: empty");
	v = run.Drop(kApple);
	Check(v.take && !v.refuse && v.changed, "an ingredient let go over the bowl goes in");
	Check(run.r.state == BenchState::Filled && run.r.count == 1 && run.r.bench == kBenchA, "the bowl is filled");
	v = run.Drop(kApple);
	Check(v.refuse && v.why == BowlVerdict::AlreadyIn && run.r.count == 1, "a second of a kind is refused");
	v = run.Drop(0x1234, false);
	Check(v.refuse && v.why == BowlVerdict::NotIngredient && run.r.count == 1, "not an ingredient is refused");
	run.Drop(kCarrot);
	run.Drop(kPotato);
	v = run.Drop(kRice);
	Check(v.take && run.r.count == 4, "four kinds go in");
	v = run.Drop(kHeart);
	Check(v.refuse && v.why == BowlVerdict::Full && run.r.count == 4, "a fifth kind finds the bowl full");
	BenchInput noBench = run.Base();
	noBench.inReach = 0;
	noBench.drop = kHeart;
	noBench.dropIsIngredient = true;
	v = run.Step(noBench);
	Check(!v.take && !v.refuse, "a drop with no bench in reach is nothing of the bench's");
	Check(run.broken == 0, "the view held on every frame");
}

void TestSpamDrops() {
	std::printf("spam\n");
	Run run;
	UInt32 takes = 0;
	UInt32 refusals = 0;
	for (UInt32 i = 0; i < 200; ++i) {
		const BenchVerdict v = run.Drop(kApple);
		takes += v.take ? 1 : 0;
		refusals += v.refuse ? 1 : 0;
	}
	Check(takes == 1 && refusals == 199, "the same kind let go 200 frames running goes in once");
	UInt32 gives = 0;
	for (UInt32 i = 0; i < 50; ++i) {
		BenchInput in = run.Base();
		in.liftOut = true;
		gives += run.Step(in).giveBack != 0 ? 1 : 0;
	}
	Check(gives == 1 && run.r.count == 0 && run.r.state == BenchState::Empty,
	      "a lift spammed 50 frames gives the one back once, then the bowl is empty");
	Check(run.broken == 0, "the view held on every frame");
}

// Grinds until the make is asked; answers how many stroke frames it took.
UInt32 GrindToMake(Run& run, UInt32 perFrame = 1, bool combat = false) {
	for (UInt32 i = 0; i < 1000; ++i) {
		if (run.Strokes(perFrame, combat).makeNow) {
			return i + 1;
		}
		if (combat && run.r.waitForPeace) {
			return i + 1;
		}
	}
	return 0;
}

void TestGrindAndMake() {
	std::printf("grind and make\n");
	Run run;
	run.Drop(kApple);
	run.Drop(kCarrot);
	BenchVerdict v = run.Strokes(1);
	Check(run.r.state == BenchState::Grinding && std::fabs(GroundShare(run.r) - 0.125f) < 1e-4f,
	      "a stroke in a bowl of two grinds an eighth (four strokes each)");
	const UInt32 frames = GrindToMake(run);
	Check(frames == 7, "seven more strokes and the make is asked");
	Check(run.r.makeAsked && std::fabs(GroundShare(run.r) - 1.0f) < 1e-4f, "all ground, the make awaited");
	v = run.Strokes(1);
	Check(!v.makeNow && !v.changed, "while the make is awaited a stroke does nothing and nothing is asked twice");
	BenchInput lift = run.Base();
	lift.liftOut = true;
	v = run.Step(lift);
	Check(v.giveBack == 0 && run.r.count == 2, "while the make is awaited nothing is taken out");
	v = run.Answer(MakeAnswer::Made, kPotion);
	Check(run.r.state == BenchState::PotionReady && run.r.count == 0 && v.bottle == kPotion && v.changed,
	      "made: the bowl empty, the bottle shown");
	v = run.Strokes(3);
	Check(!v.changed && run.r.state == BenchState::PotionReady, "grinding an empty bowl with a bottle does nothing");
	BenchInput take = run.Base();
	take.bottleTaken = true;
	v = run.Step(take);
	Check(v.bottleToHand == kPotion && v.bottleGone && run.r.state == BenchState::Empty,
	      "the bottle taken: into the hand, the bench empty");
	Check(run.broken == 0, "the view held on every frame");
}

void TestManyStrokesAtOnce() {
	std::printf("strokes at once\n");
	Run run;
	run.Drop(kApple);
	const BenchVerdict v = run.Strokes(50);
	Check(v.makeNow && std::fabs(GroundShare(run.r) - 1.0f) < 1e-6f, "fifty strokes in one frame grind to one, no more");
	Check(run.broken == 0, "the view held");
}

void TestNothingShared() {
	std::printf("nothing shared\n");
	Run run;
	run.Drop(kHeart);
	run.Drop(kApple);
	GrindToMake(run);
	BenchVerdict v = run.Answer(MakeAnswer::NothingShared);
	Check(run.r.state == BenchState::Ground && run.r.count == 2 && v.changed && v.bottle == 0,
	      "nothing shared: nothing made, the ingredients stay ground");
	v = run.Strokes(4);
	Check(!v.changed && !v.makeNow && run.r.state == BenchState::Ground, "grinding a ground bowl does nothing");
	BenchInput lift = run.Base();
	lift.liftOut = true;
	v = run.Step(lift);
	Check(v.giveBack == kApple && run.r.count == 1 && run.r.state == BenchState::Ground,
	      "the top one taken back out, the rest stays ground");
	v = run.Frame();
	Check(!v.makeNow, "taking one out does not ask the make again by itself");
	v = run.Drop(kCarrot);
	Check(v.take && run.r.state == BenchState::Grinding, "another kind in: grinding again");
	const UInt32 frames = GrindToMake(run);
	Check(frames > 0 && run.r.makeAsked, "ground through, the make is asked again");
	run.Answer(MakeAnswer::Made, kPotion);
	Check(run.r.state == BenchState::PotionReady, "and this time made");
	Check(run.broken == 0, "the view held on every frame");
}

void TestCombat() {
	std::printf("combat\n");
	Run run;
	run.Drop(kApple);
	GrindToMake(run, 1, true);
	Check(run.r.waitForPeace && !run.r.makeAsked, "ground in combat: the make waits");
	BenchInput fight = run.Base();
	fight.inCombat = true;
	BenchVerdict v = run.Step(fight);
	Check(!v.makeNow, "still in combat: nothing asked");
	v = run.Frame();
	Check(v.makeNow && run.r.makeAsked && !run.r.waitForPeace, "the fight over: the make asked");
	Check(run.broken == 0, "the view held");
}

void TestMenuFreezes() {
	std::printf("menu\n");
	Run run;
	run.Drop(kApple);
	BenchInput menu = run.Base();
	menu.menuUp = true;
	menu.drop = kCarrot;
	menu.dropIsIngredient = true;
	menu.strokes = 3;
	menu.liftOut = true;
	const UInt32 rev = run.r.revision;
	BenchVerdict v = run.Step(menu);
	Check(!v.take && !v.refuse && v.giveBack == 0 && run.r.revision == rev && run.r.count == 1,
	      "a menu up: no drop, no stroke, no lift");
	GrindToMake(run);
	Check(run.r.makeAsked, "the make asked");
	menu = run.Base();
	menu.menuUp = true;
	menu.answer = MakeAnswer::Made;
	menu.madePotion = kPotion;
	v = run.Step(menu);
	Check(run.r.state == BenchState::PotionReady && v.bottle == kPotion,
	      "a menu opening the frame after the make: the answer is still taken");
	for (UInt32 i = 0; i < 90 * 60; ++i) {
		BenchInput up = run.Base();
		up.menuUp = true;
		run.Step(up);
	}
	Check(run.r.state == BenchState::PotionReady, "a minute in the menu: the bottle's time does not run");
	Check(run.broken == 0, "the view held");
}

void TestWalkingAway() {
	std::printf("walking away\n");
	Run run;
	run.Drop(kApple);
	run.Strokes(2);
	const float share = GroundShare(run.r);
	BenchInput away = run.Base();
	away.inReach = 0;
	for (UInt32 i = 0; i < 300; ++i) {
		run.Step(away);
	}
	const AlchemyBenchView gone = ViewOf(run.r, 0, NiPoint3{});
	Check(!gone.up && run.r.bench == kBenchA && run.r.count == 1, "out of reach: the view down, the content kept");
	run.Frame();
	Check(run.r.count == 1 && std::fabs(GroundShare(run.r) - share) < 1e-6f, "back: the same content, as ground");
	Check(run.broken == 0, "the view held");
}

void TestAnotherBench() {
	std::printf("another bench\n");
	Run run;
	run.Drop(kApple);
	BenchInput atB = run.Base();
	atB.inReach = kBenchB;
	BenchVerdict v = run.Step(atB);
	const AlchemyBenchView atBView = ViewOf(run.r, kBenchB, NiPoint3{});
	Check(atBView.up && atBView.count == 0 && atBView.state == static_cast<UInt8>(BenchState::Empty) && !v.forgotten,
	      "at another bench: it shows empty, the first keeps its content");
	atB.drop = kApple;  // the same kind is fine in another bowl
	atB.dropIsIngredient = true;
	v = run.Step(atB);
	Check(v.take && v.forgotten && v.forgottenBench == kBenchA && run.r.bench == kBenchB && run.r.count == 1,
	      "an ingredient into the other bowl: the first bowl's content forgotten (its items in the pack)");
	Check(run.broken == 0, "the view held");
}

void TestRecordGone() {
	std::printf("record gone\n");
	Run run;
	run.Drop(kApple);
	run.Drop(kCarrot);
	BenchInput gone = run.Base();
	gone.recordGone = true;
	gone.inReach = 0;
	BenchVerdict v = run.Step(gone);
	Check(v.forgotten && v.forgottenBench == kBenchA && run.r.count == 0 && run.r.bench == 0,
	      "a load or a cell change: the record forgotten, the items in the pack");
	gone.live = false;
	v = run.Step(gone);
	Check(!v.forgotten, "forgotten once");
	// Also while the bench is off: the record still goes.
	Run off;
	off.Drop(kApple);
	BenchInput offGone = off.Base();
	offGone.live = false;
	offGone.recordGone = true;
	v = off.Step(offGone);
	Check(v.forgotten && off.r.count == 0, "gone while the bench is off: forgotten too");
	// A bottle waiting when the bench goes.
	Run made;
	made.Drop(kApple);
	GrindToMake(made);
	made.Answer(MakeAnswer::Made, kPotion);
	BenchInput madeGone = made.Base();
	madeGone.recordGone = true;
	v = made.Step(madeGone);
	Check(v.bottleGone && made.r.state == BenchState::Empty, "a waiting bottle's copy goes with the bench");
	Check(run.broken == 0 && off.broken == 0 && made.broken == 0, "the view held");
}

void TestMissing() {
	std::printf("missing from the pack\n");
	Run run;
	run.Drop(kApple);
	run.Drop(kCarrot);
	run.Drop(kPotato);
	BenchInput miss = run.Base();
	miss.missing = 0b101;
	BenchVerdict v = run.Step(miss);
	Check(v.changed && run.r.count == 1 && run.r.slots[0].form == kCarrot,
	      "kinds no longer in the pack leave the bowl (the first and third)");
	miss.missing = 0b1;
	run.Step(miss);
	Check(run.r.count == 0 && run.r.state == BenchState::Empty, "the last one gone: empty");
	Check(run.broken == 0, "the view held");
}

void TestBottleLeft() {
	std::printf("bottle left\n");
	Run run;
	run.Drop(kApple);
	GrindToMake(run);
	run.Answer(MakeAnswer::Made, kPotion);
	UInt32 frames = 0;
	BenchVerdict v;
	std::srand(7);
	do {
		BenchInput in = run.Base();
		in.dt = (1.0f / 120.0f) + (static_cast<float>(std::rand() % 1000) / 1000.0f) * (1.0f / 30.0f - 1.0f / 120.0f);
		v = run.Step(in);
		++frames;
	} while (!v.bottleGone && frames < 100000);
	Check(v.bottleGone && v.bottleToHand == 0 && run.r.state == BenchState::Empty,
	      "a bottle not taken goes after its wait, jittered frames (the potion stays in the pack)");
	Check(run.r.bottleSeconds >= 45.0f && run.r.bottleSeconds < 45.04f, "after 45 s, not a frame late");
	Run walk;
	walk.Drop(kApple);
	GrindToMake(walk);
	walk.Answer(MakeAnswer::Made, kPotion);
	BenchInput away = walk.Base();
	away.inReach = 0;
	v = walk.Step(away);
	Check(v.bottleGone && v.bottleToHand == 0, "walking away from a waiting bottle: its copy goes");
	BenchInput take = walk.Base();
	take.bottleTaken = true;
	v = walk.Step(take);
	Check(v.bottleToHand == 0, "and it cannot be taken after");
	Run next;
	next.Drop(kApple);
	GrindToMake(next);
	next.Answer(MakeAnswer::Made, kPotion);
	v = next.Drop(kCarrot);
	Check(v.take && v.bottleGone && next.r.state == BenchState::Filled,
	      "the next ingredient in while the bottle waits: the copy goes, the next potion begins");
	Check(run.broken == 0 && walk.broken == 0 && next.broken == 0, "the view held");
}

// A mod took the made potion out of the pack (Ascension's failed brew, about
// 5 s after the make - 11 of 19 grind runs on 2026-12-05 handed nothing).
void TestBottlePotionGone() {
	std::printf("bottle whose potion left the pack\n");
	Run run;
	run.Drop(kApple);
	GrindToMake(run);
	run.Answer(MakeAnswer::Made, kPotion);
	BenchInput still = run.Base();
	BenchVerdict v = run.Step(still);
	Check(!v.bottleGone && run.r.state == BenchState::PotionReady, "the bottle waits while the pack holds the potion");
	BenchInput gone = run.Base();
	gone.potionGone = true;
	v = run.Step(gone);
	Check(v.bottleGone && v.bottleToHand == 0 && run.r.state == BenchState::Empty && run.r.potion == 0,
	      "the potion gone from the pack: the bottle goes, nothing for a hand");
	BenchInput take = run.Base();
	take.bottleTaken = true;
	v = run.Step(take);
	Check(v.bottleToHand == 0, "and a hand closing after finds nothing");
	Run both;
	both.Drop(kApple);
	GrindToMake(both);
	both.Answer(MakeAnswer::Made, kPotion);
	BenchInput grab = both.Base();
	grab.bottleTaken = true;
	grab.potionGone = true;
	v = both.Step(grab);
	Check(v.bottleGone && v.bottleToHand == 0, "taken in the frame its potion is found gone: nothing handed over");
	Check(run.broken == 0 && both.broken == 0, "the view held");
}

void TestRefused() {
	std::printf("refused make\n");
	Run run;
	run.Drop(kApple);
	GrindToMake(run);
	BenchVerdict v = run.Answer(MakeAnswer::Refused);
	Check(run.r.makeRefused && !v.makeNow, "the make could not run");
	UInt32 asked = 0;
	for (UInt32 i = 0; i < 200; ++i) {
		asked += run.Frame().makeNow ? 1 : 0;
	}
	Check(asked == 0, "not asked again every frame (4-6 ms each)");
	run.Drop(kCarrot);
	asked = GrindToMake(run) > 0 ? 1 : 0;
	Check(asked == 1, "a change of content asks again");
	Check(run.broken == 0, "the view held");
}

void TestOffAndNoAnswer() {
	std::printf("off\n");
	Run run;
	BenchInput off = run.Base();
	off.live = false;
	off.drop = kApple;
	off.dropIsIngredient = true;
	const BenchVerdict v = run.Step(off);
	Check(!v.take && !v.refuse && run.r.count == 0, "the bench off: a drop is nothing of its");
	Run stray;
	stray.Drop(kApple);
	const BenchVerdict w = stray.Answer(MakeAnswer::Made, kPotion);
	Check(w.bottle == 0 && stray.r.state == BenchState::Filled, "an answer nobody asked for is ignored");
}

void TestWarm() {
	std::printf("warm menu\n");
	Check(WarmMenuNow(false, true, false, false, false, true), "a bench near, not warmed: warm now");
	Check(WarmMenuNow(false, false, true, false, false, true), "the view black, no bench near: warm now");
	Check(WarmMenuNow(false, true, true, false, false, true), "a bench near in the black: warm now");
	Check(!WarmMenuNow(true, true, true, false, false, true), "warmed once until the next load");
	Check(!WarmMenuNow(false, false, false, false, false, true), "no bench near, the view shown: not yet");
	Check(!WarmMenuNow(false, true, false, true, false, true), "a menu up: never");
	Check(!WarmMenuNow(false, false, true, true, false, true), "a menu up in the black: never");
	Check(!WarmMenuNow(false, true, true, false, false, false), "the bench off: never");
	Check(!WarmMenuNow(false, true, true, false, true, true), "a load running: never");
}

void TestView() {
	std::printf("view\n");
	BenchRecord r;
	AlchemyBenchView v = ViewOf(r, 0, NiPoint3{});
	Check(!v.up && v.state == 0 && v.count == 0, "nothing in reach: the view is down");
	r.inReach = kBenchA;
	r.bench = kBenchA;
	r.count = 2;
	r.state = BenchState::Grinding;
	r.slots[0] = BenchSlot{kApple, 0.5f};
	r.slots[1] = BenchSlot{kCarrot, 1.0f};
	r.revision = 9;
	v = ViewOf(r, 0x0006E312, NiPoint3{4.0f, 5.0f, 6.0f});
	Check(v.up && v.benchRef == 0x0006E312 && v.count == 2 && v.ingredientForms[1] == kCarrot &&
	          std::fabs(v.groundShare - 0.75f) < 1e-6f && v.state == 3 && v.revision == 9 && v.bowlTop.z == 6.0f,
	      "the view carries the bench, its content, the share, the state and the revision");
	Check(static_cast<UInt8>(BenchState::Ground) == static_cast<UInt8>(AlchemyBenchViewState::Ground) &&
	          static_cast<UInt8>(BenchState::PotionReady) == static_cast<UInt8>(AlchemyBenchViewState::PotionReady),
	      "the logic's states are the view's");
}


void TestGeometry() {
	std::printf("geometry\n");
	Check(ToolOfModel("Clutter\\MagesGuild\\MortarPestleApprentice.NIF", 2) == GrindTool::Pestle,
	      "the apprentice mortar's two shapes: the pestle grinds");
	Check(ToolOfModel("Clutter\\MagesGuild\\MortarPestleMaster.NIF", 2) == GrindTool::Pestle, "the master's too");
	Check(ToolOfModel("Clutter\\MagesGuild\\MortarPestleNovice.NIF", 1) == GrindTool::Fist,
	      "the novice's one shape: the closed hand grinds");
	Check(ToolOfModel("Clutter\\MagesGuild\\MortarPestleNovice.NIF", 2) == GrindTool::Fist,
	      "the novice's path stays the hand's whatever its shapes");
	Check(ToolOfModel("Clutter\\LowerClass\\LowerClassBowl02.NIF", 2) == GrindTool::Fist, "the mixing bowl: the hand");
	Check(ToolOfModel("MOO\\Clutter\\Alchemy\\mortarpestle.nif", 3) == GrindTool::Fist,
	      "a mod's mortar with three shapes: the hand");
	Check(ToolOfModel(nullptr, 2) == GrindTool::Fist, "no path: the hand");
	Check(VanillaBowlModel("Clutter\\MagesGuild\\MortarPestleJourneyMan.NIF"), "the vanilla bowl's numbers for vanilla");
	Check(!VanillaBowlModel("MOO\\Clutter\\Alchemy\\mortarpestle.nif"), "not for a mod's");
	const BowlShape fromBound = BowlOfBound(NiPoint3{-0.43f, 0.0f, -1.62f}, 5.94f);
	Check(std::fabs(fromBound.rimZ - kVanillaBowl.rimZ) < 0.05f && std::fabs(fromBound.floorZ - kVanillaBowl.floorZ) < 0.05f &&
	          std::fabs(fromBound.innerRadius - kVanillaBowl.innerRadius) < 0.05f,
	      "the bound's ratios give the vanilla bowl back from its own bound");
	// A mortar turned 90 degrees about z, at (100, 200, 50), scale 1: its
	// local +x is the world's +y.
	NiMatrix33 rot{};
	rot.data[0][1] = -1.0f;
	rot.data[1][0] = 1.0f;
	rot.data[2][2] = 1.0f;
	const float upm = 70.0f;
	const NiPoint3 rimWorld = NiPoint3{100.0f, 200.0f, 50.0f} + rot * NiPoint3{kVanillaBowl.axisX, 0.0f, kVanillaBowl.rimZ};
	NiPoint3 b = BowlMetres(rot, NiPoint3{100.0f, 200.0f, 50.0f}, 1.0f, kVanillaBowl, rimWorld, upm);
	Check(std::fabs(b.x) < 1e-4f && std::fabs(b.y) < 1e-4f && std::fabs(b.z) < 1e-4f, "the rim's middle is the origin");
	b = BowlMetres(rot, NiPoint3{100.0f, 200.0f, 50.0f}, 1.0f, kVanillaBowl, rimWorld + NiPoint3{0.0f, 7.0f, 0.0f}, upm);
	Check(std::fabs(b.x - 0.1f) < 1e-4f && std::fabs(b.y) < 1e-4f, "7 units along the world's y is 10 cm along the bowl's x");
	b = BowlMetres(rot, NiPoint3{100.0f, 200.0f, 50.0f}, 2.0f, kVanillaBowl,
	               NiPoint3{100.0f, 200.0f, 50.0f} + rot * NiPoint3{kVanillaBowl.axisX * 2.0f, 0.0f, kVanillaBowl.rimZ * 2.0f + 14.0f}, upm);
	Check(std::fabs(b.z - 0.2f) < 1e-4f, "a mortar at scale 2: its rim twice as high, metres still metres");
	Check(std::fabs(BowlFloorMetres(kVanillaBowl, 1.0f, 70.0f) + 0.1053f) < 1e-3f, "the floor 10.5 cm under the rim");
	Check(std::fabs(BowlInnerMetres(kVanillaBowl, 1.0f, 70.0f) - 0.0571f) < 1e-3f, "the inner radius 5.7 cm");
	const MouthSettings ms;
	Check(OverMouth(NiPoint3{0.02f, 0.0f, 0.10f}, 0.057f, 1.0f, ms), "10 cm over the middle: over the mouth");
	Check(OverMouth(NiPoint3{0.07f, 0.0f, 0.0f}, 0.057f, 1.0f, ms), "at the rim's edge plus slack: over it");
	Check(!OverMouth(NiPoint3{0.09f, 0.0f, 0.05f}, 0.057f, 1.0f, ms), "beside the bowl: not");
	Check(!OverMouth(NiPoint3{0.0f, 0.0f, 0.40f}, 0.057f, 1.0f, ms), "40 cm over it: not");
	Check(!OverMouth(NiPoint3{0.0f, 0.0f, -0.06f}, 0.057f, 1.0f, ms), "under the bowl: not");
	Check(!OverMouth(NiPoint3{0.0f, 0.0f, 0.05f}, 0.057f, 3.0f, ms), "thrown at 3 m/s: not");
	const NiPoint3 p0 = SlotPlace(kVanillaBowl, 0);
	const NiPoint3 p2 = SlotPlace(kVanillaBowl, 2);
	Check(p0.z > kVanillaBowl.floorZ && p0.z < kVanillaBowl.rimZ && std::fabs((p0.x + p2.x) * 0.5f - kVanillaBowl.axisX) < 1e-4f,
	      "the slots lie in the bowl, round its axis");
	Check(std::fabs(SlotScale(kVanillaBowl, 7.0f, 0.0f) - 0.2f) < 1e-4f, "an apple's radius 7 fitted to 35 % of the bowl");
	Check(std::fabs(SlotScale(kVanillaBowl, 7.0f, 1.0f) - 0.08f) < 1e-4f, "ground: 40 % of that");
	Check(std::fabs(SlotScale(kVanillaBowl, 1.0f, 0.0f) - 1.0f) < 1e-4f, "a small one is never blown up");
	Check(std::fabs(BottleRise(kVanillaBowl, 0.0f, 0.9f, 70.0f, 1.0f) - kVanillaBowl.floorZ) < 1e-4f &&
	          std::fabs(BottleRise(kVanillaBowl, 5.0f, 0.9f, 70.0f, 1.0f) - (kVanillaBowl.rimZ + 8.4f)) < 1e-3f,
	      "the bottle rises from the floor to 12 cm over the rim and stays");
	float last = -1e9f;
	bool rising = true;
	for (UInt32 i = 0; i <= 90; ++i) {
		const float h = BottleRise(kVanillaBowl, static_cast<float>(i) / 90.0f, 0.9f, 70.0f, 1.0f);
		rising = rising && h >= last;
		last = h;
	}
	Check(rising, "it never sinks on the way up (no snap)");
}


void TestPestle() {
	std::printf("pestle\n");
	const NiPoint3 axis = Unit(kPestleTop - kPestleTip);
	const NiPoint3 onY = TurnOntoY(axis) * axis;
	Check(std::fabs(onY.x) < 1e-4f && std::fabs(onY.y - 1.0f) < 1e-4f && std::fabs(onY.z) < 1e-4f,
	      "the pestle's axis turned onto y");
	const NiMatrix33 r = TurnOntoY(axis);
	Check(std::fabs(Determinant(r) - 1.0f) < 1e-4f, "a rotation, not a mirror");
	const NiPoint3 down = TurnOntoY(NiPoint3{0.0f, -1.0f, 0.0f}) * NiPoint3{0.0f, -1.0f, 0.0f};
	Check(std::fabs(down.y - 1.0f) < 1e-4f, "minus y turned onto y");
	const NiPoint3 same = TurnOntoY(NiPoint3{0.0f, 1.0f, 0.0f}) * NiPoint3{1.0f, 0.0f, 0.0f};
	Check(std::fabs(same.x - 1.0f) < 1e-4f, "y onto y: nothing turned");
	const NiPoint3 g = PestleGripLocal();
	Check(g.z > kVanillaBowl.rimZ - 1.0f && g.z < kPestleTop.z, "held over the rim, under its top");
}


void TestFeedMark() {
	std::printf("feed mark\n");
	Check(FeedFormOfMark("alchemy-feed-00033666") == 0x00033666, "the kind named");
	Check(FeedFormOfMark("alchemy-feed-0003365D-in-menu") == 0x0003365D, "a suffix after the kind");
	Check(FeedFormOfMark("alchemy-feed") == 0, "no kind: any");
	Check(FeedFormOfMark("alchemy-feed-carrot") == 0, "not hexadecimal: any");
	Check(FeedFormOfMark("alchemy-feed-123456789") == 0, "past eight digits: any");
	Check(FeedFormOfMark("alchemy-place") == 0 && FeedFormOfMark(nullptr) == 0, "another mark or none: 0");
}

}  // namespace

int main() {
	TestFilling();
	TestSpamDrops();
	TestGrindAndMake();
	TestManyStrokesAtOnce();
	TestNothingShared();
	TestCombat();
	TestMenuFreezes();
	TestWalkingAway();
	TestAnotherBench();
	TestRecordGone();
	TestMissing();
	TestBottleLeft();
	TestBottlePotionGone();
	TestRefused();
	TestOffAndNoAnswer();
	TestWarm();
	TestView();
	TestGeometry();
	TestPestle();
	TestFeedMark();
	if (g_failures != 0) {
		std::printf("%d FAILED\n", g_failures);
		return 1;
	}
	std::printf("all passed\n");
	return 0;
}
