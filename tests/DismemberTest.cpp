#include <cstdio>
#include <cmath>
#include <cstring>
#include <limits>

#include "game/CutLimbsLogic.h"
#include "game/CutSideLogic.h"
#include "game/DismemberLogic.h"
#include "game/SkinCopyLogic.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

using namespace obvr;
using namespace obvr::game;

void TestEdge() {
	std::printf("an edge: a blade, or an axe by its model\n");
	Check(WeaponHasEdge(kCutWeaponBladeOneHand, "Weapons\\Iron\\LongSword.NIF"), "a one-handed blade");
	Check(WeaponHasEdge(kCutWeaponBladeTwoHand, "Weapons\\Steel\\Claymore.NIF"), "a two-handed blade");
	Check(WeaponHasEdge(kCutWeaponBluntOneHand, "Weapons\\Iron\\WarAxe.NIF"), "a war axe, typed blunt");
	Check(WeaponHasEdge(kCutWeaponBluntTwoHand, "weapons\\daedric\\battleaxe.nif"), "a battle axe, any case");
	Check(!WeaponHasEdge(kCutWeaponBluntOneHand, "Weapons\\Iron\\Mace.NIF"), "a mace: none");
	Check(!WeaponHasEdge(kCutWeaponBluntTwoHand, "Weapons\\Steel\\WarHammer.NIF"), "a warhammer: none");
	Check(!WeaponHasEdge(kCutWeaponBluntOneHand, nullptr), "blunt without a model path: none");
	Check(!WeaponHasEdge(kCutWeaponStaff, "Weapons\\Staff\\Axe.NIF"), "a staff never, whatever its model");
	Check(!WeaponHasEdge(kCutWeaponBow, "Weapons\\Bow\\Axe.NIF"), "a bow never");
	Check(!WeaponHasEdge(-1, "Weapons\\Axe.NIF"), "no weapon (fists): none");
}

void TestNeckTouched() {
	std::printf("the blade's sweep through the neck\n");
	const NiPoint3 spine{0.0f, 0.0f, 100.0f};
	const NiPoint3 head{0.0f, 0.0f, 115.0f};
	const float radius = 5.0f;
	// A blade across the neck from left to right, 60 units long.
	const NiPoint3 gripBefore{-30.0f, -40.0f, 108.0f};
	const NiPoint3 tipBefore{-30.0f, 20.0f, 108.0f};
	const NiPoint3 gripNow{30.0f, -40.0f, 108.0f};
	const NiPoint3 tipNow{30.0f, 20.0f, 108.0f};
	Check(NeckTouched(spine, head, radius, gripBefore, tipBefore, gripNow, tipNow),
	      "swept from one side of the neck to the other: through it");
	const NiPoint3 high{0.0f, 0.0f, 160.0f};
	Check(!NeckTouched(spine, head, radius, gripBefore + high - NiPoint3{0.0f, 0.0f, 108.0f},
	                   tipBefore + high - NiPoint3{0.0f, 0.0f, 108.0f}, gripNow + high - NiPoint3{0.0f, 0.0f, 108.0f},
	                   tipNow + high - NiPoint3{0.0f, 0.0f, 108.0f}),
	      "the same sweep over the head: not");
	Check(NeckTouched(spine, head, radius, gripNow, tipNow, gripNow, tipNow) == false,
	      "standing still beside the neck: not");
	const NiPoint3 inGrip{-30.0f, 0.0f, 108.0f};
	const NiPoint3 inTip{30.0f, 0.0f, 108.0f};
	Check(NeckTouched(spine, head, radius, inGrip, inTip, inGrip, inTip), "lying in the neck now: touched");
}

CutInput Lethal() {
	CutInput in;
	in.enabled = true;
	in.dead = true;
	in.onNeck = true;
	in.edge = true;
	in.speedMetres = 8.0f;
	return in;
}

void TestDecide() {
	std::printf("the rule: the killing blow or a corpse, on the neck, with an edge, fast enough\n");
	const CutSettings s;
	Check(DecideCut(s, Lethal()) == CutVerdict::Cut, "dead, the neck, an edge, fast: the head comes off");
	CutInput in = Lethal();
	in.enabled = false;
	Check(DecideCut(s, in) == CutVerdict::Off, "Dismemberment=0: never");
	in = Lethal();
	in.alreadyCut = true;
	Check(DecideCut(s, in) == CutVerdict::AlreadyCut, "a head already off: nothing more");
	in = Lethal();
	in.dead = false;
	Check(DecideCut(s, in) == CutVerdict::Living, "alive: the living keep their parts");
	in = Lethal();
	in.edge = false;
	Check(DecideCut(s, in) == CutVerdict::NoEdge, "a mace or the fists: nothing cut");
	in = Lethal();
	in.onNeck = false;
	Check(DecideCut(s, in) == CutVerdict::NotOnNeck, "the torso: nothing cut");
	in = Lethal();
	in.speedMetres = s.minSpeedMetres * 0.9f;
	Check(DecideCut(s, in) == CutVerdict::TooSlow, "slower than DismemberMinSpeed: nothing cut");
	in.speedMetres = s.minSpeedMetres;
	Check(DecideCut(s, in) == CutVerdict::Cut, "at the threshold: cut");
	// Nadi, 2026-11-05: cuts came too easily - the neck wants a real blow, a
	// limb more, a two-handed blade a little less.
	Check(s.minSpeedMetres >= 4.9f && s.limbMinSpeedMetres > s.minSpeedMetres, "a limb wants a harder blow than the neck");
	Check(CutSpeedNeeded(s, false, false) == s.minSpeedMetres, "the neck with one hand: DismemberMinSpeed");
	Check(CutSpeedNeeded(s, true, false) == s.limbMinSpeedMetres, "a limb with one hand: DismemberLimbMinSpeed");
	Check(CutSpeedNeeded(s, false, true) == s.minSpeedMetres * s.twoHandedShare &&
	          CutSpeedNeeded(s, true, true) == s.limbMinSpeedMetres * s.twoHandedShare && s.twoHandedShare < 1.0f,
	      "a two-handed blade: that share of either");
	in = Lethal();
	in.limb = true;
	in.speedMetres = s.limbMinSpeedMetres * 0.95f;
	Check(DecideCut(s, in) == CutVerdict::TooSlow, "a limb at a speed the neck would take: too slow");
	in.twoHanded = true;
	Check(DecideCut(s, in) == CutVerdict::Cut, "the same with a two-handed blade: cut");
	in = Lethal();
	in.speedMetres = s.minSpeedMetres * 0.9f;
	in.twoHanded = true;
	Check(DecideCut(s, in) == CutVerdict::Cut, "the neck just under the threshold with a two-hander: cut");
	CutSettings bad = s;
	bad.twoHandedShare = -1.0f;
	Check(CutSpeedNeeded(bad, false, true) == s.minSpeedMetres, "a share out of 0..1: the one-hand speed");
	CutSettings kills = s;
	kills.cutKills = true;
	in = Lethal();
	in.dead = false;
	Check(DecideCut(kills, in) == CutVerdict::Cut, "CutKills=1: the living too");
	in.essential = true;
	Check(DecideCut(kills, in) == CutVerdict::Essential, "but never an essential one");
	// Nadi, 2026-11-02: essential NPCs lost parts - one at no health lies
	// unconscious and reads dead, so the essential refuses before the death.
	in = Lethal();
	in.essential = true;
	Check(DecideCut(CutSettings{}, in) == CutVerdict::Essential, "an essential one reading dead keeps their parts");
	in.alreadyCut = true;
	Check(DecideCut(CutSettings{}, in) == CutVerdict::AlreadyCut, "a part already off stays the verdict");
	Check(ActorBaseFlagsEssential(0x02) && ActorBaseFlagsEssential(0x83), "the essential flag 0x02, among others");
	Check(!ActorBaseFlagsEssential(0x81), "female and PC level offset: not essential");
	Check(CutVerdictName(CutVerdict::TooSlow)[0] != '\0', "every verdict has a name for the log");
}

void TestCutSound() {
	std::printf("the cut's sound: the blade in flesh and the bone (Nadi, 2026-11-05)\n");
	UInt32 sounds[kCutSoundsMost] = {};
	Check(CutSoundsFor(true, false, sounds) == 2 && sounds[0] == kSoundCutFlesh && sounds[1] == kSoundCutBone,
	      "a cut: WPNHitBladeFlesh and PHYDamageBone");
	Check(kSoundCutFlesh == 0x0018B9F1u && kSoundCutBone == 0x00025417u, "the forms as Oblivion.esm has them");
	Check(CutSoundsFor(false, false, sounds) == 0, "DismemberSound=0: silent");
	Check(CutSoundsFor(true, true, sounds) == 0, "a cut done again after a load: silent, as its blood");
}

