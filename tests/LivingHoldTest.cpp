// The living as bodies (game/LivingHoldLogic.h): which bones a hold and a
// touch soften, the way back, and every end of a hold.

#include <cstdio>

#include "game/LivingHoldLogic.h"

namespace {

using namespace obvr;
using namespace obvr::game;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

SkeletonBones Bones() {
	SkeletonBones b;
	b.head = 0;
	b.spine2 = 2;
	b.spine1 = 3;
	b.upperArm[0] = 6;
	b.forearm[0] = 7;
	b.hand[0] = 8;
	b.upperArm[1] = 9;
	b.forearm[1] = 10;
	b.hand[1] = 11;
	b.thigh[0] = 12;
	b.calf[0] = 13;
	b.foot[0] = 14;
	b.thigh[1] = 15;
	b.calf[1] = 16;
	b.foot[1] = 17;
	return b;
}

bool Has(const LimbGainSet& s, UInt32 bone, float heir, float velocity) {
	for (UInt32 i = 0; i < s.count; ++i) {
		if (s.bone[i].bone == bone) {
			return s.bone[i].heir == heir && s.bone[i].velocity == velocity;
		}
	}
	return false;
}

void TestGains() {
	std::printf("the bones\n");
	const SkeletonBones b = Bones();
	const LimbGainSet arm = HoldGainsFor(BodyPart::RightArm, b);
	Check(arm.count == 4 && Has(arm, 9, 0.0f, 0.0f) && Has(arm, 10, 0.0f, 0.0f) && Has(arm, 11, 0.0f, 0.0f),
	      "a held right arm: its three bones Havok's");
	Check(Has(arm, 2, kHoldChestHeir, kHoldChestVelocity), "... the chest leaning after it");
	const LimbGainSet leg = HoldGainsFor(BodyPart::LeftLeg, b);
	Check(leg.count == 3 && Has(leg, 12, 0.0f, 0.0f) && Has(leg, 14, 0.0f, 0.0f), "a held left leg: thigh to foot");
	const LimbGainSet neck = HoldGainsFor(BodyPart::Neck, b);
	Check(neck.count == 2 && Has(neck, 2, kHoldChestHeir, kHoldChestVelocity) && Has(neck, 3, kHoldChestHeir, kHoldChestVelocity),
	      "held by the neck: the chest leans, the head stays the animation's");
	Check(HoldGainsFor(BodyPart::Column, b).count == 0, "a creature's column: nothing");
	const LimbGainSet touchArm = TouchGainsFor(BodyPart::LeftArm, b);
	Check(touchArm.count == 3 && Has(touchArm, 7, kTouchLooseHeir, kTouchLooseVelocity), "a touched arm: loose");
	const LimbGainSet touchBody = TouchGainsFor(BodyPart::Torso, b);
	Check(touchBody.count == 6 && Has(touchBody, 3, kTouchFirmHeir, kTouchFirmVelocity) &&
	          Has(touchBody, 6, kTouchLooseHeir, kTouchLooseVelocity),
	      "a touched torso: the spine firm, the arms swing with it");
	Check(Has(TouchGainsFor(BodyPart::RightLeg, b), 16, kTouchStiffHeir, kTouchStiffVelocity), "a touched leg: stiff");
	Check(TouchGainsFor(BodyPart::Head, b).count == 0, "a touched head: the spring's, not Havok's");
}

void TestBack() {
	std::printf("the way back\n");
	Check(BlendBackGain(0.0f, 1.0f, 0.0f, false) == 0.0f, "at the start: as left");
	Check(BlendBackGain(0.0f, 1.0f, kBlendBackSeconds * 0.5f, false) == 0.5f, "halfway: halfway");
	Check(BlendBackGain(0.0f, 1.0f, kBlendBackSeconds, false) == 1.0f, "at the end: its own");
	Check(BlendBackGain(0.0f, 1.0f, 0.001f, true) == kBlendBackLeastVelocity, "the velocity gain never at nothing on the way");
	Check(BlendBackGain(0.2f, 1.0f, 5.0f, true) == 1.0f, "long after: its own");
}

LimbHoldInput Input(const NiPoint3& hand) {
	LimbHoldInput in;
	in.allowed = true;
	in.grip = true;
	in.hand = hand;
	in.bodyValid = true;
	in.bodyAt = hand;
	in.holdSeconds = 4.0f;
	in.dtSeconds = 0.02f;
	in.playerStrength = 50.0f;
	in.theirFatigue = 100.0f;
	in.theirFatigueBase = 100.0f;
	return in;
}

LimbHoldState Held(BodyPart part, bool fights) {
	LimbHoldState s;
	StartLimbHold(s, 0x100u, part, fights, NiPoint3{0.0f, 0.0f, 100.0f}, NiPoint3{0.0f, 0.0f, 100.0f});
	return s;
}

void TestHold() {
	std::printf("the hold\n");
	const NiPoint3 at{0.0f, 0.0f, 100.0f};
	LimbHoldState s = Held(BodyPart::RightArm, true);
	LimbHoldVerdict v = StepLimbHold(s, Input(at));
	Check(v.end == LimbHoldEnd::None && v.gap == 0.0f && v.strain == 0.0f, "held still: held, no strain");
	LimbHoldInput in = Input(NiPoint3{5.0f, 0.0f, 100.0f});
	in.bodyAt = at;
	v = StepLimbHold(s, in);
	Check(v.driveTo.x == 5.0f && v.gap == 5.0f && v.strain > 0.0f && v.strain < 1.0f, "moved 5 units: pulled, a little strain");
	Check(v.drag.x == 0.0f, "... within 12 cm: they are not moved");
	in = Input(NiPoint3{20.0f, 0.0f, 100.0f});
	in.bodyAt = at;
	v = StepLimbHold(s, in);
	Check(v.drag.x > 0.0f && v.drag.y == 0.0f && v.drag.z == 0.0f, "20 units across: moved after the hand");
	Check(v.drag.x <= kDragMostUnitsPerSecond * 0.02f + 1e-4f, "... at most 2.5 m/s");
	in = Input(NiPoint3{40.0f, 0.0f, 100.0f});
	in.bodyAt = at;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::Yanked && s.actor == 0, "40 units across: yanked off their feet");
	s = Held(BodyPart::LeftLeg, true);
	in = Input(NiPoint3{26.0f, 0.0f, 100.0f});
	in.bodyAt = at;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::Yanked, "a leg 26 units off: tripped");
}

