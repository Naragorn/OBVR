// Checks the name of what a hand holds (game/HeldNameLogic.h): which hold is
// named, what the pick's info call is given frame by frame - holding, letting
// go, pointing after - and where the Target row hangs meanwhile
// (camera/HeldNameRow.h), frame by frame with the row's ease (game::StepAnchor)
// as the camera pass runs it: no frame without the name, no jump, no wobble.

#include <cstdio>

#include "camera/HeldNameRow.h"
#include "game/HeldNameLogic.h"
#include "game/PickHold.h"

using namespace obvr;
using namespace obvr::game;
using obvr::camera::HeldRowInput;
using obvr::camera::HeldRowMode;
using obvr::camera::HeldRowOut;
using obvr::camera::HeldRowState;
using obvr::camera::StepHeldRow;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance = 1.0e-3f) {
	const float d = a - b;
	return d <= tolerance && d >= -tolerance;
}

bool NearPoint(const NiPoint3& a, const NiPoint3& b, float tolerance = 1.0e-3f) {
	return Near(a.x, b.x, tolerance) && Near(a.y, b.y, tolerance) && Near(a.z, b.z, tolerance);
}

float Distance(const NiPoint3& a, const NiPoint3& b) {
	const NiPoint3 d = a - b;
	return math::Sqrt(d.LengthSquared());
}

constexpr UInt32 kSword = 0x81000010;
constexpr UInt32 kApple = 0x81000020;
constexpr UInt32 kTable = 0x81000030;
constexpr float kDt = 1.0f / 90.0f;

HeldNameInput Holding(UInt32 ref, UInt8 type) {
	HeldNameInput in;
	in.enabled = true;
	in.holding = true;
	in.heldRef = ref;
	in.formType = type;
	return in;
}

void TestVerdict() {
	std::printf("Which hold is named\n");
	HeldNameInput in = Holding(kApple, 0x19);
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::Shown, "an ingredient held: shown");
	in.enabled = false;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::Off, "the setting off: off");
	in = Holding(kApple, 0x19);
	in.holding = false;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::NotHolding, "the grab not running: nothing held");
	in = Holding(0, 0x19);
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::NotHolding, "the grab running on no reference: nothing held");
	Check(HeldNameVerdictFor(Holding(kSword, 0x15)) == HeldNameVerdict::Shown, "a book or a scroll: shown");
	Check(HeldNameVerdictFor(Holding(kSword, 0x21)) == HeldNameVerdict::Shown, "a weapon held as an object: shown");
	Check(HeldNameVerdictFor(Holding(kSword, 0x1B)) == HeldNameVerdict::Shown, "clutter (misc): shown");
	Check(HeldNameVerdictFor(Holding(kSword, 0x28)) == HeldNameVerdict::Shown, "a potion: shown");
	Check(HeldNameVerdictFor(Holding(kTable, 0x1C)) == HeldNameVerdict::NotAnItem, "a static (a dummy's hanging part): no");
	Check(HeldNameVerdictFor(Holding(kTable, 0x23)) == HeldNameVerdict::NotAnItem, "a body: no");
	Check(HeldNameVerdictFor(Holding(kTable, 0x12)) == HeldNameVerdict::NotAnItem, "an activator (a hinged sign): no");
	in = Holding(kSword, 0x1A);
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::NotAnItem, "a lamp of the cell: no");
	in.carriableLight = true;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::Shown, "a torch: shown");
	in = Holding(kApple, 0x19);
	in.refFlags = kInfoRefusedRefFlag | 0x400;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::EngineRefuses, "a reference the game's info hides: not given");
	in.refFlags = 0x400;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::Shown, "other flags: shown");
	in = Holding(kTable, 0x1C);
	in.enabled = false;
	Check(HeldNameVerdictFor(in) == HeldNameVerdict::Off, "off comes before every other refusal");
}

InfoCallFrame Frame(HeldNameVerdict v, UInt32 held, UInt32 pick, bool lastThere = true, bool pickFar = false) {
	InfoCallFrame f;
	f.verdict = v;
	f.heldRef = held;
	f.lastHeldThere = lastThere;
	f.pickRef = pick;
	f.pickOutOfReach = pickFar;
	f.dt = kDt;
	return f;
}

