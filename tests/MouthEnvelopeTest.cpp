// Checks the voice's loudness made into the mouth's opening
// (game/MouthEnvelopeLogic.h, docs/mirror-spec.md 19): the room's noise
// followed as a floor (down fast, up slowly, within its bounds), the opening
// between the gate and full, the attack and release, a first block taken as
// the room, the clamps on the level and the block's length, and a voice's
// syllables over a noisy room.

#include <cmath>
#include <cstdio>
#include <limits>

#include "game/MouthEnvelopeLogic.h"

using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float tolerance) { return std::fabs(a - b) <= tolerance; }

constexpr float kBlock = 0.01f;  // a 10 ms block, as WASAPI hands them

// `seconds` of blocks at one level; the opening after the last.
float Hold(MouthEnvelope& e, float db, float seconds, const MouthEnvelopeTuning& t) {
	float opening = e.opening;
	const int blocks = static_cast<int>(seconds / kBlock + 0.5f);
	for (int i = 0; i < blocks; ++i) {
		opening = StepMouthEnvelope(e, db, kBlock, t);
	}
	return opening;
}

void TestLevelClamp() {
	std::printf("The level as a number the envelope can use\n");
	Check(ClampMouthLevelDb(std::numeric_limits<float>::quiet_NaN()) == kMouthSilenceDb, "not a number: silence");
	Check(ClampMouthLevelDb(-std::numeric_limits<float>::infinity()) == kMouthSilenceDb, "minus infinity: silence");
	Check(ClampMouthLevelDb(-500.0f) == kMouthSilenceDb, "below silence: silence");
	Check(ClampMouthLevelDb(6.0f) == 0.0f, "over full scale: full scale");
	Check(ClampMouthLevelDb(-33.0f) == -33.0f, "a level between: as it is");
}

void TestFollowShare() {
	std::printf("The share a value moves in a block\n");
	Check(MouthFollowShare(0.01f, 0.0f) == 1.0f, "no time constant: all the way");
	Check(MouthFollowShare(0.0f, 0.1f) == 0.0f, "no time: nothing");
	Check(MouthFollowShare(-1.0f, 0.1f) == 0.0f, "negative time: nothing");
	Check(Near(MouthFollowShare(0.1f, 0.1f), 1.0f - std::exp(-1.0f), 1e-6f), "one time constant: 1 - 1/e");
}

void TestTarget() {
	std::printf("The opening the level asks for\n");
	const MouthEnvelopeTuning t;
	Check(MouthTarget(-60.0f, -60.0f, t) == 0.0f, "at the floor: shut");
	Check(MouthTarget(-60.0f + t.gateDb, -60.0f, t) == 0.0f, "at the gate: still shut");
	Check(Near(MouthTarget(-60.0f + (t.gateDb + t.fullDb) * 0.5f, -60.0f, t), 0.5f, 1e-5f), "half way in dB: half open");
	Check(MouthTarget(-60.0f + t.fullDb, -60.0f, t) == 1.0f, "at full: wide open");
	Check(MouthTarget(-10.0f, -60.0f, t) == 1.0f, "past full: wide open, no more");
	Check(MouthTarget(-90.0f, -60.0f, t) == 0.0f, "below the floor: shut");
	MouthEnvelopeTuning flat;
	flat.gateDb = 10.0f;
	flat.fullDb = 10.0f;
	Check(MouthTarget(-50.0f, -60.0f, flat) == 1.0f && MouthTarget(-50.5f, -60.0f, flat) == 0.0f,
	      "gate and full the same: a switch at the gate");
}