void TestLiftAndRelease() {
	std::printf("lifted, let go\n");
	const NiPoint3 up{0.0f, 0.0f, 110.0f};
	LimbHoldState s = Held(BodyPart::Neck, true);
	LimbHoldInput in = Input(up);
	in.bodyAt = up;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::None, "the neck 10 units up for a frame: still held");
	LimbHoldVerdict v;
	for (int i = 0; i < 10 && v.end == LimbHoldEnd::None; ++i) {
		v = StepLimbHold(s, in);
	}
	Check(v.end == LimbHoldEnd::Lifted, "... held up 0.12 s: lifted off their feet");
	s = Held(BodyPart::RightArm, true);
	for (int i = 0; i < 10; ++i) {
		v = StepLimbHold(s, in);
	}
	Check(v.end == LimbHoldEnd::None, "an arm lifted: not off their feet");
	in = Input(NiPoint3{0.0f, 0.0f, 100.0f});
	in.grip = false;
	in.handVelocity = NiPoint3{1.0f, 0.0f, 0.0f};
	s = Held(BodyPart::RightArm, true);
	Check(StepLimbHold(s, in).end == LimbHoldEnd::LetGo, "let go at 1 m/s: let go");
	s = Held(BodyPart::RightArm, true);
	in.handVelocity = NiPoint3{3.0f, 0.0f, 0.0f};
	v = StepLimbHold(s, in);
	Check(v.end == LimbHoldEnd::Thrown && v.throwVelocity.x == 3.0f, "let go at 3 m/s: thrown down with the hand's speed");
	Check(LimbHoldEndKnocks(LimbHoldEnd::Thrown) && !LimbHoldEndKnocks(LimbHoldEnd::LetGo), "a throw knocks, a let go does not");
}