void TestInfoCall() {
	std::printf("What the pick's info call is given\n");
	{
		InfoCallState s;
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, kTable, true, true));
		Check(a.ref == kTable && a.outOfReach && a.source == InfoCallSource::Pick, "no hold: the pick's own, its reach kept");
	}
	{
		InfoCallState s;
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, kTable, true, true));
		Check(a.ref == kApple && !a.outOfReach && a.source == InfoCallSource::Held,
		      "holding: the held thing, in reach, over whatever the ray crosses");
		const InfoCallArgs b = StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		Check(b.ref == kApple && b.source == InfoCallSource::Held, "the next frame the same: no change");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		UInt32 letGoFrames = 0;
		UInt32 firstPick = 0;
		for (UInt32 i = 1; i <= 40; ++i) {
			const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
			if (a.source == InfoCallSource::LetGo && a.ref == kApple && firstPick == 0) {
				++letGoFrames;
			} else if (firstPick == 0) {
				firstPick = i;
				Check(a.ref == 0 && a.source == InfoCallSource::Pick, "after the grace: the pick's own (nothing)");
			}
		}
		const UInt32 graceFrames = static_cast<UInt32>(kPickHoldGraceSeconds / kDt);
		Check(letGoFrames + 1 >= graceFrames && letGoFrames <= graceFrames + 1,
		      "let go with nothing under the pick: the thing kept for the pick's grace, 0.15 s");
		const InfoCallArgs after = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
		Check(after.source == InfoCallSource::Pick, "the grace does not come back");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, kApple));
		Check(a.ref == kApple && a.source == InfoCallSource::Pick, "let go and the pick on it again: the pick's own, the same");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, kSword, true, true));
		Check(a.ref == kSword && a.outOfReach && a.source == InfoCallSource::Pick, "let go and pointing at another: pointing wins");
		const InfoCallArgs b = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
		Check(b.ref == 0 && b.source == InfoCallSource::Pick, "... and the grace is over for good");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0, false));
		Check(a.ref == 0 && a.source == InfoCallSource::Pick, "let go and gone (taken): never named again");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::Off, 0, 0));
		Check(a.ref == 0 && a.source == InfoCallSource::Pick, "the setting switched off: at once the pick's own");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::NotAnItem, kTable, 0));
		Check(a.ref == 0 && a.source == InfoCallSource::Pick, "a hold of something else that is not named: the pick's own");
		const InfoCallArgs b = StepInfoCall(s, Frame(HeldNameVerdict::EngineRefuses, kSword, kTable));
		Check(b.ref == kTable && b.source == InfoCallSource::Pick, "a hold the game hides: the pick's own");
	}
	{
		InfoCallState s;
		StepInfoCall(s, Frame(HeldNameVerdict::Shown, kApple, 0));
		StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
		const InfoCallArgs a = StepInfoCall(s, Frame(HeldNameVerdict::Shown, kSword, 0));
		Check(a.ref == kSword && a.source == InfoCallSource::Held, "another grab during the grace: the new thing");
		StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
		const InfoCallArgs b = StepInfoCall(s, Frame(HeldNameVerdict::NotHolding, 0, 0));
		Check(b.ref == kSword && b.source == InfoCallSource::LetGo, "... and its own grace after it");
	}
}

HeldRowInput Row(UInt32 given, UInt32 info, bool up, bool bound, const NiPoint3& centre = NiPoint3{0, 0, 100},
                 float radius = 8.0f) {
	HeldRowInput in;
	in.heldNameRef = given;
	in.infoRef = info;
	in.infoUp = up;
	in.haveBound = bound;
	in.centre = centre;
	in.radius = radius;
	return in;
}