void TestKillingBlow() {
	std::printf("the killing blow: the neck touched alive, dead within the window\n");
	const CutSettings s;
	CutInput in = Lethal();
	in.dead = false;
	Check(ArmsKillingBlow(s, in), "alive, the neck, an edge, fast: the cut waits for the death");
	in.edge = false;
	Check(!ArmsKillingBlow(s, in), "no edge: nothing waits");
	in = Lethal();
	in.dead = false;
	in.speedMetres = s.minSpeedMetres * 0.5f;
	Check(!ArmsKillingBlow(s, in), "too slow: nothing waits");
	in = Lethal();
	in.dead = false;
	in.essential = true;
	Check(!ArmsKillingBlow(s, in), "essential: nothing waits (they never die)");
	in = Lethal();
	in.dead = false;
	in.alreadyCut = true;
	Check(!ArmsKillingBlow(s, in), "the head already off: nothing waits");
	in = Lethal();
	Check(!ArmsKillingBlow(s, in), "dead already: cut at once, not waited for");
	in.dead = false;
	in.enabled = false;
	Check(!ArmsKillingBlow(s, in), "Dismemberment=0: nothing waits");
	CutSettings kills = s;
	kills.cutKills = true;
	in = Lethal();
	in.dead = false;
	Check(!ArmsKillingBlow(kills, in), "CutKills=1 cuts at once: nothing waits");

	PendingCut p;
	Check(StepPendingCut(p, 0.016f, true) == PendingStep::None, "nothing armed: nothing happens");
	ArmPendingCut(p, 0x1234u, NiPoint3{1.0f, 2.0f, 3.0f});
	Check(p.armed && p.actor == 0x1234u, "armed for that actor");
	Check(StepPendingCut(p, 0.1f, false) == PendingStep::Wait, "still alive: wait");
	Check(StepPendingCut(p, 0.1f, true) == PendingStep::Cut && !p.armed, "dead inside the window: the head comes off");
	// A blunt blow - a kick, a shield bash, a pommel or a hilt - takes the
	// death from the blade (Nadi, 2026-11-01: "kicks sollten niemanden
	// enthaupten können").
	ArmPendingCut(p, 0x1234u, NiPoint3{});
	ForgetPendingCutFor(p, 0x5678u);
	Check(p.armed, "a blunt blow on someone else: the waiting cut stays");
	ForgetPendingCutFor(p, 0x1234u);
	Check(!p.armed && StepPendingCut(p, 0.1f, true) == PendingStep::None,
	      "a blunt blow on the one waiting: forgotten, their death cuts nothing");
	ForgetPendingCutFor(p, 0x1234u);
	Check(!p.armed, "nothing waiting: nothing to forget");
	Check(BluntGuardHolds(0x1234u, 0.1f, 0x1234u), "just after a blunt blow on them: their neck is not cut");
	Check(!BluntGuardHolds(0x1234u, kBluntGuardSeconds + 0.01f, 0x1234u), "half a second later: cut as any dead neck");
	Check(!BluntGuardHolds(0x1234u, 0.1f, 0x5678u), "someone else: cut as before");
	Check(!BluntGuardHolds(0u, 0.1f, 0u), "no blunt blow: nothing held");
	ArmPendingCut(p, 0x1234u, NiPoint3{});
	Check(StepPendingCut(p, kKillingBlowSeconds + 0.01f, false) == PendingStep::Expired && !p.armed,
	      "alive past the window: the blow did not kill, forgotten");
	ArmPendingCut(p, 0x1234u, NiPoint3{});
	Check(StepPendingCut(p, kKillingBlowSeconds + 0.01f, true) == PendingStep::Expired,
	      "dead only after the window: someone else's blow, no cut");
	ArmPendingCut(p, 0x1234u, NiPoint3{});
	ArmPendingCut(p, 0x5678u, NiPoint3{});
	Check(p.actor == 0x5678u && p.age == 0.0f, "a new neck re-arms for the new one");
}

void TestKillingStrike() {
	std::printf("the killing strike: the part the blade touched decides, at the touch\n");
	BladeBodies bodies;
	bodies.Add(NiPoint3{0.0f, 0.0f, 100.0f}, NiPoint3{0.0f, 0.0f, 140.0f}, 10.0f, 7u, BodyPart::Torso);
	bodies.Add(NiPoint3{0.0f, 0.0f, 143.0f}, NiPoint3{0.0f, 0.0f, 150.0f}, 4.0f, 7u, BodyPart::Neck);
	bodies.Add(NiPoint3{0.0f, 0.0f, 156.0f}, NiPoint3{0.0f, 0.0f, 164.0f}, 7.0f, 7u, BodyPart::Head);
	bodies.Add(NiPoint3{0.0f, 0.0f, 143.0f}, NiPoint3{0.0f, 0.0f, 150.0f}, 4.0f, 9u, BodyPart::Neck);
	BodyPart part = BodyPart::Column;
	Check(NearestTouchedPart(bodies, 7u, NiPoint3{-30.0f, 2.0f, 146.0f}, NiPoint3{30.0f, 2.0f, 146.0f}, 1.0f, part) &&
	          part == BodyPart::Neck,
	      "across the neck: the neck, though the torso's top and the head are near");
	Check(NearestTouchedPart(bodies, 7u, NiPoint3{-30.0f, 2.0f, 120.0f}, NiPoint3{30.0f, 2.0f, 120.0f}, 1.0f, part) &&
	          part == BodyPart::Torso,
	      "across the chest: the torso");
	Check(!NearestTouchedPart(bodies, 7u, NiPoint3{-30.0f, 40.0f, 146.0f}, NiPoint3{30.0f, 40.0f, 146.0f}, 1.0f, part),
	      "past them all: nothing");
	Check(!NearestTouchedPart(bodies, 8u, NiPoint3{-30.0f, 2.0f, 146.0f}, NiPoint3{30.0f, 2.0f, 146.0f}, 1.0f, part),
	      "another actor's capsules never count");
	Check(StrikeKilled(74.0f, -401.0f), "health from above zero to below: this blow killed");
	Check(StrikeKilled(5.0f, 0.0f), "to exactly zero: killed");
	Check(!StrikeKilled(74.0f, 60.0f), "still above zero: alive");
	Check(!StrikeKilled(-3.0f, -20.0f), "dead before the blow: not this blow's kill");
	const float nan = std::numeric_limits<float>::quiet_NaN();
	Check(!StrikeKilled(nan, -1.0f) && !StrikeKilled(10.0f, nan), "an unreadable health: no kill");
	Check(PartTakesHead(BodyPart::Neck), "the neck takes the head");
	Check(!PartTakesHead(BodyPart::Head) && !PartTakesHead(BodyPart::Torso) && !PartTakesHead(BodyPart::Column),
	      "the skull, the chest, a column body: not");
}

void TestKillingSweep() {
	std::printf("the killing strike's sweep: the way the blade was going, the body flung off\n");
	const NiPoint3 spine{0.0f, 0.0f, 100.0f};
	const NiPoint3 head{0.0f, 0.0f, 115.0f};
	// The blade points at the neck (along y) and moves along x: one frame from
	// x 30 to x 20, the shoulder 15 off the neck where the strike killed.
	const NiPoint3 gripBefore{30.0f, -50.0f, 108.0f};
	const NiPoint3 tipBefore{30.0f, 10.0f, 108.0f};
	const NiPoint3 gripNow{20.0f, -50.0f, 108.0f};
	const NiPoint3 tipNow{20.0f, 10.0f, 108.0f};
	const float frame = 1.0f / 75.0f;
	Check(!NeckTouched(spine, head, 6.0f, gripBefore, tipBefore, gripNow, tipNow),
	      "the frame's own sweep stops short of the neck (the shoulder met first)");
	Check(KillingSweepMeetsNeck(spine, head, 6.0f, gripBefore, tipBefore, gripNow, tipNow, frame, kKillingSweepSeconds),
	      "its way on for kKillingSweepSeconds goes through the neck: cut");
	Check(!KillingSweepMeetsNeck(spine, head, 6.0f, gripBefore, tipBefore, gripNow, tipNow, frame, 0.0f),
	      "without the look ahead: not");
	const NiPoint3 away{0.0f, 0.0f, -60.0f};
	Check(!KillingSweepMeetsNeck(spine, head, 6.0f, gripBefore + away, tipBefore + away, gripNow + away, tipNow + away,
	                             frame, kKillingSweepSeconds),
	      "the same sweep at the hips: not");
	Check(!KillingSweepMeetsNeck(spine, head, 6.0f, gripNow, tipNow, gripBefore, tipBefore, frame, kKillingSweepSeconds),
	      "going away from the neck: not");
	Check(!KillingSweepMeetsNeck(spine, head, 6.0f, gripBefore, tipBefore, gripNow, tipNow, 0.0f, kKillingSweepSeconds),
	      "no frame time: not");
}