void TestEnds() {
	std::printf("the other ends\n");
	const NiPoint3 at{0.0f, 0.0f, 100.0f};
	LimbHoldState s = Held(BodyPart::RightArm, true);
	LimbHoldInput in = Input(at);
	in.allowed = false;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::Gone, "not allowed: gone");
	s = Held(BodyPart::RightArm, true);
	in = Input(at);
	in.knockState = 1;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::Gone, "an arm held, they go down: gone (the engine's)");
	s = Held(BodyPart::Neck, true);
	Check(StepLimbHold(s, in).end == LimbHoldEnd::ChokedOut, "the throat held, they go down: choked out");
	s = Held(BodyPart::RightArm, true);
	in = Input(at);
	in.dtSeconds = 1.0f;
	LimbHoldVerdict v;
	for (int i = 0; i < 5 && v.end == LimbHoldEnd::None; ++i) {
		v = StepLimbHold(s, in);
	}
	Check(v.end == LimbHoldEnd::BrokeFree && s.actor == 0, "an arm held 4 s: broke free");
	s = Held(BodyPart::Neck, true);
	v = LimbHoldVerdict{};
	int seconds = 0;
	for (; seconds < 10 && v.end == LimbHoldEnd::None; ++seconds) {
		v = StepLimbHold(s, in);
	}
	Check(v.end == LimbHoldEnd::BrokeFree && seconds == 8, "the throat held: free after twice as long");
	s = Held(BodyPart::RightArm, true);
	in = Input(at);
	in.bodyValid = false;
	Check(StepLimbHold(s, in).end == LimbHoldEnd::Gone, "the body unread: gone");
	LimbHoldState none;
	Check(StepLimbHold(none, Input(at)).end == LimbHoldEnd::None, "nobody held: nothing");
}

void TestChoke() {
	std::printf("the choke\n");
	Check(ChokeDrainPerSecond(120.0f, 50.0f) == 20.0f, "Strength 50: a fatigue of 120 in 6 s");
	Check(ChokeDrainPerSecond(120.0f, 100.0f) == 40.0f, "Strength 100: twice as fast");
	Check(ChokeDrainPerSecond(0.0f, 50.0f) == 0.0f, "no fatigue read: nothing");
	const NiPoint3 at{0.0f, 0.0f, 100.0f};
	LimbHoldState s = Held(BodyPart::Neck, false);
	LimbHoldInput in = Input(at);
	in.dtSeconds = 0.1f;
	in.theirFatigueBase = 120.0f;
	LimbHoldVerdict v = StepLimbHold(s, in);
	Check(v.fatigueDrain > 1.99f && v.fatigueDrain < 2.01f, "a tenth of a second: a tenth of the rate");
	Check(!v.tellAttacked, "... not yet an attack");
	bool told = false;
	for (int i = 0; i < 6; ++i) {
		told = StepLimbHold(s, in).tellAttacked || told;
	}
	Check(told, "someone peaceful choked half a second: an attack");
	in.theirFatigue = 0.5f;
	v = StepLimbHold(s, in);
	Check(v.fatigueDrain > 1.49f && v.fatigueDrain < 1.51f, "near the end: taken just below nothing, so the game knocks them out");
	Check(!StepLimbHold(s, in).tellAttacked, "the attack told once");
	LimbHoldState fighter = Held(BodyPart::Neck, true);
	bool toldFighter = false;
	for (int i = 0; i < 8; ++i) {
		toldFighter = StepLimbHold(fighter, in).tellAttacked || toldFighter;
	}
	Check(!toldFighter, "a fighter choked: no attack to tell");
	LimbHoldState arm = Held(BodyPart::LeftArm, false);
	Check(StepLimbHold(arm, Input(at)).fatigueDrain == 0.0f, "an arm held: no choke");
}