void TestRowModes() {
	std::printf("The row's mode\n");
	{
		HeldRowState s;
		Check(StepHeldRow(s, Row(0, kTable, true, false)).mode == HeldRowMode::None, "no hold shown: the pointing row decides");
	}
	{
		HeldRowState s;
		const NiPoint3 c{10.0f, 20.0f, 100.0f};
		const HeldRowOut a = StepHeldRow(s, Row(kApple, kApple, true, true, c, 8.0f));
		Check(a.mode == HeldRowMode::Held && a.ref == kApple, "the element on the held thing: Held");
		Check(NearPoint(a.wanted, vr::TargetHangPoint(c, true, c, 8.0f)), "under its bound as the pointing row under a small thing");
		Check(NearPoint(a.wanted, NiPoint3{10.0f, 20.0f, 100.0f - 8.0f - vr::kTargetHangGapUnits}),
		      "its middle, its radius and the gap below");
		Check(a.firstHeldFrame, "the first frame says so");
		const HeldRowOut b = StepHeldRow(s, Row(kApple, kApple, true, true, NiPoint3{12.0f, 20.0f, 104.0f}, 14.0f));
		Check(!b.firstHeldFrame, "the second does not");
		Check(NearPoint(b.wanted, NiPoint3{12.0f, 20.0f, 104.0f - 8.0f - vr::kTargetHangGapUnits}),
		      "the bound grows: the first radius stays, the middle is followed");
	}
	{
		HeldRowState s;
		const NiPoint3 c{0.0f, 0.0f, 100.0f};
		const HeldRowOut a = StepHeldRow(s, Row(kSword, kSword, true, true, c, 60.0f));
		Check(NearPoint(a.wanted, NiPoint3{0.0f, 0.0f, 100.0f - vr::kTargetHangMaxDropUnits - vr::kTargetHangGapUnits}),
		      "a long thing: no more than the pointing row's most below its middle");
	}
	{
		HeldRowState s;
		Check(StepHeldRow(s, Row(kApple, kSword, true, true)).mode == HeldRowMode::Old,
		      "the element still on the thing before: Old, where it was");
		Check(StepHeldRow(s, Row(kApple, kSword, true, true)).ref == kSword, "... the old thing's row");
		Check(StepHeldRow(s, Row(kApple, 0, false, true)).mode == HeldRowMode::Hidden, "nothing up yet: hidden");
		Check(StepHeldRow(s, Row(kApple, kSword, false, true)).mode == HeldRowMode::Hidden, "the old one no longer up: hidden");
		const HeldRowOut a = StepHeldRow(s, Row(kApple, kApple, true, true));
		Check(a.mode == HeldRowMode::Held && a.firstHeldFrame, "then the held thing's: Held, its first frame");
	}
	{
		HeldRowState s;
		Check(StepHeldRow(s, Row(kApple, kApple, true, false)).mode == HeldRowMode::Hidden, "no bound read yet: hidden");
		const HeldRowOut a = StepHeldRow(s, Row(kApple, kApple, true, true, NiPoint3{0, 0, 50}, 5.0f));
		Check(a.mode == HeldRowMode::Held && a.firstHeldFrame, "the bound read: Held, the first frame");
		const HeldRowOut b = StepHeldRow(s, Row(kApple, kApple, true, false));
		Check(b.mode == HeldRowMode::Held && NearPoint(b.wanted, a.wanted), "the bound lost for a frame: the last point");
	}
	{
		HeldRowState s;
		StepHeldRow(s, Row(kApple, kApple, true, true, NiPoint3{0, 0, 50}, 5.0f));
		const HeldRowOut a = StepHeldRow(s, Row(0, 0, true, false));
		Check(a.mode == HeldRowMode::Old && a.ref == kApple, "let go, the name fading with nothing new: Old on it");
		const HeldRowOut b = StepHeldRow(s, Row(0, 0, false, false));
		Check(b.mode == HeldRowMode::None, "the element down: the pointing row");
		Check(StepHeldRow(s, Row(0, 0, true, false)).mode == HeldRowMode::None, "... and the old one is forgotten");
	}
	{
		HeldRowState s;
		StepHeldRow(s, Row(kApple, kApple, true, true));
		Check(StepHeldRow(s, Row(0, kApple, true, false)).mode == HeldRowMode::None,
		      "let go and the pick on it: the pointing row, on the same thing");
		Check(StepHeldRow(s, Row(0, 0, true, false)).mode == HeldRowMode::None, "... nothing kept from the hold after");
	}
	{
		HeldRowState s;
		StepHeldRow(s, Row(kApple, kApple, true, true, NiPoint3{0, 0, 50}, 5.0f));
		StepHeldRow(s, Row(0, kSword, true, false));
		Check(StepHeldRow(s, Row(0, 0, true, false)).mode == HeldRowMode::None, "let go and pointing at another: never back");
	}
	{
		HeldRowState s;
		StepHeldRow(s, Row(kApple, kApple, true, true, NiPoint3{0, 0, 50}, 5.0f));
		const HeldRowOut a = StepHeldRow(s, Row(kSword, kSword, true, true, NiPoint3{0, 0, 50}, 12.0f));
		Check(a.firstHeldFrame && NearPoint(a.wanted, NiPoint3{0, 0, 50.0f - 12.0f - vr::kTargetHangGapUnits}),
		      "another thing held: its own first frame and its own radius");
	}
}