void TestFirstBlockIsTheRoom() {
	std::printf("The first block is the room\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope e;
	Check(StepMouthEnvelope(e, -20.0f, kBlock, t) == 0.0f, "a voice in the first block opens nothing");
	Check(e.started && Near(e.floorDb, -25.0f, 1e-6f), "the floor starts there, held at its highest");
	MouthEnvelope quiet;
	StepMouthEnvelope(quiet, -100.0f, kBlock, t);
	Check(quiet.floorDb == t.lowestFloorDb, "digital silence: the floor at its lowest");
	MouthEnvelope room;
	StepMouthEnvelope(room, -55.0f, kBlock, t);
	Check(room.floorDb == -55.0f, "a quiet room: the floor at its level");
}

void TestQuietRoomOpensNothing() {
	std::printf("A steady room opens nothing\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope e;
	Check(Hold(e, -55.0f, 5.0f, t) == 0.0f, "five seconds of the same hiss: shut");
	Check(Near(e.floorDb, -55.0f, 1e-4f), "the floor on the hiss");
}

void TestVoiceOpensAndCloses() {
	std::printf("A voice over the room opens the mouth, silence shuts it\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope e;
	Hold(e, -60.0f, 1.0f, t);
	const float afterAttack = Hold(e, -30.0f, 0.1f, t);  // 30 dB over the room
	Check(afterAttack > 0.95f, "loud speech: wide open within 100 ms");
	const float afterRelease = Hold(e, -60.0f, 0.4f, t);
	Check(afterRelease < 0.01f, "back to the room: shut within 400 ms");
	MouthEnvelope m;
	Hold(m, -60.0f, 1.0f, t);
	const float soft = Hold(m, -60.0f + (t.gateDb + t.fullDb) * 0.5f, 0.3f, t);
	Check(soft > 0.4f && soft < 0.6f, "a voice half way between gate and full: about half open");
}

void TestAttackFasterThanRelease() {
	std::printf("Opening is faster than closing\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope up;
	Hold(up, -60.0f, 1.0f, t);
	const float opened = Hold(up, -20.0f, 0.03f, t);
	MouthEnvelope down;
	Hold(down, -60.0f, 1.0f, t);
	Hold(down, -20.0f, 0.5f, t);
	const float closed = 1.0f - Hold(down, -60.0f, 0.03f, t);
	Check(opened > closed, "30 ms open moves further than 30 ms shut");
}

void TestFloorFollows() {
	std::printf("The floor: down fast, up slowly\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope e;
	Hold(e, -50.0f, 0.5f, t);
	Hold(e, -70.0f, 3.0f, t);
	Check(Near(e.floorDb, -70.0f, 0.05f), "a quieter room: the floor there within three seconds");
	MouthEnvelope r;
	Hold(r, -70.0f, 0.5f, t);
	Hold(r, -40.0f, 1.0f, t);
	Check(Near(r.floorDb, -70.0f + t.floorRiseDbPerSecond * 1.0f, 0.05f), "a louder room: the floor climbs its rate");
	Hold(r, -40.0f, 60.0f, t);
	Check(Near(r.floorDb, -40.0f, 1e-4f), "and reaches it, never past it");
	MouthEnvelope loud;
	Hold(loud, -70.0f, 0.5f, t);
	Hold(loud, -5.0f, 120.0f, t);
	Check(loud.floorDb == t.highestFloorDb, "a long shout: the floor stops at its highest");
}

void TestSyllablesOverNoise() {
	std::printf("Speech: syllables at four a second over a fan\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope e;
	Hold(e, -52.0f, 1.0f, t);
	float first = 0.0f;
	float most = 0.0f;
	float least = 1.0f;
	for (int syllable = 0; syllable < 40; ++syllable) {  // ten seconds of talking
		most = Hold(e, -24.0f, 0.15f, t);
		least = Hold(e, -50.0f, 0.10f, t);
		first = syllable == 0 ? most : first;
	}
	Check(first > 0.95f, "the first syllable opens the mouth wide");
	Check(most > 0.8f, "each syllable still opens it after ten seconds of talking (measured 0.83)");
	Check(least < 0.25f, "each pause still nearly shuts it (measured 0.16)");
	Check(e.floorDb > -52.0f && e.floorDb < -48.0f, "the pauses keep the floor near the pauses' noise");
}

void TestBlockLength() {
	std::printf("The block's length\n");
	const MouthEnvelopeTuning t;
	MouthEnvelope stalled;
	Hold(stalled, -60.0f, 1.0f, t);
	StepMouthEnvelope(stalled, -60.0f, 30.0f, t);
	StepMouthEnvelope(stalled, -20.0f, 30.0f, t);
	Check(Near(stalled.floorDb, -60.0f + t.floorRiseDbPerSecond * 0.5f, 1e-4f),
	      "a stalled block counts as half a second");
	MouthEnvelope still;
	Hold(still, -60.0f, 1.0f, t);
	const float before = still.opening;
	StepMouthEnvelope(still, -20.0f, 0.0f, t);
	StepMouthEnvelope(still, -20.0f, -1.0f, t);
	Check(still.opening == before && still.floorDb == -60.0f, "a block of no length moves nothing");
	MouthEnvelope nan;
	Hold(nan, -60.0f, 1.0f, t);
	StepMouthEnvelope(nan, -20.0f, std::numeric_limits<float>::quiet_NaN(), t);
	Check(nan.opening == 0.0f && nan.floorDb == -60.0f, "a length that is not a number moves nothing");
}

void TestOpeningBounded() {
	std::printf("The opening stays 0 to 1\n");
	MouthEnvelopeTuning snappy;
	snappy.attackSeconds = 0.0f;
	snappy.releaseSeconds = 0.0f;
	MouthEnvelope e;
	Hold(e, -60.0f, 1.0f, snappy);
	Check(StepMouthEnvelope(e, 0.0f, kBlock, snappy) == 1.0f, "no attack: wide open at once, not past");
	Check(StepMouthEnvelope(e, -120.0f, kBlock, snappy) == 0.0f, "no release: shut at once, not below");
}

}  // namespace

int main() {
	TestLevelClamp();
	TestFollowShare();
	TestTarget();
	TestFirstBlockIsTheRoom();
	TestQuietRoomOpensNothing();
	TestVoiceOpensAndCloses();
	TestAttackFasterThanRelease();
	TestFloorFollows();
	TestSyllablesOverNoise();
	TestBlockLength();
	TestOpeningBounded();
	if (g_failures > 0) {
		std::printf("%d failing check(s)\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