void TestWalkersMessages() {
	std::printf("telling Oblivion Walkers (its spec 4.17, agreed 2026-10-30)\n");
	Check(std::memcmp(&kWalkersDismemberMessage, "WGDM", 4) == 0, "'WGDM' in its bytes");
	Check(std::memcmp(&kWalkersHeadMessage, "WGHD", 4) == 0, "'WGHD' in its bytes");
	const WalkersHeadWords head = HeadMessageFor(0x0001C45Bu, kHeadCut);
	Check(sizeof(head) == 8 && head.refId == 0x0001C45Bu && head.kind == 1u, "'WGHD': the reference, then 1 for cut");
	Check(kHeadCrushed == 2u, "2 is a crushed head");
	Check(std::memcmp(&kWalkersPowerStrikeMessage, "WGPS", 4) == 0, "'WGPS' in its bytes");
	Check(TellsPowerStrike(true, 0x20A319D8u), "a power strike on an actor: told before the engine's hit");
	Check(!TellsPowerStrike(false, 0x20A319D8u), "a light strike: not");
	Check(!TellsPowerStrike(true, 0u), "no actor: not");
	Check(TellsHeadCrushed(false, BodyPart::Head, false), "a mace's killing blow to the head: crushed, told");
	Check(!TellsHeadCrushed(true, BodyPart::Head, false), "a blade's: no (a blade cuts instead)");
	Check(!TellsHeadCrushed(false, BodyPart::Torso, false), "a mace's to the torso: no");
	Check(!TellsHeadCrushed(false, BodyPart::Neck, false), "a mace's to the neck: no, only the head's capsule");
	Check(!TellsHeadCrushed(false, BodyPart::Head, true), "the head already off: no");
	WalkersDismemberSay say;
	Check(WalkersDismemberDue(say, true), "nothing taken yet: say it");
	NoteWalkersDismemberSaid(say, true, false);
	Check(WalkersDismemberDue(say, true), "not taken (Walkers not listening yet): say it again");
	NoteWalkersDismemberSaid(say, true, true);
	Check(!WalkersDismemberDue(say, true), "taken, the same: nothing");
	Check(WalkersDismemberDue(say, false), "switched off since: say it");
	NoteWalkersDismemberSaid(say, false, true);
	Check(!WalkersDismemberDue(say, false), "taken off: nothing");
}

void TestBlood() {
	std::printf("The blood at the cut\n");
	CutSettings s;
	Check(s.blood && s.bloodPulses == 3 && s.bloodPulseSeconds == 0.35f, "on by default: three spurts 0.35 s apart");
	Check(s.caps, "the wound caps on by default");
	Check(BloodPulseDue(s, 0.0f, 0), "the first spurt at once");
	Check(!BloodPulseDue(s, 0.2f, 1), "the second not before 0.35 s");
	Check(BloodPulseDue(s, 0.36f, 1), "the second at 0.35 s");
	Check(BloodPulseDue(s, 0.75f, 2), "the third at 0.7 s");
	Check(!BloodPulseDue(s, 5.0f, 3), "and no more after three");
	CutSettings off = s;
	off.blood = false;
	Check(!BloodPulseDue(off, 0.0f, 0), "DismemberBlood=0: none");
	CutSettings none = s;
	none.bloodPulses = 0;
	Check(!BloodPulseDue(none, 0.0f, 0), "no spurts asked: none");
	const NiPoint3 up = SprayDirection(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, 5.0f});
	Check(up.z > 0.99f, "the spray goes from the body out of the neck, toward where the head was");
	const NiPoint3 still = SprayDirection(NiPoint3{1.0f, 1.0f, 1.0f}, NiPoint3{1.0f, 1.0f, 1.0f});
	Check(still.z > 0.99f, "no direction to tell: straight up");
	const float nan = std::numeric_limits<float>::quiet_NaN();
	const NiPoint3 bad = SprayDirection(NiPoint3{nan, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, 1.0f});
	Check(bad.z > 0.99f, "not a number: straight up");
}

// DIS-1 (docs/flicker-inventory.md), frame by frame: a cut corpse's 3D built
// during play (a cell coming in, the corpse disabled and enabled) stands from
// frame 0; its ragdoll holds the part's joint from frame `ready` on (or never).
// Counted: the frames the corpse shows the part after the cut could have been
// made again (from `ready` to the redo), and whether it is made at all. The old
// rule (before 2026-11-30) is RedoDue with the joint ignored: the whole second.
// Frame times: 72 Hz, a halting 15 fps, and an uneven one (alternating 5 and
// 40 ms, one of them over the clock's 1 s cap).
int RedoFrames(bool oldRule, int ready, const float* dt, int frames, int& redoneAt) {
	float seconds = 0.0f;
	redoneAt = -1;
	for (int f = 0; f < frames; ++f) {
		if (dt[f] > 0.0f && dt[f] < 1.0f) {
			seconds += dt[f];
		}
		const bool partReady = ready >= 0 && f >= ready;
		if (RedoFor(true, true, seconds, oldRule ? false : partReady) == RedoStep::Redo) {
			redoneAt = f;
			break;
		}
	}
	if (redoneAt < 0) {
		return -1;
	}
	return ready >= 0 && redoneAt >= ready ? redoneAt - ready : 0;
}

void TestRedoFrameByFrame() {
	std::printf("DIS-1 frame by frame: a remembered cut made again as soon as the part's joint is there\n");
	float at72[200];
	float at15[40];
	float uneven[120];
	for (float& t : at72) t = 1.0f / 72.0f;
	for (float& t : at15) t = 1.0f / 15.0f;
	for (int i = 0; i < 120; ++i) uneven[i] = i == 7 ? 1.5f : (i % 2 == 0 ? 0.005f : 0.040f);
	struct Case {
		const char* what;
		const float* dt;
		int frames;
		int ready;
	};
	const Case cases[] = {
		{"72 Hz, the joint there from the 3D's first frame", at72, 200, 0},
		{"72 Hz, the joint there from frame 3", at72, 200, 3},
		{"15 fps, the joint there from frame 1", at15, 40, 1},
		{"uneven frames (a 1.5 s hitch not counted), the joint from frame 2", uneven, 120, 2},
	};
	for (int pass = 0; pass < 2; ++pass) {
		const bool old = pass == 0;
		int late = 0;
		int shown = 0;
		for (const Case& c : cases) {
			int redoneAt = -1;
			const int frames = RedoFrames(old, c.ready, c.dt, c.frames, redoneAt);
			late += frames > 0 ? 1 : 0;
			shown += frames > 0 ? frames : 0;
			std::printf("    %s rule, %s: made again at frame %d, %d frame(s) with the part on after the joint\n",
			            old ? "old" : "new", c.what, redoneAt, frames);
		}
		if (old) {
			Check(late == 4, "the old rule: the part on the body for frames after it could be cut, in every case");
		} else {
			Check(late == 0 && shown == 0, "the new rule: made again the frame the joint is there, at any frame rate");
		}
	}
	int never = -1;
	RedoFrames(false, -1, at72, 200, never);
	Check(never >= 71 && never <= 72, "no joint ever (a part without one): the second's wait, 72 frames at 72 Hz");
}