// The camera pass's Target row for one frame, as CameraHook.cpp runs it with
// a hold shown: the mode's thing and point through the row's ease. Returns
// whether the row is shown; `hang` its point.
struct RowSim {
	HeldRowState held;
	AnchorState anchor;
};

bool SimFrame(RowSim& sim, const HeldRowInput& in, const NiPoint3& pointingWanted, UInt32 pointingRef, NiPoint3& hang,
              UInt32& shownRef) {
	const HeldRowOut h = StepHeldRow(sim.held, in);
	if (h.mode == HeldRowMode::Hidden) {
		shownRef = 0;
		return false;
	}
	shownRef = h.mode == HeldRowMode::None ? pointingRef : h.ref;
	const bool anchorKnown = sim.anchor.valid && sim.anchor.ref == shownRef;
	const bool onThing = h.mode == HeldRowMode::Held || (h.mode == HeldRowMode::None && pointingRef != 0);
	if (shownRef == 0 || !(onThing || anchorKnown)) {
		return false;
	}
	NiPoint3 wanted = sim.anchor.point;
	if (h.mode == HeldRowMode::Held) {
		wanted = h.wanted;
	} else if (h.mode == HeldRowMode::None) {
		wanted = pointingWanted;
	}
	hang = StepAnchor(sim.anchor, shownRef, wanted, kDt, kAnchorSeconds, kAnchorGlideSeconds);
	return true;
}

void TestFrames() {
	std::printf("Frame by frame: grab, hold, let go\n");
	const NiPoint3 centre{0.0f, 50.0f, 100.0f};
	const float radius = 6.0f;
	const NiPoint3 pointingHang = vr::TargetHangPoint(NiPoint3{2.0f, 48.0f, 101.0f}, true, centre, radius);
	RowSim sim;
	NiPoint3 hang{};
	UInt32 ref = 0;
	bool allShown = true;
	// Pointing at the apple: the pointing row on it.
	for (int i = 0; i < 30; ++i) {
		allShown = SimFrame(sim, Row(0, kApple, true, false), pointingHang, kApple, hang, ref) && allShown;
	}
	Check(allShown && ref == kApple && NearPoint(hang, pointingHang, 0.01f), "pointing: the row under the apple");
	// Grabbed; the hand lifts it 30 units over 30 frames.
	float worstStep = 0.0f;
	bool sameThing = true;
	NiPoint3 last = hang;
	for (int i = 1; i <= 30; ++i) {
		const NiPoint3 c{centre.x, centre.y, centre.z + static_cast<float>(i)};
		allShown = SimFrame(sim, Row(kApple, kApple, true, true, c, radius), pointingHang, kApple, hang, ref) && allShown;
		sameThing = sameThing && ref == kApple;
		const float step = Distance(hang, last);
		worstStep = step > worstStep ? step : worstStep;
		last = hang;
	}
	Check(allShown && sameThing, "the grab: every frame shown, every frame the apple's");
	Check(worstStep < 1.2f, "no jump: no frame moves the row more than the hand moves the apple (1 unit a frame)");
	// Held still, the body wobbling 1 unit up and down every frame on its spring.
	float wobble = 0.0f;
	NiPoint3 previous = hang;
	for (int i = 0; i < 60; ++i) {
		const float z = centre.z + 30.0f + ((i % 2) == 0 ? 1.0f : -1.0f);
		SimFrame(sim, Row(kApple, kApple, true, true, NiPoint3{centre.x, centre.y, z}, radius), pointingHang, kApple, hang, ref);
		if (i > 20) {
			const float step = Distance(hang, previous);
			wobble = step > wobble ? step : wobble;
		}
		previous = hang;
	}
	Check(wobble < 0.3f, "the spring's wobble filtered: the row moves under a third of a unit a frame for 2 units of shake");
	// The bound grows as it turns: the row stays.
	const NiPoint3 heldCentre{centre.x, centre.y, centre.z + 30.0f};
	for (int i = 0; i < 40; ++i) {
		SimFrame(sim, Row(kApple, kApple, true, true, heldCentre, radius), pointingHang, kApple, hang, ref);
	}
	const NiPoint3 before = hang;
	SimFrame(sim, Row(kApple, kApple, true, true, heldCentre, radius * 3.0f), pointingHang, kApple, hang, ref);
	Check(Distance(hang, before) < 0.01f, "the bound grows: the row does not move");
	// Let go: two frames of the grace (the info call keeps it), then the pick on it again.
	bool shownLetGo = SimFrame(sim, Row(kApple, kApple, true, true, heldCentre, radius), pointingHang, kApple, hang, ref);
	shownLetGo = SimFrame(sim, Row(kApple, kApple, true, true, heldCentre, radius), pointingHang, kApple, hang, ref) && shownLetGo;
	const NiPoint3 droppedHang = vr::TargetHangPoint(heldCentre, true, heldCentre, radius);
	const NiPoint3 atLetGo = hang;
	const bool pointedAgain = SimFrame(sim, Row(0, kApple, true, false), droppedHang, kApple, hang, ref);
	Check(shownLetGo && pointedAgain && ref == kApple, "let go: shown on every frame, the same thing");
	Check(Distance(hang, atLetGo) < 0.5f, "... and the row does not jump to the pointing row's place");
}

