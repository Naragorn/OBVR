#pragma once

// Riding by the reins (docs/riding-reins-spec.md; Nadi, 2026-12-03: "bauen
// wir das reiten am pferd mit den reins nach"). On a horse a grip closed in
// front of the rider takes a rein, either hand or both. With a rein held:
//   - a flick of the hand down, or its trigger, spurs the horse on: the pace
//     is fluid (Nadi, 2026-12-09: "jo machen wir auch stufenlos"), a share of
//     the full gallop that a spur raises by how hard it is - a trigger or a
//     light flick a slow walk from a stand, the hardest flick a full gallop -
//     and that eases over a few seconds to a cruise below it;
//   - the hands moved to a side, or one rein drawn back past the other, turn
//     the horse, by how far;
//   - both reins drawn back (one hand's, when it holds them alone) slow the
//     horse as hard as they are drawn, and where it is slowed to it stays;
//     drawn back again at a stand and held, the horse backs for as long;
//   - let go, the horse keeps its pace for the coast's time and then eases to
//     a stand.
// With the reins on the stick does not ride (Nadi, 2026-12-09: the player
// picks reins or stick in the guide and the settings): the caller gives the
// game the reins' keys alone.
//
// A rein is held only while its grip is (Nadi, 2026-12-09: "die reins ... soll
// man mit grip halten und nicht einfach in der hand haben immer"; the reins
// put into the hands on mounting, 2026-12-06, and their switch are gone).
//
// The shape of it is what riders of other VR mods are used to (Skyrim VR's
// "Horse Reins" and DovaVR Locomotion, a rival Oblivion mod's reins; their
// descriptions read, ideas only): gaits by a whip of the reins, steering by
// the hands' way from where they took the reins, a pull to slow, a dead zone
// with a rest that follows a still hand so its drift never adds up.
//
// Everything here is plain values. A hand's places are metres in the horse's
// axes (x to its right, y ahead, z up): `fromHead` from the rider's head, for
// where a rein can be taken; `at` from a point of the room that stays while a
// rein is held (the room is carried by the horse), so the head's own leaning
// never reads as a pull. The caller
// (camera/hands/Reins.cpp) reads the hands and the horse and gives the game
// the keys; game/HorseTurn.cpp scales the game's own turn of the horse by the
// reins' share. Covered by reins_test.
//
// The numbers are first guesses until the headset (docs/guesses-overview.md).

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::vr {

struct ReinsSettings {
	bool enabled = true;        // [Hands] Reins
	float coastSeconds = 2.5f;  // [Hands] ReinsCoastSeconds: the gait kept with the reins let go
	float lengthMetres = 1.6f;  // [Hands] ReinsLength: each drawn strap, bit to hand (vr/ReinsDrawn.h)
};

// Where a rein can be taken, from the rider's head: ahead of the body, within
// reach, to either side of the horse's neck, between the chest and the lap.
inline constexpr float kReinsAheadLeast = 0.10f;
inline constexpr float kReinsAheadMost = 0.75f;
inline constexpr float kReinsSideMost = 0.40f;
inline constexpr float kReinsBelowLeast = 0.20f;
inline constexpr float kReinsBelowMost = 0.90f;
// Steering: nothing inside the dead zone, the full turn at the travel, the
// least share of the game's turn just past the dead zone.
inline constexpr float kReinsSteerDead = 0.04f;
inline constexpr float kReinsSteerTravel = 0.20f;
inline constexpr float kReinsLeastTurnShare = 0.1f;
// The pull: it starts past the dead zone and ends inside the ease.
inline constexpr float kReinsPullDead = 0.02f;
inline constexpr float kReinsPullEase = 0.01f;
// A pull takes a gait only once it has lasted this long: the hand drawn back to whip, or coming back after it,
// crosses the pull's dead zone for a moment (Nadi's ride of 2026-12-09: "wenn ich die reins aufs pferd haue passiert
// direkt danach oft ein slow down zu früh" - 22 of 30 spurs with a gait down a few frames before or after).
inline constexpr float kReinsPullDwellSeconds = 0.25f;
inline constexpr float kReinsPulseInterval = 0.10f;
// The pace, a share of the full gallop's effort: up to kReinsWalkTop the game's walk at a pace from
// kReinsWalkPaceLeast to its own, over it the game's gallop from kReinsGallopPaceLeast (slower, a gallop's stride
// reads as a slowed-down sprint - the rival's notes) to its own; back to the walk only under kReinsGallopBelow.
inline constexpr float kReinsWalkTop = 0.30f;
inline constexpr float kReinsGallopBelow = 0.26f;
inline constexpr float kReinsWalkPaceLeast = 0.35f;
inline constexpr float kReinsGallopPaceLeast = 0.6f;
// A spur raises the effort by kReinsSpurLeast (the trigger, the lightest flick) to kReinsSpurMost (a flick falling at
// kReinsFlickFullSpeed), and the effort then eases over kReinsSpurFadeSeconds to kReinsCruiseShare of where the spur
// took it.
// Nadi's ride of 2026-12-11: with all of it from the hardest flick (3.5 m/s) every one of 86 spurs but four took the
// horse to the full gallop at once - no slow walk; two or three spurs are the full gallop now.
inline constexpr float kReinsSpurLeast = 0.25f;
inline constexpr float kReinsSpurMost = 0.45f;
inline constexpr float kReinsFlickFullSpeed = 5.0f;
inline constexpr float kReinsCruiseShare = 0.7f;
inline constexpr float kReinsSpurFadeSeconds = 8.0f;
// The pull slows by how far the reins are drawn past the ease: all of kReinsBrakePerSecond at kReinsPullTravel.
inline constexpr float kReinsPullTravel = 0.065f;
// 1.5 until 2026-12-11: drawn back 20 to 50 cm, the gallop stood in half a second, the walk between never felt.
inline constexpr float kReinsBrakePerSecond = 0.6f;
inline constexpr float kReinsCoastEasePerSecond = 0.5f;  // let go, after the coast: the effort lost a second
inline constexpr float kReinsBackHoldSeconds = 1.0f;  // a pull begun at a stand and held this long backs
// The flick: the hand faster down than this, slowed again within the time, at least the drop.
inline constexpr float kReinsFlickSpeed = 1.1f;
inline constexpr float kReinsFlickStopSpeed = 0.3f;
inline constexpr float kReinsFlickSeconds = 0.3f;
// A flick's fall must reach this speed somewhere (Nadi's ride of 2026-12-11, 15:30: every pull read as a flick, the
// falls peaking at 1.1 to 2.0 m/s, the reins drawn down toward the lap more than back; the harness's flick 4.2 m/s).
inline constexpr float kReinsFlickPeakSpeed = 2.5f;
// A fall that came this much back toward the rider for each unit down is a pull, not a flick (Nadi's ride of
// 2026-12-11: the reins drawn back came down with the hands, read as spurs - 40 in the last ride, none drawn back).
inline constexpr float kReinsFlickMostBack = 0.6f;
inline constexpr float kReinsFlickDrop = 0.04f;
// A fall that ends this far ahead of where the hand was drawn back to within kReinsGiveBackSeconds is the reins given
// back after a pull, not a flick (Nadi's ride of 2026-12-11, 2026-12-12: "nach oben und hinten gezogen am ende sehr sehr
// oft" - each hand coming back from a pull fell at 1.1 to 3.8 m/s and spurred the horse on, 37 times, 12 of them past
// the flick's 2.5 m/s peak; the gallop never ended).
inline constexpr float kReinsGiveBackAhead = 0.07f;
inline constexpr float kReinsGiveBackSeconds = 0.6f;
inline constexpr float kReinsGiveBackJitter = 0.01f;
inline constexpr float kReinsTriggerPull = 0.5f;
// A hand this near its rest carries the rest along, over this time: its drift never adds up.
inline constexpr float kReinsRestFollowWithin = 0.02f;
inline constexpr float kReinsRestFollowSeconds = 1.0f;

enum class ReinsGait : UInt8 { Stand, Walk, Gallop };

inline const char* ReinsGaitName(ReinsGait g) {
	return g == ReinsGait::Gallop ? "gallop" : g == ReinsGait::Walk ? "walk" : "stand";
}

struct ReinsHand {
	bool tracked = false;
	bool grip = false;     // the grip held closed
	float trigger = 0.0f;  // 0 released, 1 pulled through
	NiPoint3 at{0.0f, 0.0f, 0.0f};        // from the room's anchor, the horse's axes, metres
	NiPoint3 fromHead{0.0f, 0.0f, 0.0f};  // from the rider's head, the same axes
};

// Hand 0 is the right role's, hand 1 the left's.
struct ReinsInput {
	bool riding = false;  // on a horse with the hands running (ReinsRiding)
	bool live = false;    // and no menu up, no fly camera (ReinsLive)
	float dt = 0.0f;
	ReinsHand hand[2];
};

enum class ReinsFlick : UInt8 { Ready, Falling, Spent };

struct ReinsHandState {
	float given = 0.0f;  // pull already present at the spur, unwound on release
	bool holding = false;
	bool gripWas = false;
	bool triggerWas = false;
	NiPoint3 rest{0.0f, 0.0f, 0.0f};  // where the hand holds the rein at rest (`at`)
	NiPoint3 last{0.0f, 0.0f, 0.0f};
	bool lastValid = false;
	ReinsFlick flick = ReinsFlick::Ready;
	float fallSeconds = 0.0f;
	float fallFrom = 0.0f;
	float fallFromY = 0.0f;  // where ahead the fall began
	float fallPeak = 0.0f;  // the fastest of the fall, m/s
	float backY = 0.0f;     // the furthest back the hand was lately (`at`.y)
	float backAge = 0.0f;   // seconds since it was there
};

struct ReinsState {
	ReinsHandState hand[2];
	ReinsGait gait = ReinsGait::Stand;
	float effort = 0.0f;        // the pace, 0 a stand .. 1 the full gallop
	float cruise = 0.0f;        // what the effort eases to after a spur
	float fadePerSecond = 0.0f; // and how fast
	float coast = 0.0f;         // seconds with no tracked hand on a rein
	bool pulling = false;
	bool pullRaw = false;        // the reins are back past the dead zone, counted or not yet
	float pullDwell = 0.0f;      // for how long
	float tension = 0.0f;  // common brake demand, also takes up the straps
	float pulseWait = 0.0f;
	bool pullFromStand = false;  // the pull began at a stand: held, it backs
	float pullSeconds = 0.0f;
	bool backing = false;
};

struct ReinsVerdict {
	bool holding = false;  // a hand has a rein
	// The game's keys from the reins this frame.
	bool forward = false;
	bool back = false;
	bool left = false;
	bool right = false;
	bool run = false;
	float pace = 1.0f;       // the game's pace factor for the gait, 0..1
	float effort = 0.0f;     // the pace as a share of the full gallop, for the log
	float turnShare = 1.0f;  // of the game's turn of the horse; 1 while the reins do not steer
	float steer = 0.0f;      // -1 full left .. 1 full right, for the log
	float pulse = 0.0f;      // amplitude this step, zero between pulses
	float pull = 0.0f;       // metres the reins are drawn back, for the log
	ReinsGait gait = ReinsGait::Stand;
	bool tookNow[2] = {false, false};
	bool letGoNow[2] = {false, false};
	bool spurNow = false;
	float spurSpeed = 0.0f;   // the spur's flick, m/s (0: the trigger), for the log
	bool slowedNow = false;   // the pull took the gallop down to the walk
	bool stoppedNow = false;  // the pull, or the coast, stood the horse
};

namespace reins_detail {

inline bool Number(float v) { return v == v && v > -1.0e6f && v < 1.0e6f; }
inline bool Place(const NiPoint3& p) { return Number(p.x) && Number(p.y) && Number(p.z); }

inline bool InReach(const NiPoint3& fromHead) {
	if (!Place(fromHead)) {
		return false;
	}
	const float side = fromHead.x < 0.0f ? -fromHead.x : fromHead.x;
	const float below = -fromHead.z;
	return fromHead.y >= kReinsAheadLeast && fromHead.y <= kReinsAheadMost && side <= kReinsSideMost &&
	       below >= kReinsBelowLeast && below <= kReinsBelowMost;
}

// The hand's fall this frame: whether a flick ended in it, and how hard it was (0 the lightest .. 1 a fall at
// kReinsFlickFullSpeed) in `strength`.
inline bool StepFlick(ReinsHandState& s, const NiPoint3& at, float dt, float& strength) {
	bool flicked = false;
	if (!s.lastValid || at.y <= s.backY + kReinsGiveBackJitter) {
		s.backY = s.lastValid && s.backY < at.y ? s.backY : at.y;
		s.backAge = 0.0f;
	} else {
		s.backAge += dt;
		if (s.backAge > kReinsGiveBackSeconds) {
			s.backY = at.y;
			s.backAge = 0.0f;
		}
	}
	if (s.lastValid && dt > 0.0f) {
		const float down = (s.last.z - at.z) / dt;
		if (s.flick == ReinsFlick::Ready) {
			if (down > kReinsFlickSpeed) {
				s.flick = ReinsFlick::Falling;
				s.fallSeconds = dt;
				s.fallFrom = s.last.z;
				s.fallFromY = s.last.y;
				s.fallPeak = down;
			}
		} else if (s.flick == ReinsFlick::Falling) {
			s.fallSeconds += dt;
			s.fallPeak = down > s.fallPeak ? down : s.fallPeak;
			if (down < kReinsFlickStopSpeed) {
				const float drop = s.fallFrom - at.z;
				// A short brake can now end well inside the old 7 cm return threshold.
				const bool returning = s.rest.y - s.fallFromY > kReinsPullDead &&
				                       at.y - s.fallFromY > kReinsGiveBackJitter && at.y >= s.rest.y - kReinsPullEase;
				flicked = !returning && drop >= kReinsFlickDrop && s.fallFromY - at.y < drop * kReinsFlickMostBack &&
				          s.fallPeak >= kReinsFlickPeakSpeed && at.y - s.backY < kReinsGiveBackAhead;
				const float k = (s.fallPeak - kReinsFlickPeakSpeed) / (kReinsFlickFullSpeed - kReinsFlickPeakSpeed);
				strength = k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k);
				s.flick = ReinsFlick::Ready;
			} else if (s.fallSeconds > kReinsFlickSeconds) {
				s.flick = ReinsFlick::Spent;
			}
		} else if (down < kReinsFlickStopSpeed) {
			s.flick = ReinsFlick::Ready;
		}
	}
	s.last = at;
	s.lastValid = true;
	return flicked;
}

// The rest follows only a still hand near it, in every axis. Lowered below it the hand pulls (ReinsPullOf; 2026-12-11:
// the reins drawn down toward the lap never read as a pull while the rest followed the height at once); raised, it
// does nothing, and the rest stays where it was (until 2026-12-12 it was carried up at once, so a hand raised - in a
// pull up and back - and lowered to where it rode before was a pull toward the lap for as long as it stayed there).
inline void FollowRest(ReinsHandState& s, const NiPoint3& at, float dt) {
	const float dx = at.x - s.rest.x;
	const float dy = at.y - s.rest.y;
	const float dz = at.z - s.rest.z;
	if (dx * dx + dy * dy + dz * dz < kReinsRestFollowWithin * kReinsRestFollowWithin) {
		const float share = dt < kReinsRestFollowSeconds ? dt / kReinsRestFollowSeconds : 1.0f;
		s.rest.x += dx * share;
		s.rest.y += dy * share;
		s.rest.z += dz * share;
	}
}

// How far a hand has drawn its rein: back toward the rider and down toward the lap, from its rest.
inline float ReinsPullOf(const NiPoint3& rest, const NiPoint3& at) {
	const float down = rest.z - at.z;
	return (rest.y - at.y) + (down > 0.0f ? down : 0.0f);
}

// Off the horse, or the setting off: everything forgotten, the grips and
// triggers remembered as they are so none is an edge on the next mount.
inline void Forget(ReinsState& s, const ReinsInput& in, ReinsVerdict& v) {
	for (int i = 0; i < 2; ++i) {
		v.letGoNow[i] = s.hand[i].holding;
		s.hand[i] = ReinsHandState{};
		s.hand[i].gripWas = in.hand[i].grip;
		s.hand[i].triggerWas = in.hand[i].trigger >= kReinsTriggerPull;
	}
	s.gait = ReinsGait::Stand;
	s.effort = s.cruise = s.fadePerSecond = 0.0f;
	s.coast = 0.0f;
	s.pulling = s.pullRaw = s.pullFromStand = s.backing = false;
	s.pullSeconds = s.pullDwell = s.tension = s.pulseWait = 0.0f;
}

// What the hands on the reins did this frame.
struct ReinsHands {
	int held = 0;  // hands on a rein and seen
	bool counted[2] = {false, false};
	float side[2] = {0.0f, 0.0f};  // each one's way to the right of its rest
	float back[2] = {0.0f, 0.0f};  // and back from it (the steering's)
	float pull[2] = {0.0f, 0.0f};  // and drawn, back and down (ReinsPullOf)
	bool falling = false;
	bool spur = false;             // a flick or a trigger of one of them
	float spurStrength = 0.0f;     // the hardest of this frame's, 0 (the trigger, a light flick) .. 1
	float spurSpeed = 0.0f;        // its fall's fastest, m/s (0: the trigger)
};

inline ReinsHands StepHands(ReinsState& s, const ReinsInput& in, float dt, ReinsVerdict& v) {
	ReinsHands hands;
	for (int i = 0; i < 2; ++i) {
		const ReinsHand& h = in.hand[i];
		ReinsHandState& hs = s.hand[i];
		if (!h.tracked || !Place(h.at)) {
			hs.lastValid = false;  // an untracked hand keeps its rein: nothing is known of its grip
			hs.flick = ReinsFlick::Ready;
			continue;
		}
		const bool triggerNow = h.trigger >= kReinsTriggerPull;
		if (hs.holding && !h.grip) {
			hs.holding = false;
			v.letGoNow[i] = true;
		} else if (!hs.holding && h.grip && !hs.gripWas && InReach(h.fromHead)) {
			hs.holding = true;
			hs.rest = h.at;
			hs.given = 0.0f;
			hs.flick = ReinsFlick::Ready;
			v.tookNow[i] = true;
		}
		float strength = 0.0f;
		const bool flicked = StepFlick(hs, h.at, dt, strength);
		if (hs.holding && !v.tookNow[i] && (flicked || (triggerNow && !hs.triggerWas))) {
			hands.spur = true;
			if (flicked && hs.fallPeak > hands.spurSpeed) {
				hands.spurSpeed = hs.fallPeak;
				hands.spurStrength = strength;
			}
		}
		hs.gripWas = h.grip;
		hs.triggerWas = triggerNow;
		if (hs.holding) {
			FollowRest(hs, h.at, dt);
			hands.side[i] = h.at.x - hs.rest.x;
			hands.back[i] = hs.rest.y - h.at.y;
			const float pull = ReinsPullOf(hs.rest, h.at);
			if (pull < hs.given) {
				hs.given = pull > 0.0f ? pull : 0.0f;
			}
			hands.falling = hands.falling || hs.flick == ReinsFlick::Falling;
			hands.pull[i] = pull - hs.given;
			hands.counted[i] = true;
			++hands.held;
		}
	}
	return hands;
}

// The pull, counted: it slows by how far the reins are drawn (`share`, 0..1), and where the horse is slowed to it
// stays; begun at a stand and held, backing.
inline void StepPull(ReinsState& s, bool pullNow, float share, float dt, ReinsVerdict& v) {
	if (pullNow && !s.pulling) {
		s.pullSeconds = 0.0f;
		s.pullFromStand = !(s.effort > 0.0f);
	}
	if (pullNow) {
		s.pullSeconds += dt;
		if (s.effort > 0.0f) {
			s.effort -= share * kReinsBrakePerSecond * dt;
			if (!(s.effort > 0.0f)) {
				s.effort = 0.0f;
				v.stoppedNow = true;
			}
			s.cruise = s.effort;  // no easing below where the pull left it, no climbing back
		}
		if (s.pullFromStand && s.pullSeconds >= kReinsBackHoldSeconds) {
			s.backing = true;
		}
	} else {
		s.backing = false;
		s.pullFromStand = false;
	}
	s.pulling = pullNow;
}

// A spur: the effort up by how hard it was, then easing to its cruise.
inline void Spur(ReinsState& s, float strength) {
	const float k = Number(strength) ? (strength < 0.0f ? 0.0f : (strength > 1.0f ? 1.0f : strength)) : 0.0f;
	const float effort = s.effort + kReinsSpurLeast + (kReinsSpurMost - kReinsSpurLeast) * k;
	s.effort = effort > 1.0f ? 1.0f : effort;
	s.cruise = s.effort * kReinsCruiseShare;
	s.fadePerSecond = (s.effort - s.cruise) / kReinsSpurFadeSeconds;
}

// The effort eased to its cruise; let go, kept for the coast's time and then eased to a stand.
inline void StepEffort(ReinsState& s, const ReinsSettings& settings, int held, float dt, ReinsVerdict& v) {
	if (held != 0) {
		s.coast = 0.0f;
		if (s.effort > s.cruise) {
			s.effort -= s.fadePerSecond * dt;
			s.effort = s.effort < s.cruise ? s.cruise : s.effort;
		}
		return;
	}
	s.coast += dt;
	const float most = Number(settings.coastSeconds) && settings.coastSeconds > 0.0f ? settings.coastSeconds : 0.0f;
	if (s.effort > 0.0f && s.coast >= most) {
		s.effort -= kReinsCoastEasePerSecond * dt;
		s.cruise = s.effort;
		if (!(s.effort > 0.0f)) {
			s.effort = s.cruise = 0.0f;
			v.stoppedNow = true;
		}
	}
}

// The gait and the game's pace factor for the effort.
inline ReinsGait GaitFor(ReinsGait was, float effort) {
	if (!(effort > 0.0f)) {
		return ReinsGait::Stand;
	}
	return effort > (was == ReinsGait::Gallop ? kReinsGallopBelow : kReinsWalkTop) ? ReinsGait::Gallop : ReinsGait::Walk;
}

inline float PaceFor(ReinsGait gait, float effort) {
	if (gait == ReinsGait::Gallop) {
		const float k = (effort - kReinsWalkTop) / (1.0f - kReinsWalkTop);
		return kReinsGallopPaceLeast + (1.0f - kReinsGallopPaceLeast) * (k < 0.0f ? 0.0f : (k > 1.0f ? 1.0f : k));
	}
	if (gait == ReinsGait::Walk) {
		const float k = effort / kReinsWalkTop;
		return kReinsWalkPaceLeast + (1.0f - kReinsWalkPaceLeast) * (k > 1.0f ? 1.0f : k);
	}
	return 1.0f;
}

// The turn for the reins' way to a side, metres: right positive.
inline void Steer(float way, ReinsVerdict& v) {
	const float size = way < 0.0f ? -way : way;
	if (size <= kReinsSteerDead) {
		return;
	}
	float share = (size - kReinsSteerDead) / (kReinsSteerTravel - kReinsSteerDead);
	share = share > 1.0f ? 1.0f : share;
	v.steer = way < 0.0f ? -share : share;
	v.right = way > 0.0f;
	v.left = !v.right;
	v.turnShare = kReinsLeastTurnShare + (1.0f - kReinsLeastTurnShare) * share;
}

}  // namespace reins_detail

