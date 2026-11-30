#pragma once

// What the swimmer's log says (camera/hands/SwimLog.cpp; docs/swimming-spec.md
// "The log"): the one run with the strokes (2026-11-28) left no line per
// stroke, so it could not tell whether a stroke moved the player or how fast.
// Now, without a line a frame:
//
// - a stroke, from the catch to the let go (or a hand joining or leaving it):
//   which hands, how long, how long it pulled, the hands' and the pull's
//   peaks, the glide before and after, and what the player's Move was given
//   meanwhile - the arms' step, the game's own (the stick's, or the push that
//   shows the game a swimmer) and the step applied;
// - a hand whose grip closed but holds no water: why (vr::SwimBusyReason);
// - out of the water: the strokes, and the same three steps summed.
//
// Pure tallies over plain values; covered by swim_log_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "vr/SwimStroke.h"

namespace obvr::vr {

// The steps the player's Move was given (game/SwimStep.cpp), summed: the
// arms' asked, the game's own, the one applied - game units, their lengths.
struct SwimMoveTotals {
	float arms = 0.0f;
	float engine = 0.0f;
	float applied = 0.0f;
	UInt32 moves = 0;  // Move calls
};

inline void AddMoveTotals(SwimMoveTotals& into, const SwimMoveTotals& add) {
	into.arms += add.arms;
	into.engine += add.engine;
	into.applied += add.applied;
	into.moves += add.moves;
}

// One stroke. hands: bit 0 the right role's, bit 1 the left role's; 0 none.
struct SwimStrokeTally {
	UInt8 hands = 0;
	float seconds = 0.0f;
	float pullSeconds = 0.0f;   // the frames its pull counted (SwimVerdict::pulling)
	float handPeak = 0.0f;      // m/s against the head
	float pullPeak = 0.0f;      // units a second asked
	float glideBefore = 0.0f;   // the swimmer's speed the frame before the catch
	float glideAfter = 0.0f;    // and the frame it ended
	SwimMoveTotals move;
};

struct SwimSessionTally {
	float seconds = 0.0f;
	UInt32 strokes = 0;
	UInt32 bothHands = 0;  // strokes made with both hands
	SwimMoveTotals move;
};

struct SwimLogState {
	bool swimming = false;
	float lastSpeed = 0.0f;
	bool refusedWas[2] = {false, false};
	SwimStrokeTally stroke;
	SwimSessionTally session;
};

// What one frame has to say.
struct SwimLogEvents {
	bool entered = false;      // the swim began
	bool left = false;         // it ended: `session` is its tally
	bool strokeEnded = false;  // `stroke` is the one that ended
	SwimStrokeTally stroke;
	SwimSessionTally session;
	bool refused[2] = {false, false};  // the hand's grip closed this frame but it holds no water
};

// The held hands as bits.
inline UInt8 SwimHeldMask(const SwimState& s) {
	return static_cast<UInt8>((s.caught[0] ? 1 : 0) | (s.caught[1] ? 2 : 0));
}

namespace swim_log_detail {

inline float Length(const NiPoint3& v) { return math::Sqrt(v.LengthSquared()); }

inline void EndStroke(SwimLogState& s, float speedNow, SwimLogEvents& e) {
	s.stroke.glideAfter = speedNow;
	e.strokeEnded = true;
	e.stroke = s.stroke;
	++s.session.strokes;
	if (s.stroke.hands == 3) {
		++s.session.bothHands;
	}
	s.stroke = SwimStrokeTally{};
}

}  // namespace swim_log_detail

// One frame. `held`: SwimHeldMask after this frame's StepSwim; `closedBusy`:
// each hand tracked with its grip closed but busy; `move`: the Move wrap's
// steps since the last frame.
inline SwimLogEvents StepSwimLog(SwimLogState& s, bool swimming, UInt8 held, const SwimVerdict& v,
                                 const SwimMoveTotals& move, const bool (&closedBusy)[2], float dt) {
	SwimLogEvents e;
	const float speed = swim_log_detail::Length(v.velocity);
	if (!swimming) {
		if (s.swimming) {
			if (s.stroke.hands != 0) {
				swim_log_detail::EndStroke(s, speed, e);
			}
			e.left = true;
			e.session = s.session;
		}
		s = SwimLogState{};
		return e;
	}
	e.entered = !s.swimming;
	s.swimming = true;
	s.session.seconds += dt;
	AddMoveTotals(s.session.move, move);
	if (s.stroke.hands != 0 && held != s.stroke.hands) {
		swim_log_detail::EndStroke(s, speed, e);
	}
	if (held != 0 && s.stroke.hands == 0) {
		s.stroke.hands = held;
		s.stroke.glideBefore = s.lastSpeed;
	}
	if (s.stroke.hands != 0) {
		SwimStrokeTally& t = s.stroke;
		t.seconds += dt;
		t.pullSeconds += v.pulling ? dt : 0.0f;
		t.handPeak = v.handSpeed > t.handPeak ? v.handSpeed : t.handPeak;
		t.pullPeak = v.pullSpeed > t.pullPeak ? v.pullSpeed : t.pullPeak;
		AddMoveTotals(t.move, move);
	}
	for (int i = 0; i < 2; ++i) {
		e.refused[i] = closedBusy[i] && !s.refusedWas[i];
		s.refusedWas[i] = closedBusy[i];
	}
	s.lastSpeed = speed;
	return e;
}

// The hands of a stroke, for the log.
inline const char* SwimHandsName(UInt8 hands) {
	return hands == 3 ? "both hands" : (hands == 1 ? "the weapon hand" : (hands == 2 ? "the other hand" : "no hand"));
}

inline const char* SwimBusyWhyText(SwimBusyWhy why) {
	switch (why) {
	case SwimBusyWhy::HolsterReach:
		return "its grip is a holster's reach";
	case SwimBusyWhy::HoldsThing:
		return "it holds a grabbed thing";
	case SwimBusyWhy::WeaponDrawn:
		return "a weapon (or the fists) is drawn";
	case SwimBusyWhy::TwoHanderOrBow:
		return "a two-hander or a bow is drawn";
	case SwimBusyWhy::Torch:
		return "it holds a torch";
	default:
		return "nothing - it should have caught";
	}
}

}  // namespace obvr::vr
