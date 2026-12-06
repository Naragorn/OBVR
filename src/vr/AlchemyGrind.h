#pragma once

// The grinding gesture at the alchemy bench (docs/alchemy-bench-spec.md, "The
// grinding gesture"): the pestle's tip - or, at a bowl without a pestle, the
// closed hand - worked round inside the bowl near its floor. Its path counts,
// round, back and forth or pounding (an up-and-down move counts half), each
// strokeMetres of it one stroke.
//
// Everything is in the bowl's own frame, metres: the origin the middle of the
// rim, z the bowl's up. The caller turns the tip into that frame (the bowl may
// be carried in the off hand: the stroke is measured against the bowl, so a
// bowl and a pestle moved together grind nothing).
//
// Robust against what tracking does (no-flicker rule, global CLAUDE.md):
// - jitter: a move counts only once the tip has gone deadbandMetres from where
//   the last counted move ended, so a still hand's noise never adds up;
// - a frame without tracking: the next frame starts a new anchor, the gap's
//   move is not counted at all (never a jump);
// - frame time: the path a frame may add is capped by maxSpeed times the time
//   since the last counted move, so 30 and 90 frames a second grind alike and
//   a flick does not grind faster than the cap.
//
// The numbers are the rival mod's or guesses (spec: "G"), to be tried in the
// headset; named here, not settings, until they are. Pure, covered by
// alchemy_grind_test.

#include "core/MathFns.h"
#include "core/Types.h"
#include "game/NiMath.h"