void TestCutMemory() {
	std::printf("The heads cut, kept over a save and a reload\n");
	CutMemory m;
	Check(!RememberCut(m, 0), "no form id: nothing kept");
	Check(RememberCut(m, 0x0001C45Bu) && m.count == 1 && CutRemembered(m, 0x0001C45Bu), "a cut kept");
	Check(!RememberCut(m, 0x0001C45Bu) && m.count == 1, "the same again: kept once");
	CutMemory full;
	for (UInt32 i = 1; i <= kCutMemoryMost; ++i) {
		RememberCut(full, i);
	}
	Check(full.count == kCutMemoryMost && CutRemembered(full, 1), "full to the last");
	RememberCut(full, 0xFF000001u);
	Check(full.count == kCutMemoryMost && !CutRemembered(full, 1) && CutRemembered(full, 0xFF000001u) &&
	          CutRemembered(full, 2),
	      "one more: the oldest let go, the newest kept");

	const CutHeadsRecord r = RecordOfCuts(m);
	Check(r.count == 1 && r.ids[0] == 0x0001C45Bu, "the record holds the ids");
	auto same = [](UInt32 id, UInt32& out) {
		out = id;
		return true;
	};
	CutMemory back;
	Check(CutsOfRecord(&r, sizeof(r), kCutHeadsVersion, same, back) && back.count == 1 &&
	          CutRemembered(back, 0x0001C45Bu),
	      "read back: the same heads");
	CutHeadsRecord two = RecordOfCuts(m);
	two.count = 2;
	two.ids[1] = 0xFF000ABCu;
	auto movedOrGone = [](UInt32 id, UInt32& out) {
		if (id == 0xFF000ABCu) {
			return false;  // a created reference that is gone
		}
		out = id + 1;  // the load order moved
		return true;
	};
	CutMemory moved;
	Check(CutsOfRecord(&two, sizeof(two), kCutHeadsVersion, movedOrGone, moved) && moved.count == 1 &&
	          CutRemembered(moved, 0x0001C45Cu),
	      "an id the load moved is followed, one that is gone dropped");
	CutMemory refused;
	Check(!CutsOfRecord(&r, sizeof(r) - 4, kCutHeadsVersion, same, refused) && refused.count == 0,
	      "a record of another length: none read");
	Check(!CutsOfRecord(&r, sizeof(r), kCutHeadsVersion + 1, same, refused), "another version: none read");
	Check(!CutsOfRecord(nullptr, sizeof(r), kCutHeadsVersion, same, refused), "no record: none read");
	CutHeadsRecord wild = r;
	wild.count = kCutMemoryMost + 5;
	Check(!CutsOfRecord(&wild, sizeof(wild), kCutHeadsVersion, same, refused), "a count past the most: none read");

	CutMemory hands;
	Check(RememberCut(hands, 0x0001C45Bu, CutPart::LeftHand) && RememberCut(hands, 0x0001C45Bu, CutPart::Head) &&
	          hands.count == 2,
	      "a hand and the head of one body: both kept");
	Check(CutRemembered(hands, 0x0001C45Bu, CutPart::LeftHand) && !CutRemembered(hands, 0x0001C45Bu, CutPart::RightHand),
	      "the left hand kept, the right not");
	const CutHeadsRecord hr = RecordOfCuts(hands);
	CutMemory handsBack;
	Check(CutsOfRecord(&hr, sizeof(hr), kCutHeadsVersion, same, handsBack) && handsBack.count == 2 &&
	          CutRemembered(handsBack, 0x0001C45Bu, CutPart::LeftHand),
	      "read back with their parts");
	CutMemory v1;
	CutHeadsRecord old = RecordOfCuts(m);
	Check(CutsOfRecord(&old, kCutHeadsRecordV1Bytes, kCutHeadsVersionHeadsOnly, same, v1) &&
	          CutRemembered(v1, 0x0001C45Bu, CutPart::Head),
	      "a version 1 record (heads only) read as heads");
	Check(std::strcmp(CutPartName(CutPart::RightHand), "right hand") == 0, "the parts have names");
	Check(CapScaleFor(CutPart::Head) == 1.0f && CapScaleFor(CutPart::LeftHand) == kWristCapScale &&
	          CapScaleFor(CutPart::RightHand) == kWristCapScale && kWristCapScale > 0.3f && kWristCapScale < 0.6f,
	      "the neck plug at its size on a neck, made a wrist's on a hand");
	Check(SwapBoneOnPartSide(true, false, false, false, false, false), "a head cut's part side: every bone not the head's goes to the part");
	Check(SwapBoneOnPartSide(false, false, false, true, false, true), "a hand cut: the cut arm's forearm goes to the part");
	Check(!SwapBoneOnPartSide(false, false, false, true, true, false), "a hand cut: the spine both hands hang from stays");
	Check(!SwapBoneOnPartSide(false, false, false, false, false, false), "a hand cut: the other hand's bones stay");
	Check(!SwapBoneOnPartSide(false, true, false, false, false, true) && !SwapBoneOnPartSide(false, false, true, true, false, true),
	      "a hand cut: the hand and its fingers stay its own");
	// Nadi, 2026-11-05: a hand off stretched to the horizon - the hand's mesh
	// weighs the wrist on Bip01 L ForearmTwist too, a child of the forearm
	// beside the hand: it neither is the hand nor holds it, so it stayed on
	// the body while the hand flew.
	Check(SwapBoneOnPartSide(false, false, false, false, false, true),
	      "a hand cut: the forearm's twist bone beside the hand goes to the part");
	Check(!SwapBoneOnPartSide(true, true, false, false, false, true) && !SwapBoneOnPartSide(false, false, true, false, false, true),
	      "the stump's chain never takes the part itself or what hangs under it");
	// The middle both limbs hang from (Nadi, 2026-11-10: arms cut at the
	// shoulder stretched): kept in a shape the other limb shares, sent with
	// the part in a shape of the cut limb alone.
	Check(!SwapBoneOnPartSide(false, false, false, true, true, false, false, true),
	      "a shared shape (handRM, boots): the spine both hang from stays");
	Check(SwapBoneOnPartSide(false, false, false, true, true, false, false, false),
	      "an arm's own shape: the spine its seam hangs from goes with the arm");
	Check(!SwapBoneOnPartSide(false, false, false, false, true, false, true, true) &&
	          !SwapBoneOnPartSide(false, false, false, false, false, false, true, false),
	      "the other limb's bones (its match, under it, holding it alone) always stay");
	Check(!SwapBoneOnPartSide(false, false, false, false, false, false, false, false),
	      "a bone of neither limb's chain (a thigh in a sleeve): stays");
	Check(SwapBoneOnPartSide(true, false, false, true, true, false, true, true),
	      "a head cut: everything not the head's goes, the limbs' inputs aside");
	std::printf("the bones a part's shape leaves on the body\n");
	Check(!PartSideBoneLeftBehind(false, false, false, true, false, false, false, false),
	      "the chain up to the cut limb's root: sent, not left");
	Check(!PartSideBoneLeftBehind(false, false, false, false, false, true, false, false), "the twist beside: sent");
	Check(!PartSideBoneLeftBehind(false, false, false, true, true, false, false, true),
	      "the shared middle of a shared shape: kept on purpose, not counted");
	Check(!PartSideBoneLeftBehind(false, false, false, true, true, false, false, false),
	      "the middle of an unshared shape: sent now, not left");
	Check(PartSideBoneLeftBehind(false, false, false, false, false, false, false, false),
	      "a bone of neither chain: left behind, counted");
	Check(!PartSideBoneLeftBehind(false, false, false, false, false, false, true, true) &&
	          !PartSideBoneLeftBehind(false, true, false, false, false, false, false, false) &&
	          !PartSideBoneLeftBehind(false, false, true, false, false, false, false, false) &&
	          !PartSideBoneLeftBehind(true, false, false, false, false, false, false, false),
	      "the other limb's, the part's own and a head cut's: never counted");
	NiPoint3 wlow{};
	NiPoint3 whigh{};
	WristSegment(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{20.0f, 0.0f, 0.0f}, wlow, whigh);
	Check(wlow.x > 13.9f && wlow.x < 14.1f && whigh.x > 21.9f && whigh.x < 22.1f,
	      "the wrist: the forearm's last 30 % to a tenth past the hand, not the whole forearm");

	Check(!RedoDue(0.5f, false) && RedoDue(1.0f, false) && RedoDue(3.0f, false),
	      "no joint of the part's shown: the cut redone once its 3D has stood a second");
	Check(RedoDue(0.0f, true) && RedoDue(0.5f, true), "the part's ragdoll holding its joint: at once (DIS-1)");

	// Raised again (Walkers' pool walkers, a Resurrect): the cut belongs to
	// the death and goes with it (harness dismember-resurrect, 2026-11-05: the
	// raised bandit's head cut again on its feet).
	Check(RedoFor(true, true, 1.0f, false) == RedoStep::Redo, "loaded, dead, its 3D stood a second: cut again");
	Check(RedoFor(true, true, 0.5f, false) == RedoStep::Wait, "loaded, dead, its 3D new, no joint yet: wait");
	Check(RedoFor(true, true, 0.0f, true) == RedoStep::Redo, "loaded, dead, the part's joint there: cut again at once");
	Check(RedoFor(true, false, 0.0f, true) == RedoStep::Forget, "loaded and alive: raised again - forgotten, at once");
	Check(RedoFor(false, false, 3.0f, true) == RedoStep::Wait, "not among the loaded ones: wait, nothing forgotten");
	TestRedoFrameByFrame();
	CutMemory raised;
	RememberCut(raised, 0x11u, CutPart::Head);
	RememberCut(raised, 0x11u, CutPart::LeftHand);
	RememberCut(raised, 0x22u, CutPart::Head);
	Check(ForgetCuts(raised, 0x11u) == 2 && raised.count == 1 && CutRemembered(raised, 0x22u, CutPart::Head) &&
	          !CutRemembered(raised, 0x11u, CutPart::Head),
	      "forgetting one: all its parts go, the others stay");
	Check(ForgetCuts(raised, 0x33u) == 0 && raised.count == 1, "forgetting one never cut: nothing");
}