// One frame of the reins. Off the horse, or with the setting off, everything
// is forgotten; a rein needs the grip closed anew in the saddle.
inline ReinsVerdict StepReins(ReinsState& s, const ReinsSettings& settings, const ReinsInput& in) {
	ReinsVerdict v;
	if (!settings.enabled || !in.riding) {
		reins_detail::Forget(s, in, v);
		return v;
	}
	v.gait = s.gait;
	if (!in.live) {
		// A menu: the reins and the gait wait, no key is given, no clock runs.
		for (int i = 0; i < 2; ++i) {
			s.hand[i].lastValid = false;
			v.holding = v.holding || s.hand[i].holding;
		}
		return v;
	}
	const float dt = in.dt > 0.0f && in.dt < 1.0f ? in.dt : 0.0f;
	const reins_detail::ReinsHands hands = reins_detail::StepHands(s, in, dt, v);
	v.holding = s.hand[0].holding || s.hand[1].holding;
	// The pull and the steering, of the hands on the reins and seen.
	float steerWay = 0.0f;
	if (hands.held == 2) {
		// Both to a side (their mean), or the right rein further back than the
		// left (the whole difference): to the right.
		steerWay = (hands.side[0] + hands.side[1]) * 0.5f + (hands.back[0] - hands.back[1]);
		v.pull = hands.pull[0] < hands.pull[1] ? hands.pull[0] : hands.pull[1];
	} else if (hands.held == 1) {
		const int i = hands.counted[0] ? 0 : 1;
		steerWay = hands.side[i];
		v.pull = hands.pull[i];
	}
	// Discount only the displacement already present when the spur lands.
	// Keep the neutral point so the next movement can brake immediately.
	const ReinsGait gaitWas = s.gait;
	if (hands.spur) {
		for (int i = 0; i < 2; ++i) {
			if (hands.pull[i] > 0.0f) {
				s.hand[i].given += hands.pull[i];
			}
		}
		s.pulling = s.pullRaw = s.pullFromStand = s.backing = false;
		s.pullDwell = s.pullSeconds = 0.0f;
		v.pull = 0.0f;
		v.spurNow = true;
		v.spurSpeed = hands.spurSpeed;
		reins_detail::Spur(s, hands.spurStrength);
	}
	// The pull: back past the dead zone, and counted once it has lasted (kReinsPullDwellSeconds).
	// A fast fall may be a spur. Defer a new brake until it ends, but never
	// split a continuous stop into a second pull that would start backing.
	const bool raw = hands.held > 0 && (s.pullRaw || !hands.falling) &&
	                 v.pull > (s.pullRaw ? kReinsPullEase : kReinsPullDead);
	s.pullDwell = raw ? (s.pullRaw ? s.pullDwell + dt : 0.0f) : 0.0f;
	s.pullRaw = raw;
	const float drawn = (v.pull - kReinsPullEase) / (kReinsPullTravel - kReinsPullEase);
	s.tension = raw ? (drawn > 1.0f ? 1.0f : drawn) : 0.0f;
	reins_detail::StepPull(s, raw && (s.pulling || s.pullDwell >= kReinsPullDwellSeconds), s.tension, dt, v);
	reins_detail::StepEffort(s, settings, hands.held, dt, v);
	s.gait = reins_detail::GaitFor(s.gait, s.effort);
	v.slowedNow = s.pulling && gaitWas == ReinsGait::Gallop && s.gait == ReinsGait::Walk;
	v.gait = s.gait;
	v.effort = s.effort;
	v.pace = reins_detail::PaceFor(s.gait, s.effort);
	// Feel the first contact during the dwell. Leave the gait-change pulses distinct.
	if (!raw || v.stoppedNow || v.slowedNow || (s.pulling && !s.pullFromStand && s.effort == 0.0f)) {
		s.pulseWait = 0.0f;
	} else if (s.pulseWait <= dt) {
		v.pulse = 0.12f + 0.58f * s.tension;
		s.pulseWait = kReinsPulseInterval;
	} else {
		s.pulseWait -= dt;
	}
	v.back = s.backing;
	v.forward = s.gait != ReinsGait::Stand && !s.backing;
	v.run = s.gait == ReinsGait::Gallop && v.forward;
	if (hands.held > 0) {
		reins_detail::Steer(steerWay, v);
	}
	return v;
}