namespace obvr::vr {

struct GrindSettings {
	// The bowl, from the vanilla mortar's mesh (spec Probe 1, D): its floor
	// 10.5 cm under the rim, its inner radius 5.7 cm.
	float floorMetres = -0.105f;
	float innerRadiusMetres = 0.057f;
	// The tip counts within this much over the floor (the rival's 2.5 cm, G),
	// and this far under it (tracked hands go through a solid floor), and
	// this much outside the inner wall.
	float bandMetres = 0.025f;
	float belowMetres = 0.10f;
	float wallSlackMetres = 0.02f;
	// A stroke: about one turn round the bowl at two thirds of its radius (D).
	float strokeMetres = 0.09f;
	float maxSpeed = 0.8f;          // metres a second that count (the rival's, G)
	float deadbandMetres = 0.005f;  // a move shorter than this is jitter
	float verticalWeight = 0.5f;    // an up-and-down move counts half
	float grindingHoldSeconds = 0.15f;  // "grinding" stays this long after a counted move
};

struct GrindState {
	bool anchored = false;
	NiPoint3 anchor = {0.0f, 0.0f, 0.0f};
	float sinceAnchor = 0.0f;  // seconds since the anchor was set
	float path = 0.0f;         // metres towards the next stroke
	float sinceMove = 1e6f;    // seconds since the last counted move
	float lastSpeed = 0.0f;    // metres a second of the last counted move
};

struct GrindInput {
	bool tool = false;      // the pestle held, or a closed hand in a bowl without one
	bool tipValid = false;  // the tip's place is known this frame
	NiPoint3 tip = {0.0f, 0.0f, 0.0f};
	float dt = 0.0f;
};

struct GrindVerdict {
	bool inBowl = false;    // the tip is where grinding counts
	bool grinding = false;  // a counted move within grindingHoldSeconds
	UInt32 strokes = 0;     // strokes completed this frame
	float speed = 0.0f;     // metres a second of the last counted move (for the buzz)
};

inline bool TipInGrindBand(const NiPoint3& tip, const GrindSettings& s) {
	const float radial = math::Sqrt(tip.x * tip.x + tip.y * tip.y);
	return tip.z <= s.floorMetres + s.bandMetres && tip.z >= s.floorMetres - s.belowMetres &&
	       radial <= s.innerRadiusMetres + s.wallSlackMetres;
}

inline GrindVerdict StepGrind(GrindState& g, const GrindInput& in, const GrindSettings& s) {
	GrindVerdict v;
	const float dt = in.dt == in.dt && in.dt > 0.0f ? in.dt : 0.0f;
	g.sinceMove += dt;
	v.inBowl = in.tool && in.tipValid && TipInGrindBand(in.tip, s);
	if (!v.inBowl) {
		g.anchored = false;
		g.sinceAnchor = 0.0f;
	} else if (!g.anchored) {
		g.anchored = true;
		g.anchor = in.tip;
		g.sinceAnchor = 0.0f;
	} else {
		g.sinceAnchor += dt;
		const NiPoint3 d = in.tip - g.anchor;
		const float dz = d.z * s.verticalWeight;
		const float moved = math::Sqrt(d.x * d.x + d.y * d.y + dz * dz);
		if (moved >= s.deadbandMetres) {
			const float cap = s.maxSpeed * g.sinceAnchor;
			const float counted = moved < cap ? moved : cap;
			g.path += counted;
			g.lastSpeed = g.sinceAnchor > 0.0f ? counted / g.sinceAnchor : 0.0f;
			g.anchor = in.tip;
			g.sinceAnchor = 0.0f;
			g.sinceMove = 0.0f;
		}
	}
	while (s.strokeMetres > 0.0f && g.path >= s.strokeMetres) {
		g.path -= s.strokeMetres;
		++v.strokes;
	}
	v.grinding = v.inBowl && g.sinceMove <= s.grindingHoldSeconds;
	v.speed = v.grinding ? g.lastSpeed : 0.0f;
	return v;
}

// The closed hand lifted out of the bowl (the take back out): a hand that
// closed inside the bowl's mouth and left it upward having ground less than
// half a stroke takes the top ingredient with it.
struct LiftState {
	bool closedInBowl = false;
	float pathAtClose = 0.0f;
	UInt32 strokesSince = 0;
};

struct LiftInput {
	bool closed = false;       // the hand's grip is closed
	bool closedNow = false;    // it closed this frame
	bool handValid = false;
	NiPoint3 hand = {0.0f, 0.0f, 0.0f};  // the hand in the bowl's frame, metres
	UInt32 strokes = 0;        // strokes this hand ground this frame
	float pathNow = 0.0f;      // the grind's path towards the next stroke now
};

struct LiftSettings {
	float mouthSlackMetres = 0.03f;  // outside the rim that still counts as in the mouth
	float aboveMetres = 0.06f;       // over the rim: lifted out
	float belowRimMetres = 0.0f;     // the hand closes at or under the rim
};

inline bool HandInMouth(const NiPoint3& hand, float innerRadius, const LiftSettings& s) {
	const float radial = math::Sqrt(hand.x * hand.x + hand.y * hand.y);
	return radial <= innerRadius + s.mouthSlackMetres && hand.z <= s.belowRimMetres;
}

// True on the frame the closed hand leaves the bowl upward, not having ground.
inline bool StepLift(LiftState& l, const LiftInput& in, float innerRadius, const GrindSettings& grind,
                     const LiftSettings& s) {
	if (!in.closed || !in.handValid) {
		l.closedInBowl = false;
		return false;
	}
	if (in.closedNow) {
		l.closedInBowl = HandInMouth(in.hand, innerRadius, s);
		l.pathAtClose = in.pathNow;
		l.strokesSince = 0;
		return false;
	}
	if (!l.closedInBowl) {
		return false;
	}
	l.strokesSince += in.strokes;
	if (in.hand.z < s.aboveMetres) {
		return false;
	}
	l.closedInBowl = false;
	const float ground = static_cast<float>(l.strokesSince) * grind.strokeMetres + in.pathNow - l.pathAtClose;
	return ground < 0.5f * grind.strokeMetres;
}

// A hand near the mortar stands out of the world: its Havok body and its ray
// push leave the bench's mortar alone (camera/hands/WorldPush.cpp, as for a
// dropped weapon). The hand working in the bowl shoved the mortar 2.5 to 21 cm
// from under itself, and the bottle's hand then took the mortar
// (alchemy-bench-grind 20261203-204354-slot2, alchemy-bench-drop
// -202357-slot3). Measured from the mortar's middle, in the bowl's frame
// (metres from the rim's centre, z up): out within `enterMetres`, back in only
// past `leaveMetres` - where the body (0.19 m from the grip, any way it
// points) cannot touch the apprentice mortar (0.105 m from its middle to its
// rim's edge), so it never comes back inside the mortar's shape.
struct KeepOutSettings {
	float enterMetres = 0.30f;
	float leaveMetres = 0.36f;
	float middleBelowRimMetres = 0.06f;
};

inline bool StepKeepOut(bool wasOut, const NiPoint3& handInBowl, const KeepOutSettings& s) {
	const NiPoint3 d{handInBowl.x, handInBowl.y, handInBowl.z + s.middleBelowRimMetres};
	const float limit = wasOut ? s.leaveMetres : s.enterMetres;
	return d.x * d.x + d.y * d.y + d.z * d.z < limit * limit;
}

}  // namespace obvr::vr