void TestDrawn() {
	std::printf("the hand drawn on the part\n");
	LimbHoldState s;
	StartLimbHold(s, 0x100u, BodyPart::RightArm, true, NiPoint3{0.0f, 0.0f, 100.0f}, NiPoint3{3.0f, 0.0f, 100.0f});
	const NiPoint3 hand{10.0f, 0.0f, 100.0f};
	NiPoint3 at = DrawnHandAt(s, hand, NiPoint3{5.0f, 0.0f, 100.0f}, true);
	Check(at.x == 2.0f && at.y == 0.0f && at.z == 100.0f, "the part lagging: the hand drawn where it took hold of it");
	at = DrawnHandAt(s, hand, NiPoint3{60.0f, 0.0f, 100.0f}, true);
	Check(at.x == 10.0f, "the part far from the controller: the controller's place");
	at = DrawnHandAt(s, hand, NiPoint3{5.0f, 0.0f, 100.0f}, false);
	Check(at.x == 10.0f, "the body unread: the controller's place");
}

void TestTakes() {
	std::printf("the take\n");
	Check(LimbHoldTakes(true, true, true, false, 12.0f, 14.0f, BodyPart::LeftArm), "a fighter 12 units off: taken");
	Check(!LimbHoldTakes(true, true, false, false, 12.0f, 14.0f, BodyPart::LeftArm), "someone peaceful 12 units off: not");
	Check(LimbHoldTakes(true, true, false, false, 4.0f, 14.0f, BodyPart::LeftArm), "someone peaceful 4 units off: taken");
	Check(!LimbHoldTakes(true, false, true, false, 0.0f, 14.0f, BodyPart::LeftArm), "someone down: the ragdoll hold's");
	Check(!LimbHoldTakes(true, true, true, true, 0.0f, 14.0f, BodyPart::LeftArm), "the hand busy: not");
	Check(!LimbHoldTakes(false, true, true, false, 0.0f, 14.0f, BodyPart::LeftArm), "the setting off: not");
	Check(!LimbHoldTakes(true, true, true, false, 0.0f, 14.0f, BodyPart::Column), "a creature's column: not");
	Check(OnTheThroat(NiPoint3{0.0f, 11.0f, 96.0f}, NiPoint3{0.0f, 0.0f, 100.0f}),
	      "a hand on the torso's surface 4 under the neck's bone, 11 across: the throat");
	Check(!OnTheThroat(NiPoint3{0.0f, 0.0f, 90.0f}, NiPoint3{0.0f, 0.0f, 100.0f}), "10 units under it: the chest");
	Check(!OnTheThroat(NiPoint3{0.0f, 0.0f, 105.0f}, NiPoint3{0.0f, 0.0f, 100.0f}), "5 over it: the head's");
	Check(!OnTheThroat(NiPoint3{20.0f, 0.0f, 100.0f}, NiPoint3{0.0f, 0.0f, 100.0f}), "20 across: a shoulder");
	Check(StrainOf(2.0f) == 0.0f && StrainOf(kStrainFullUnits + 5.0f) == 1.0f, "the strain: none near, full far");
}

}  // namespace

int main() {
	const SkeletonBones bones = Bones();
	Check(TouchGainsFor(BodyPart::RightArm, bones, true).count == 0 &&
	      TouchGainsFor(BodyPart::LeftArm, bones, true).count == 0, "combat arms keep their animation");
	Check(TouchGainsFor(BodyPart::Torso, bones, true).count == 2, "a chest touch leaves combat arms alone");
	Check(TouchGainsFor(BodyPart::RightLeg, bones, true).count == 3, "combat legs still react");
	TestGains();
	TestBack();
	TestHold();
	TestLiftAndRelease();
	TestEnds();
	TestChoke();
	TestDrawn();
	TestTakes();
	std::printf(g_failures == 0 ? "all passed\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