// The limbs at their joints (Nadi, 2026-11-05: "go 4"): the forearm at the
// elbow, the whole arm at the shoulder, the lower leg at the knee.
void TestLimbs() {
	std::printf("the limbs at their joints\n");
	Check(kCutPartCount == 11, "eleven parts: the head, two hands, two forearms, two arms, two lower legs, two feet");
	const CutPartBones fore = BonesOfCut(CutPart::LeftForearm);
	Check(std::strcmp(fore.part, "Bip01 L Forearm") == 0 && std::strcmp(fore.joint, "Bip01 L UpperArm") == 0 &&
	          std::strcmp(fore.stump, "Bip01 L UpperArm") == 0 && std::strcmp(fore.other, "Bip01 R Forearm") == 0 &&
	          std::strcmp(fore.next, "Bip01 L Hand") == 0,
	      "the left forearm: off the upper arm's joint, the stump on the upper arm, the right forearm the other");
	const CutPartBones arm = BonesOfCut(CutPart::RightArm);
	Check(std::strcmp(arm.part, "Bip01 R UpperArm") == 0 && std::strcmp(arm.joint, "Bip01 Spine2") == 0 &&
	          std::strcmp(arm.stump, "Bip01 R Clavicle") == 0 && std::strcmp(arm.other, "Bip01 L UpperArm") == 0 &&
	          std::strcmp(arm.next, "Bip01 R Forearm") == 0,
	      "the right arm: its joint is to Spine2 (the skeleton's ragdoll), the stump on the collarbone");
	const CutPartBones leg = BonesOfCut(CutPart::LeftLowerLeg);
	Check(std::strcmp(leg.part, "Bip01 L Calf") == 0 && std::strcmp(leg.joint, "Bip01 L Thigh") == 0 &&
	          std::strcmp(leg.stump, "Bip01 L Thigh") == 0 && std::strcmp(leg.other, "Bip01 R Calf") == 0 &&
	          std::strcmp(leg.next, "Bip01 L Foot") == 0,
	      "the left lower leg: off the thigh");
	const CutPartBones head = BonesOfCut(CutPart::Head);
	Check(std::strcmp(head.part, "Bip01 Head") == 0 && std::strcmp(head.joint, "Bip01 Spine2") == 0 &&
	          std::strcmp(head.stump, "Bip01 Neck1") == 0 && head.other == nullptr && head.next == nullptr,
	      "the head as before: off Spine2, the stump on Neck1");
	const CutPartBones hand = BonesOfCut(CutPart::RightHand);
	Check(std::strcmp(hand.part, "Bip01 R Hand") == 0 && std::strcmp(hand.joint, "Bip01 R Forearm") == 0 &&
	          std::strcmp(hand.stump, "Bip01 R Forearm") == 0 && std::strcmp(hand.other, "Bip01 L Hand") == 0 &&
	          hand.next == nullptr,
	      "a hand as before: off the forearm");
	Check(std::strcmp(BonesOfCut(static_cast<CutPart>(200)).part, "Bip01 Head") == 0, "a part past the list: the head's bones");
	Check(std::strcmp(CutPartName(CutPart::LeftForearm), "left forearm") == 0 &&
	          std::strcmp(CutPartName(CutPart::RightArm), "right arm") == 0 &&
	          std::strcmp(CutPartName(CutPart::LeftLowerLeg), "left lower leg") == 0,
	      "the limbs have names");
	Check(std::strcmp(CutJointName(CutPart::Head), "neck") == 0 && std::strcmp(CutJointName(CutPart::LeftHand), "wrist") == 0 &&
	          std::strcmp(CutJointName(CutPart::RightForearm), "elbow") == 0 &&
	          std::strcmp(CutJointName(CutPart::LeftArm), "shoulder") == 0 &&
	          std::strcmp(CutJointName(CutPart::RightLowerLeg), "knee") == 0,
	      "and their joints");
	Check(IsLimbCut(CutPart::LeftForearm) && IsLimbCut(CutPart::RightLowerLeg) && !IsLimbCut(CutPart::Head) &&
	          !IsLimbCut(CutPart::LeftHand),
	      "the limbs are the parts past the hands");
	Check(CapScaleFor(CutPart::LeftForearm) > kWristCapScale && CapScaleFor(CutPart::LeftArm) > CapScaleFor(CutPart::LeftForearm) &&
	          CapScaleFor(CutPart::LeftArm) < 1.0f && CapScaleFor(CutPart::RightLowerLeg) > CapScaleFor(CutPart::RightForearm),
	      "the caps: an elbow wider than a wrist, a shoulder wider still, a knee wider than an elbow");
	Check(LimbRadiusUnits(CutPart::LeftForearm) > kWristRadiusUnits && LimbRadiusUnits(CutPart::LeftArm) > LimbRadiusUnits(CutPart::LeftForearm) &&
	          LimbRadiusUnits(CutPart::LeftLowerLeg) > LimbRadiusUnits(CutPart::LeftForearm) &&
	          LimbRadiusUnits(CutPart::LeftHand) == kWristRadiusUnits,
	      "the reach around each joint: thicker limbs, wider");

	// One chain per side: the hand on the forearm on the arm; a lower leg alone.
	Check(CutPartsClash(CutPart::LeftHand, CutPart::LeftForearm) && CutPartsClash(CutPart::LeftForearm, CutPart::LeftArm) &&
	          CutPartsClash(CutPart::LeftArm, CutPart::LeftHand),
	      "a part of the left arm cut: no other part of the left arm");
	Check(!CutPartsClash(CutPart::LeftHand, CutPart::RightForearm) && !CutPartsClash(CutPart::LeftArm, CutPart::LeftLowerLeg) &&
	          !CutPartsClash(CutPart::Head, CutPart::LeftArm),
	      "the other arm, a leg and the head are their own");
	Check(CutPartsClash(CutPart::RightLowerLeg, CutPart::RightLowerLeg) && CutPartsClash(CutPart::Head, CutPart::Head),
	      "a part clashes with itself (cut already)");
	Check(!CutPartsClash(CutPart::LeftLowerLeg, CutPart::RightLowerLeg), "the two legs are their own");

	// The joint as a blade meets it: around the part's origin, along the part.
	NiPoint3 low{};
	NiPoint3 high{};
	JointSegment(CutPart::LeftForearm, NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{20.0f, 0.0f, 0.0f}, low, high);
	Check(low.x < 0.0f && low.x > -5.0f && high.x > 0.0f && high.x < 6.0f && low.y == 0.0f && high.z == 0.0f,
	      "the elbow: a little up the upper arm to a little down the forearm, not the whole forearm");
	NiPoint3 wlow{};
	NiPoint3 whigh{};
	WristSegment(NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{20.0f, 0.0f, 0.0f}, wlow, whigh);
	Check(high.x < wlow.x, "the elbow's stretch ends before the wrist's begins");
	JointSegment(CutPart::LeftArm, NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, -22.0f}, low, high);
	Check(low.z > 0.0f && high.z < -3.0f && high.z > -10.0f, "the shoulder: the upper arm's top");
	JointSegment(CutPart::LeftLowerLeg, NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 0.0f, -27.0f}, low, high);
	Check(low.z > 0.0f && high.z < 0.0f && high.z > -8.0f, "the knee: around the calf's top");

	// The co-save: version 3 holds the limbs; version 2 (hands) still read.
	CutMemory limbs;
	RememberCut(limbs, 0x0001C45Bu, CutPart::RightLowerLeg);
	RememberCut(limbs, 0x0001C45Bu, CutPart::LeftArm);
	const CutHeadsRecord lr = RecordOfCuts(limbs);
	CutMemory back;
	auto same = [](UInt32 id, UInt32& out) {
		out = id;
		return true;
	};
	Check(CutsOfRecord(&lr, sizeof(lr), kCutHeadsVersion, same, back) && back.count == 2 &&
	          CutRemembered(back, 0x0001C45Bu, CutPart::RightLowerLeg) && CutRemembered(back, 0x0001C45Bu, CutPart::LeftArm),
	      "the limbs read back from a version 3 record");
	CutMemory fromV2;
	Check(kCutHeadsVersion == 3 && CutsOfRecord(&lr, sizeof(lr), kCutHeadsVersionHands, same, fromV2) &&
	          fromV2.count == 0,
	      "a version 2 record knows no limbs: a part past the hands is not read as a head");
	CutMemory handsV2;
	RememberCut(handsV2, 0x0001C45Bu, CutPart::LeftHand);
	const CutHeadsRecord hr = RecordOfCuts(handsV2);
	CutMemory handsBack;
	Check(CutsOfRecord(&hr, sizeof(hr), kCutHeadsVersionHands, same, handsBack) && handsBack.count == 1 &&
	          CutRemembered(handsBack, 0x0001C45Bu, CutPart::LeftHand),
	      "a version 2 record's hands read as before");
}

