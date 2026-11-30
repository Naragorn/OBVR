#pragma once

// The mouth in the mirror follows the player's voice (docs/mirror-spec.md 16):
// the microphone's loudness, block by block, made into how far the mouth
// opens, 0 shut to 1 wide. Runs on the microphone's thread
// (platform/MicLevel.cpp), once for each block the device hands over (about
// 10 ms); the game thread only reads the result.
//
// - The room's noise is followed as a floor: the floor sinks to a quieter room
//   fast and climbs to a louder one slowly, so a voice stands out above it,
//   and a fan, the headset's hiss or a quiet room open nothing. The pauses
//   between words pull it back down while someone talks on and on.
// - The mouth starts to open `gateDb` above the floor and is wide open
//   `fullDb` above it, in a straight line in decibels between.
// - It opens fast (attack) and closes a little slower (release): it moves with
//   the syllables and does not twitch on a single loud click.
//
// Pure, over plain values. mouth_envelope_test covers every flow.

#include <cmath>

namespace obvr::game {

// The level of no sound at all; nothing reads lower.
inline constexpr float kMouthSilenceDb = -120.0f;

struct MouthEnvelopeTuning {
	float gateDb = 8.0f;                // above the floor: the mouth starts to open
	float fullDb = 28.0f;               // above the floor: wide open
	float floorRiseDbPerSecond = 2.0f;  // a louder room: the floor climbs this fast
	float floorFallSeconds = 0.4f;      // a quieter room (or a pause): the floor follows with this time constant
	float attackSeconds = 0.025f;       // the mouth opening, its time constant
	float releaseSeconds = 0.06f;       // and closing
	float lowestFloorDb = -80.0f;       // the floor stays within these: digital silence is no room,
	float highestFloorDb = -25.0f;      // and a long shout does not become one
};

struct MouthEnvelope {
	bool started = false;
	float floorDb = kMouthSilenceDb;
	float opening = 0.0f;
};

inline float ClampMouth01(float v) { return v > 0.0f ? (v < 1.0f ? v : 1.0f) : 0.0f; }

// A level as a number the envelope can use: not a number, or below silence,
// is silence; above full scale (a float device can go over) is full scale.
inline float ClampMouthLevelDb(float db) {
	if (!(db > kMouthSilenceDb)) {
		return kMouthSilenceDb;
	}
	return db < 0.0f ? db : 0.0f;
}

// The share of the way to `target` a value moves in `seconds` with the time
// constant `tc`: all of it for no time constant, none for no time.
inline float MouthFollowShare(float seconds, float tc) {
	if (!(tc > 0.0f)) {
		return 1.0f;
	}
	if (!(seconds > 0.0f)) {
		return 0.0f;
	}
	return 1.0f - static_cast<float>(std::exp(-static_cast<double>(seconds) / static_cast<double>(tc)));
}

// The opening the level alone asks for, before the smoothing.
inline float MouthTarget(float levelDb, float floorDb, const MouthEnvelopeTuning& t) {
	const float above = levelDb - floorDb;
	if (!(t.fullDb > t.gateDb)) {
		return above >= t.gateDb ? 1.0f : 0.0f;
	}
	return ClampMouth01((above - t.gateDb) / (t.fullDb - t.gateDb));
}

// One block: its level in dB below full scale and its length in seconds (a
// block longer than half a second counts as half a second: a stall of the
// device's thread is no long silence). Returns the opening after it.
inline float StepMouthEnvelope(MouthEnvelope& e, float levelDb, float seconds, const MouthEnvelopeTuning& t) {
	const float level = ClampMouthLevelDb(levelDb);
	const float dt = seconds > 0.0f ? (seconds < 0.5f ? seconds : 0.5f) : 0.0f;
	const float bounded = level < t.lowestFloorDb ? t.lowestFloorDb : (level > t.highestFloorDb ? t.highestFloorDb : level);
	if (!e.started) {
		// The first block is the room: a voice already going when the mirror
		// opens shows once the first pause pulls the floor down.
		e.started = true;
		e.floorDb = bounded;
		e.opening = 0.0f;
	} else if (bounded > e.floorDb) {
		const float climbed = e.floorDb + t.floorRiseDbPerSecond * dt;
		e.floorDb = climbed < bounded ? climbed : bounded;
	} else {
		e.floorDb += (bounded - e.floorDb) * MouthFollowShare(dt, t.floorFallSeconds);
	}
	const float target = MouthTarget(level, e.floorDb, t);
	const float tc = target > e.opening ? t.attackSeconds : t.releaseSeconds;
	e.opening = ClampMouth01(e.opening + (target - e.opening) * MouthFollowShare(dt, tc));
	return e.opening;
}

}  // namespace obvr::game