void TestOtherThingTaken() {
	std::printf("Frame by frame: the grab takes another thing than the one named\n");
	const NiPoint3 swordHang{0.0f, 0.0f, 80.0f};
	RowSim sim;
	NiPoint3 hang{};
	UInt32 ref = 0;
	for (int i = 0; i < 30; ++i) {
		SimFrame(sim, Row(0, kSword, true, false), swordHang, kSword, hang, ref);
	}
	const NiPoint3 swordAt = hang;
	// The grab holds the apple; the element fades the sword's name out for
	// five frames, is down for two, then shows the apple's.
	bool stayed = true;
	for (int i = 0; i < 5; ++i) {
		const bool shown = SimFrame(sim, Row(kApple, kSword, true, true, NiPoint3{30, 0, 100}, 5.0f), swordHang, kTable, hang, ref);
		stayed = stayed && shown && ref == kSword && Distance(hang, swordAt) < 0.01f;
	}
	Check(stayed, "the old name fading: where it was, never at the pick's new hits");
	bool hidden = true;
	for (int i = 0; i < 2; ++i) {
		hidden = !SimFrame(sim, Row(kApple, 0, false, true, NiPoint3{30, 0, 100}, 5.0f), swordHang, kTable, hang, ref) && hidden;
	}
	Check(hidden, "the element down: no row");
	const bool shown = SimFrame(sim, Row(kApple, kApple, true, true, NiPoint3{30, 0, 100}, 5.0f), swordHang, kTable, hang, ref);
	Check(shown && ref == kApple, "the apple's name up: its row, the first frame");
	Check(Distance(hang, swordAt) < Distance(swordAt, vr::TargetHangPoint(NiPoint3{30, 0, 100}, true, NiPoint3{30, 0, 100}, 5.0f)),
	      "... gliding over from where the sword's was, as the pointing row does from thing to thing");
}

}  // namespace

// The crash of 2026-11-29: a held dagger (80536B6C) pulled to the hand, taken
// and readied - the reference deleted in that frame, the row still given it.
void TestGivenGone() {
	using obvr::game::HeldNameGivenNow;
	Check(HeldNameGivenNow(kSword, kSword, true) == kSword, "the held thing still there: the row may read it");
	Check(HeldNameGivenNow(kSword, kSword, false) == 0, "the held thing taken and deleted: the row reads nothing");
	Check(HeldNameGivenNow(kSword, kApple, true) == 0, "the fingerprint is another thing's: nothing");
	Check(HeldNameGivenNow(kSword, 0, true) == 0, "no fingerprint taken: nothing");
	Check(HeldNameGivenNow(0, kSword, true) == 0, "nothing given: nothing");
	// Frame by frame: held, held, taken (gone from here on) - never the old
	// reference once it is gone.
	const bool there[] = {true, true, false, false, false};
	bool never = true;
	for (bool still : there) {
		const UInt32 read = HeldNameGivenNow(kSword, kSword, still);
		never = never && (still ? read == kSword : read == 0);
	}
	Check(never, "frame by frame through the take: read while there, never after");
}

int main() {
	TestGivenGone();
	TestVerdict();
	TestInfoCall();
	TestRowModes();
	TestFrames();
	TestOtherThingTaken();
	std::printf(g_failures == 0 ? "all ok\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