void TestSides() {
	std::printf("which bone pointers each side's shapes give up\n");
	Check(SwapBoneOnBodySide(true, false), "the body's shapes: the head bone collapses at the neck");
	Check(SwapBoneOnBodySide(false, true), "and anything under the head");
	Check(!SwapBoneOnBodySide(false, false), "the body's own bones stay");
	Check(SwapBoneOnHeadSide(false, false), "the head's shapes: the neck, spine and clavicles collapse under it");
	Check(!SwapBoneOnHeadSide(true, false) && !SwapBoneOnHeadSide(false, true), "the head and its own bones stay");
	std::printf("which side a shape is, by its bones\n");
	Check(ShapeIsHeadSide(3, 3), "the head's bones only (a hood, hair): the head's");
	Check(ShapeIsHeadSide(2, 5), "FaceGenFace, the head and neck of its five bones: the head's");
	Check(ShapeIsHeadSide(1, 3), "a third: the head's");
	Check(!ShapeIsHeadSide(2, 10) && !ShapeIsHeadSide(2, 19),
	      "a shirt with the neck in its collar: the body's (the harness's beggar of 2026-10-30, its bound's middle a "
	      "hair nearer the head)");
	Check(!ShapeIsHeadSide(1, 4), "under a third: the body's");
	Check(!ShapeIsHeadSide(0, 0), "no bones read: not by its bones");
	std::printf("a shape's side, the same at every reading\n");
	// FaceGenFace at the cut: the head and Neck1 of its five bones - the part's; its three other bones and Neck1
	// then point at the cut's part node. Read again half a second later only the head is still a head bone, 1 of
	// 5: by the ratio it was the body's, and its head bone went to the stump - the face a point at the neck, the
	// hair and the teeth alone on the ground (Nadi, 2026-11-15; "FaceGenFace(body, 1/5)" five times in the log).
	Check(ShapeSideFor(false, false, 2, 5, false) == ShapeSide::Part, "FaceGenFace at the cut, 2 of 5: the part's");
	Check(ShapeSideFor(true, false, 1, 5, false) == ShapeSide::Part,
	      "read again, 1 of 5 but holding the cut's part node: still the part's");
	Check(ShapeSideFor(false, true, 2, 5, true) == ShapeSide::Body,
	      "a shape holding the cut's stump node stays the body's, whatever its bones and its bound say now");
	Check(ShapeSideFor(true, true, 0, 5, false) == ShapeSide::Part, "holding both (never written): the part's");
	Check(ShapeSideFor(false, false, 2, 10, true) == ShapeSide::Body, "a new shirt, 2 of 10: the body's, by its bones");
	Check(ShapeSideFor(false, false, 1, 3, false) == ShapeSide::Part, "a new hood, a third: the part's");
	Check(ShapeSideFor(false, false, 0, 0, true) == ShapeSide::Part && ShapeSideFor(false, false, 0, 0, false) == ShapeSide::Body,
	      "no bones read: by its bound");
	std::printf("a cut when its check no longer holds\n");
	Check(CutFateFor(true, true, false, true) == CutFate::Keep && CutFateFor(true, true, false, false) == CutFate::Keep,
	      "the check holds: the cut stands");
	// A cut corpse's clothes taken off: the root the same, the shape that held the check gone, the face and the
	// other shapes still pointing at the cut's nodes. Forgotten, those nodes were zeroed under them - their
	// vertices at the world's origin, the stretch to the horizon - and the cut made again in whatever slot was
	// free (OBVR.log 2026-11-15 22:06, "83CD4A90's 3D changed - its cut forgotten (head neck: root 8EC03B80 ->
	// 8EC03B80, skins rebuilt)").
	Check(CutFateFor(true, true, true, true) == CutFate::Reswap,
	      "the check gone, the root the same, shapes still on the cut's nodes: kept, its skins read again");
	Check(CutFateFor(true, true, true, false) == CutFate::Forget,
	      "the check gone and no shape on the cut's nodes (a load that reused the root's address): forgotten");
	Check(CutFateFor(false, true, false, true) == CutFate::Forget && CutFateFor(false, true, true, true) == CutFate::Forget,
	      "another root: forgotten");
	Check(CutFateFor(true, false, false, true) == CutFate::Forget && CutFateFor(true, false, true, true) == CutFate::Forget,
	      "the part's bones gone: forgotten");
	Check(CutFateFor(false, false, true, false) == CutFate::Forget, "nothing left: forgotten");
	std::printf("a limb's own skin: which shapes are drawn a second time for the part\n");
	// A foot is 2 of a foot mesh's 8 bones, a forearm 3 of a cuirass's 18: the shape is the body's, the limb's
	// vertices collapse into the stump and nothing of it lies on the ground. Such a shape gets a copy for the
	// part, taken before the swap, while its part bones are still the real ones.
	// Always: there is no setting for it (Nadi, 2026-11-16: it is always on, the setting can go).
	Check(PartCopyWanted(false, ShapeSide::Body, 2, false), "a limb cut, a body's shape with bones of the part: copied");
	Check(!PartCopyWanted(true, ShapeSide::Body, 2, false), "a head cut: none (the face is the part's own shape)");
	Check(!PartCopyWanted(false, ShapeSide::Part, 3, false), "a shape that is the part's already (a hand's mesh): none");
	Check(!PartCopyWanted(false, ShapeSide::Body, 0, false),
	      "no bone of the part left in it (swapped before, or another limb's copy): none - one copy a shape");
	// The engine's decal shapes (a cut mark, a blood stain on the skin) are never copied: the clone's decal
	// property holds no decal, and the decal shader reads the first one unasked (0x00805FE4 after 0x007EE1D0
	// answered 0) - the game crashed at a hand cut off a body with three marks on it (Linux, 2026-11-16 14:06).
	Check(!PartCopyWanted(false, ShapeSide::Body, 2, true), "a decal shape of the body with bones of the part: none");
	Check(!PartCopyWanted(true, ShapeSide::Body, 2, true) && !PartCopyWanted(false, ShapeSide::Part, 3, true) &&
	          !PartCopyWanted(false, ShapeSide::Body, 0, true),
	      "a decal shape is copied in no other case either");
	std::printf("the engine's decal shapes by their name\n");
	Check(IsDecalShapeName("Decal:Foot:upperMusc.001 0") && IsDecalShapeName("Decal"), "\"Decal...\": a decal shape");
	Check(!IsDecalShapeName("Foot:upperMusc.001 0") && !IsDecalShapeName("Arms.001") && !IsDecalShapeName("decal:x"),
	      "a body's shape, and another case: none");
	Check(!IsDecalShapeName("Deca") && !IsDecalShapeName("") && !IsDecalShapeName(nullptr), "a shorter name, none, no name: none");
	std::printf("the copy's bones\n");
	Check(!CopyBoneToPartNode(true, false) && !CopyBoneToPartNode(false, true), "the part's bone and what hangs under it stay");
	Check(CopyBoneToPartNode(false, false), "every other bone - the body's, the other limb's, another cut's node - collapses at the part");
	std::printf("the copy's own skin instance\n");
	// The engine's clone of a shape alone hands back the original's NiSkinInstance (0x0072BFA0 returns `this`
	// when neither the root parent nor a bone is cloned with it): the first run in the game refused every copy
	// (dismember-limb-skin-nostage 20261116-091701, "the clone has no bone list of its own").
	Check(CopySkinFor(0x1000, 0x1000, 0x2000, 0x2000, 14) == CopySkin::Build,
	      "the clone shares the original's instance: one of its own is built");
	Check(CopySkinFor(0, 0x1000, 0, 0x2000, 14) == CopySkin::Build, "the clone has no instance: one is built");
	Check(CopySkinFor(0x3000, 0x1000, 0x4000, 0x2000, 14) == CopySkin::Own,
	      "an instance and a bone list of its own (a model cloned with its bones): used as it is");
	Check(CopySkinFor(0x3000, 0x1000, 0x2000, 0x2000, 14) == CopySkin::Refuse,
	      "another instance on the original's bone list: refused, never written");
	Check(CopySkinFor(0x3000, 0x1000, 0, 0x2000, 14) == CopySkin::Refuse, "another instance without a bone list: refused");
	Check(CopySkinFor(0x1000, 0, 0x2000, 0x2000, 14) == CopySkin::Refuse, "the original has no skin: refused");
	Check(CopySkinFor(0x1000, 0x1000, 0, 0, 14) == CopySkin::Refuse, "the original has no bone list: refused");
	Check(CopySkinFor(0x1000, 0x1000, 0x2000, 0x2000, 0) == CopySkin::Refuse &&
	          CopySkinFor(0x1000, 0x1000, 0x2000, 0x2000, kSkinCopyMostBones + 1) == CopySkin::Refuse,
	      "no bone, or more than a skin has: refused");
	Check(CopySkinFor(0x1000, 0x1000, 0x2000, 0x2000, kSkinCopyMostBones) == CopySkin::Build, "the most bones a skin has: built");
	Check(SkinIsPlainInstance(kNiSkinInstanceVtable) && !SkinIsPlainInstance(0x00A7D61C) && !SkinIsPlainInstance(0),
	      "only a plain NiSkinInstance is rebuilt, by its vtable");
	SkinInstanceImage image;
	std::memset(&image, 0xCD, sizeof(image));
	image.vtable = 0x00A7D61C;  // as NiObject's constructor leaves it
	image.refCount = 0;
	FillSkinInstance(image, 0x5000, 0x6000, 0x7000, 0x8000);
	Check(image.vtable == kNiSkinInstanceVtable && image.refCount == 0, "the new instance: NiSkinInstance's vtable, the count left to its taker");
	Check(image.data == 0x5000 && image.partition == 0x6000 && image.rootParent == 0x7000 && image.bones == 0x8000,
	      "the data, the partition, the root parent and its own bone list where the engine reads them");
	Check(image.frame == 0xFFFFFFFFu && image.rest[0] == 0 && image.rest[1] == 0 && image.rest[2] == 0 && image.rest[3] == 0,
	      "0xFFFFFFFF at +0x18 and nothing after it, as the engine's own");
	Check(reinterpret_cast<const UInt8*>(&image.bones) - reinterpret_cast<const UInt8*>(&image) == 0x14 &&
	          reinterpret_cast<const UInt8*>(&image.frame) - reinterpret_cast<const UInt8*>(&image) == 0x18,
	      "the bone list at +0x14, the frame at +0x18");
	std::printf("the head's push\n");
	const NiPoint3 slow = CutPush(NiPoint3{100.0f, 0.0f, 0.0f});
	Check(slow.x == 100.0f, "a push under kCutPushMostUnits stays as it is");
	const NiPoint3 fast = CutPush(NiPoint3{0.0f, 1300.0f, 0.0f});
	Check(fast.y > kCutPushMostUnits - 0.01f && fast.y < kCutPushMostUnits + 0.01f && fast.x == 0.0f,
	      "a harness thrust's 1300 units/s: cut down to the most, the way kept");
}