// Whether the reins are ridden by: Full VR with its hands, the player in the
// world and on a horse. Live: no menu up and no fly camera, so the keys go out.
struct ReinsGate {
	bool fullVr = false;
	bool inWorld = false;
	bool riding = false;
	bool menuUp = false;
	bool flyCam = false;
};

inline bool ReinsRiding(const ReinsGate& g) { return g.fullVr && g.inWorld && g.riding; }
inline bool ReinsLive(const ReinsGate& g) { return ReinsRiding(g) && !g.menuUp && !g.flyCam; }

// A vector of the world (x east, y north, z up) in the horse's axes (x to its
// right, y ahead, z up), the horse's heading in radians clockwise from north.
inline NiPoint3 ReinsHorseAxes(const NiPoint3& world, float heading) {
	const float c = math::Cos(heading);
	const float sn = math::Sin(heading);
	return NiPoint3{world.x * c - world.y * sn, world.x * sn + world.y * c, world.z};
}

// The game's turn of the horse this frame (radians, as it hands it to the
// actor's turn-by), by the reins' share of it. A share that is no number
// leaves the game's own.
inline float HorseTurnDelta(float delta, float share) {
	if (!(share == share) || share >= 1.0f) {
		return delta;
	}
	return share <= 0.0f ? 0.0f : delta * share;
}

}  // namespace obvr::vr