// The feet at the ankle (Nadi, 2026-11-15; built 2026-11-16 once a limb's own skin had run in the game).
void TestFeet() {
	std::printf("the feet at the ankle\n");
	Check(static_cast<UInt8>(CutPart::LeftFoot) == 9 && static_cast<UInt8>(CutPart::RightFoot) == 10 &&
	          static_cast<UInt8>(CutPart::RightLowerLeg) == 8,
	      "the feet after the lower legs: no value of the co-save renumbered");
	// Both installs' skeleton.nif (pyffi, 2026-11-16): bhkMalleableConstraint (Foot, Calf), held in the foot's list.
	const CutPartBones left = BonesOfCut(CutPart::LeftFoot);
	Check(std::strcmp(left.part, "Bip01 L Foot") == 0 && std::strcmp(left.joint, "Bip01 L Calf") == 0 &&
	          std::strcmp(left.stump, "Bip01 L Calf") == 0 && std::strcmp(left.other, "Bip01 R Foot") == 0 &&
	          std::strcmp(left.next, "Bip01 L Toe0") == 0,
	      "the left foot: off the calf's joint, the stump on the calf, the right foot the other, the toe the way on");
	const CutPartBones right = BonesOfCut(CutPart::RightFoot);
	Check(std::strcmp(right.part, "Bip01 R Foot") == 0 && std::strcmp(right.joint, "Bip01 R Calf") == 0 &&
	          std::strcmp(right.stump, "Bip01 R Calf") == 0 && std::strcmp(right.other, "Bip01 L Foot") == 0 &&
	          std::strcmp(right.next, "Bip01 R Toe0") == 0,
	      "the right foot likewise");
	Check(std::strcmp(CutPartName(CutPart::LeftFoot), "left foot") == 0 && std::strcmp(CutPartName(CutPart::RightFoot), "right foot") == 0 &&
	          std::strcmp(CutJointName(CutPart::LeftFoot), "ankle") == 0 && std::strcmp(CutJointName(CutPart::RightFoot), "ankle") == 0,
	      "their names, and the ankle");
	Check(IsLimbCut(CutPart::LeftFoot) && IsLimbCut(CutPart::RightFoot), "a foot is a limb cut: its joint's stretch read each frame");
	Check(CapScaleFor(CutPart::LeftFoot) == kAnkleCapScale && kAnkleCapScale > kWristCapScale && kAnkleCapScale < kKneeCapScale,
	      "the cap: an ankle wider than a wrist, thinner than a knee");
	Check(LimbRadiusUnits(CutPart::RightFoot) == kAnkleRadiusUnits && kAnkleRadiusUnits > kWristRadiusUnits &&
	          kAnkleRadiusUnits < kKneeRadiusUnits,
	      "the reach around it likewise");
	Check(CutPartsClash(CutPart::LeftFoot, CutPart::LeftLowerLeg) && CutPartsClash(CutPart::RightLowerLeg, CutPart::RightFoot) &&
	          CutPartsClash(CutPart::LeftFoot, CutPart::LeftFoot),
	      "a foot and its lower leg are one chain: one cut a leg");
	Check(!CutPartsClash(CutPart::LeftFoot, CutPart::RightFoot) && !CutPartsClash(CutPart::LeftFoot, CutPart::RightLowerLeg) &&
	          !CutPartsClash(CutPart::LeftFoot, CutPart::LeftHand) && !CutPartsClash(CutPart::RightFoot, CutPart::Head),
	      "the other leg, the arms and the head are their own");
	// The ankle as a blade meets it: around the foot bone's origin, along the foot - never the whole foot.
	NiPoint3 low{};
	NiPoint3 high{};
	JointSegment(CutPart::LeftFoot, NiPoint3{0.0f, 0.0f, 0.0f}, NiPoint3{0.0f, 12.0f, 0.0f}, low, high);
	Check(low.y < 0.0f && low.y > -4.0f && high.y > 0.0f && high.y < 5.0f && low.x == 0.0f && high.z == 0.0f,
	      "the ankle: a little behind the foot's joint to a little into the foot");
	// A killing strike on a leg: the lower leg first, then the foot.
	CutPart parts[kLimbsOfBodyPartMost];
	Check(LimbsOfBodyPart(BodyPart::LeftLeg, parts) == 2 && parts[0] == CutPart::LeftLowerLeg && parts[1] == CutPart::LeftFoot,
	      "a strike on the left leg: its lower leg, then its foot");
	Check(LimbsOfBodyPart(BodyPart::RightLeg, parts) == 2 && parts[0] == CutPart::RightLowerLeg && parts[1] == CutPart::RightFoot,
	      "on the right leg likewise");
	Check(LimbsOfBodyPart(BodyPart::LeftArm, parts) == 2 && parts[0] == CutPart::LeftForearm && parts[1] == CutPart::LeftArm,
	      "on the left arm as before: the forearm, then the whole arm");
	Check(LimbsOfBodyPart(BodyPart::RightArm, parts) == 2 && parts[0] == CutPart::RightForearm && parts[1] == CutPart::RightArm,
	      "on the right arm as before");
	Check(LimbsOfBodyPart(BodyPart::Torso, parts) == 0 && LimbsOfBodyPart(BodyPart::Head, parts) == 0 &&
	          LimbsOfBodyPart(BodyPart::Neck, parts) == 0,
	      "the torso, the head and the neck have no limb");
	// The co-save: version 3 as before - a DLL that does not know the feet skips them (a part it does not know).
	CutMemory feet;
	RememberCut(feet, 0x0001C45Bu, CutPart::LeftFoot);
	RememberCut(feet, 0x0001C45Bu, CutPart::RightFoot);
	Check(feet.count == 2, "both feet remembered");
	CutHeadsRecord record = RecordOfCuts(feet);
	CutMemory back;
	auto same = [](UInt32 id, UInt32& out) {
		out = id;
		return true;
	};
	Check(CutsOfRecord(&record, sizeof(record), kCutHeadsVersion, same, back) && back.count == 2 &&
	          CutRemembered(back, 0x0001C45Bu, CutPart::LeftFoot) && CutRemembered(back, 0x0001C45Bu, CutPart::RightFoot),
	      "the feet read back from a version 3 record");
	record.parts[1] = static_cast<UInt8>(kCutPartCount);
	CutMemory oneLess;
	Check(CutsOfRecord(&record, sizeof(record), kCutHeadsVersion, same, oneLess) && oneLess.count == 1 &&
	          CutRemembered(oneLess, 0x0001C45Bu, CutPart::LeftFoot),
	      "a part past the list in a record (a later DLL's): skipped, never read as a head");
	CutMemory none;
	Check(!RememberCut(none, 0x0001C45Bu, static_cast<CutPart>(kCutPartCount)) && none.count == 0, "nor remembered");
}

}  // namespace

bool NearP(const NiPoint3& a, const NiPoint3& b, float within = 1e-3f) {
	const NiPoint3 d{a.x - b.x, a.y - b.y, a.z - b.z};
	return d.x * d.x + d.y * d.y + d.z * d.z <= within * within;
}

NiTransform TurnedTransform(float yawRadians, const NiPoint3& pos, float scale) {
	NiTransform t{};
	const float c = std::cos(yawRadians);
	const float s = std::sin(yawRadians);
	t.rot.data[0][0] = c;
	t.rot.data[0][1] = -s;
	t.rot.data[1][0] = s;
	t.rot.data[1][1] = c;
	t.rot.data[2][2] = 1.0f;
	t.pos = pos;
	t.scale = scale;
	return t;
}

NiPoint3 Apply(const NiTransform& t, const NiPoint3& v) { return t.pos + t.rot * (v * t.scale); }

void TestCapFacing() {
	std::printf("the wound cap's facing, read from its normals\n");
	// A disc in the bone's space at z = -5, its normals up (+z): it faces up.
	const NiPoint3 verts[] = {{1, 0, -5}, {-1, 0, -5}, {0, 1, -5}, {0, -1, -5}};
	const NiPoint3 up[] = {{0, 0, 1}, {0, 0, 1}, {0, 0, 1}, {0, 0, 1}};
	NiTransform same{};
	same.rot = NiMatrix33::Identity();
	same.scale = 1.0f;
	CapFacing f;
	AddCapFacing(f, verts, up, 4, same);
	Check(f.count == 4 && f.unitNormals == 4 && NearP(CapCentre(f), NiPoint3{0, 0, -5}), "four vertices, unit normals, the centre");
	Check(CapFacingAlong(f, NiPoint3{0, 0, -1}) < -0.99f, "normals up, asked down: facing away (-1)");
	Check(CapFacingAlong(f, NiPoint3{0, 0, 1}) > 0.99f, "asked up: facing it (+1)");
	// The skin-to-bone turn and offset carry the vertices and the normals.
	NiTransform shift{};
	shift.rot.data[0][0] = 1.0f;
	shift.rot.data[1][2] = -1.0f;
	shift.rot.data[2][1] = 1.0f;  // +z to -y
	shift.pos = NiPoint3{0, 0, 2};
	shift.scale = 1.0f;
	CapFacing g;
	AddCapFacing(g, verts, up, 4, shift);
	Check(CapFacingAlong(g, NiPoint3{0, -1, 0}) > 0.99f, "turned by the skin-to-bone: its normals turned with it");
	const NiPoint3 bad[] = {{0, 0, 0}, {0, 0, 7}, {0, 0, 1}, {0, 0, 1}};
	CapFacing h;
	AddCapFacing(h, verts, bad, 4, same);
	Check(h.unitNormals == 2, "normals not of unit length are counted apart");
	CapFacing none;
	Check(CapFacingAlong(none, NiPoint3{0, 0, 1}) == 0.0f && NearP(CapCentre(none), NiPoint3{0, 0, 0}), "nothing read: 0");
	AddCapFacing(none, verts, nullptr, 4, same);
	Check(none.count == 0, "no normals: nothing added");
}

void TestCapFlip() {
	std::printf("the head's cap turned over about its own middle\n");
	// The head's cap faced up into the head (2026-11-03, headset: the head's
	// underside see-through): the same cap turned half round about an axis
	// across `down`, through its centre, faces down out of it, in place.
	const NiTransform head = TurnedTransform(0.7f, NiPoint3{100, 50, 120}, 1.1f);
	const NiPoint3 centre{0.5f, -0.3f, -6.0f};
	const NiPoint3 down{0, 0, -1};
	const NiTransform t = FlippedCap(head, centre, down);
	Check(NearP(Apply(t, centre), Apply(head, centre)), "the centre stays where it was");
	const NiPoint3 downWorld = head.rot * down;
	const NiPoint3 turned = t.rot * down;
	Check(NearP(turned, downWorld * -1.0f), "what pointed down points up: the facing turned over");
	const NiPoint3 a{2, 1, -6};
	const NiPoint3 b{-1, 3, -4};
	const NiPoint3 da = Apply(t, a) - Apply(t, b);
	const NiPoint3 db = Apply(head, a) - Apply(head, b);
	Check(std::fabs(std::sqrt(da.LengthSquared()) - std::sqrt(db.LengthSquared())) < 1e-3f, "distances kept: no stretch");
	Check(t.scale == head.scale, "the scale kept");
	const NiTransform side = FlippedCap(head, centre, NiPoint3{1, 0, 0});
	Check(NearP(side.rot * NiPoint3{1, 0, 0}, (head.rot * NiPoint3{1, 0, 0}) * -1.0f), "any down: turned over it");
}

void TestCutWorld() {
	std::printf("a cut and the world it was made in\n");
	Check(CutInWorld(7, 7), "made in this world: read");
	Check(!CutInWorld(7, 8) && !CutInWorld(7, 6), "another world: not read as it is");
	Check(!CutInWorld(0, 7) && !CutInWorld(0, 0), "a cut from no world: not read");
	// A load frees the actors made at runtime (the crash of 2026-11-07 23:18
	// in StepCuts) and keeps others with their 3D (a load in the same cell).
	Check(CutWorldFor(7, 7, 0x1000u, 0u) == CutWorldStep::Read, "this world: read, the form table not asked");
	Check(CutWorldFor(7, 8, 0x1000u, 0x1000u) == CutWorldStep::Recheck,
	      "a load since, the table holds the same actor: taken into this world, its 3D checked as before");
	Check(CutWorldFor(7, 8, 0x1000u, 0x2000u) == CutWorldStep::Drop,
	      "a load since, the table answers with another actor: dropped unread");
	Check(CutWorldFor(7, 8, 0x1000u, 0u) == CutWorldStep::Drop, "a load since, the form id gone: dropped unread");
	Check(CutWorldFor(0, 8, 0u, 0u) == CutWorldStep::Drop, "no actor and no world: dropped");
}

void TestCutLimit() {
	std::printf("the most cuts at once ([Hands] DismemberMostCuts)\n");
	Check(CutSettings{}.most == static_cast<int>(kCutsMost), "the default: every slot");
	const CutLimit in = CutLimitFor(64);
	Check(in.most == 64 && !in.clamped, "64 asked: 64, as asked");
	const CutLimit low = CutLimitFor(3);
	Check(low.most == kCutsLeast && low.clamped, "below the least: the least, said");
	const CutLimit negative = CutLimitFor(-5);
	Check(negative.most == kCutsLeast && negative.clamped, "below zero: the least, said");
	const CutLimit high = CutLimitFor(500);
	Check(high.most == kCutsMost && high.clamped, "above the slots: all the slots, said");
	Check(CutLimitFor(static_cast<int>(kCutsLeast)).most == kCutsLeast && !CutLimitFor(static_cast<int>(kCutsLeast)).clamped,
	      "the least itself: as asked");
	Check(CutLimitFor(static_cast<int>(kCutsMost)).most == kCutsMost && !CutLimitFor(static_cast<int>(kCutsMost)).clamped,
	      "all the slots: as asked");
	Check(CutRoom(15, 16), "fewer standing than the limit: room");
	Check(!CutRoom(16, 16), "as many standing as the limit: no room");
	Check(!CutRoom(40, 16), "the limit lowered under the cuts standing: none freed, no room until they go");
	Check(CutRoom(0, kCutsLeast), "none standing: room");
}

void TestCutSlots() {
	std::printf("the cut slots and their cost\n");
	Check(kCutsMost >= kCutMemoryMost, "every cut the co-save remembers can stand again after a load");
	Check(kCutsMost >= 128, "a camp's or a gate's dead: at least 128 (Walkers' gate-guards, 90 kills)");
	CutCostWindow w;
	Check(!AddCutCost(w, 10.0, 3, 3), "the first frame: no line yet");
	Check(!AddCutCost(w, 30.0, 5, 3), "the second: no line yet");
	Check(AddCutCost(w, 20.0, 4, 3), "the third of three: a line due");
	Check(w.frames == 3 && std::fabs(w.sumMicros - 60.0) < 1e-9 && std::fabs(w.maxMicros - 30.0) < 1e-9 && w.mostLive == 5,
	      "the window holds the frames, the sum, the longest and the most cuts");
	Check(std::fabs(CutCostMean(w) - 20.0) < 1e-9, "its mean");
	w = CutCostWindow{};
	Check(CutCostMean(w) == 0.0, "an empty window: mean 0");
	Check(!AddCutCost(w, 5.0, 0, 0) && w.frames == 1, "no frames per line: counted, never due");
	w = CutCostWindow{};
	const double nan = std::numeric_limits<double>::quiet_NaN();
	Check(!AddCutCost(w, nan, 1, 1) && w.frames == 0, "a time that is no number: not counted");
	Check(!AddCutCost(w, -1.0, 1, 1) && w.frames == 0, "a negative time: not counted");
}

void TestCapEntries() {
	std::printf("the caps' engine functions\n");
	Check(CapEntryOf(true, false) == CapEntry::AsRead && CapEntryCallable(CapEntry::AsRead), "as read: called");
	Check(CapEntryOf(true, true) == CapEntry::AsRead, "as read wins over a jump read into it");
	Check(CapEntryOf(false, true) == CapEntry::Detoured && CapEntryCallable(CapEntry::Detoured),
	      "another plugin's jump at the entry: called through it");
	Check(CapEntryOf(false, false) == CapEntry::Unknown && !CapEntryCallable(CapEntry::Unknown),
	      "other bytes, no jump: not called, no caps");
	std::printf("the cut body's skins read again\n");
	float t = 0.0f;
	Check(!CutRescanDue(t, 0.011f), "a frame after the cut: not yet");
	bool due = false;
	for (int i = 0; i < 50 && !due; ++i) {
		due = CutRescanDue(t, 0.011f);
	}
	Check(due && t == 0.0f, "half a second on: due, the clock started over");
	t = 0.4f;
	Check(!CutRescanDue(t, -1.0f) && t == 0.4f, "a negative frame time: nothing counted");
	const float nan = std::numeric_limits<float>::quiet_NaN();
	Check(!CutRescanDue(t, nan) && t == 0.4f, "not a number: nothing counted");
	Check(CutRescanDue(t, 0.2f), "a long frame over the half second: due at once");
}

int main() {
	TestCapEntries();
	TestCutSlots();
	TestCapFacing();
	TestCapFlip();
	TestCutMemory();
	TestBlood();
	TestEdge();
	TestNeckTouched();
	TestDecide();
	TestCutSound();
	TestKillingBlow();
	TestKillingStrike();
	TestKillingSweep();
	TestWalkersMessages();
	TestSides();
	TestLimbs();
	TestFeet();
	TestCutWorld();
	TestCutLimit();
	if (g_failures > 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
