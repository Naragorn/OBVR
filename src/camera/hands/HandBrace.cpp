#include "camera/hands/HandBrace.h"

#include "core/Log.h"
#include "core/Rotation.h"
#include "game/BladeContact.h"
#include "game/BowHand.h"
#include "game/HandBodies.h"
#include "game/HandBraceLogic.h"
#include "game/HandGrip.h"
#include "game/MeleeHits.h"
#include "game/PlayerAim.h"
#include "test/HandScriptRuntime.h"

namespace obvr::camera::hands {
namespace {

// The rays start this far behind the palm (on the back of the hand's side,
// or behind the knuckles): a palm already a little in a surface - the
// controller pushed on into a table - would start its ray inside the surface,
// which Havok's rays do not see from within.
constexpr float kRayBackUnits = 3.0f;

// How far the fingertips reach past the palm's middle: half the palm and
// the middle finger's links (measured 2026-12-18: a hand pointed down was
// held by its fingertips about 11 units under the palm's middle).
constexpr float kFingerReachUnits = 10.0f;

const char* SideName(int side) { return side == 0 ? "weapon" : "other"; }

// A fixed surface the hand can brace on, met by one ray from `from` along
// unit `way` for `length`; its height is the nearer of the palm's middle and
// the fingertips' over its plane.
struct Found {
	bool hit = false;
	UInt8 what = 0;  // 0 nothing, 1 a surface to brace on, 2 something else
	NiPoint3 point{0.0f, 0.0f, 0.0f};
	NiPoint3 normal{0.0f, 0.0f, 1.0f};
	float height = 0.0f;
	UInt32 layer = 0;
};

Found CastFor(game::HavokBladeWorld& world, const NiPoint3& from, const NiPoint3& way, float length,
              const NiPoint3& palm, const NiPoint3& tips) {
	Found out;
	const game::BladeRayHit hit = world.Cast(from, from + way * length);
	if (!hit.hit) {
		return out;
	}
	out.what = 2;
	const NiPoint3 n = game::Unit3(hit.normal, NiPoint3{0.0f, 0.0f, 1.0f});
	out.height = game::Dot3(palm - hit.point, n);
	// Not on people: a living one's bones are keyframed (BIPED layer) and read as fixed, like a wall.
	if (hit.kind != game::ContactKind::Fixed || hit.layer == game::kContactLayerBiped) {
		return out;
	}
	out.what = 1;
	const float palmHeight = game::Dot3(palm - hit.point, n);
	const float tipHeight = game::Dot3(tips - hit.point, n);
	out.hit = true;
	out.point = hit.point;
	out.normal = n;
	out.height = palmHeight < tipHeight ? palmHeight : tipHeight;
	out.layer = hit.layer;
	return out;
}

// Whether this hand may brace now, and why not, for the log.
const char* WhyNot(const Config& config, bool inPlace, bool cameraValid, bool handValid, bool weaponHand,
                   bool fist, bool bowDrawn, bool tabletOpen) {
	if (!config.hands.brace.enabled) {
		return "the setting is off";
	}
	if (!inPlace || !cameraValid || !handValid) {
		return "not in the world";
	}
	if (fist) {
		return "a fist";
	}
	if (bowDrawn) {
		return "a bow drawn";
	}
	if (tabletOpen) {
		return "the tablet open";
	}
	if (!game::FingersFollowController(weaponHand)) {
		return "the hand holds something";
	}
	return nullptr;
}

// The edge along the fingers from the braced pose, and the slab the fingers
// close on.
game::HeldShapeInHand SlabFor(game::HavokBladeWorld& world, HandBraceSide& s, const NiPoint3& palm,
                              const NiPoint3& forward, UInt32& rays) {
	s.alignDeg = -1.0f;  // none met this frame, for the log
	const NiPoint3 onSurface = palm - s.normal * game::Dot3(palm - s.point, s.normal);
	NiPoint3 along;
	if (!game::FingersAlongSurface(forward, s.normal, along)) {
		along = game::Unit3(game::Cross3(s.normal, NiPoint3{0.0f, 0.0f, 1.0f}),
		                    game::Unit3(game::Cross3(s.normal, NiPoint3{1.0f, 0.0f, 0.0f}), NiPoint3{1.0f, 0.0f, 0.0f}));
		s.edgeUnits = -1.0f;
		return game::SlabInWorld(onSurface, s.normal, along, -1.0f);
	}
	bool met[game::kEdgeProbes] = {};
	for (int i = 0; i < game::kEdgeProbes; ++i) {
		const NiPoint3 q = onSurface + along * game::kEdgeProbeAt[i];
		const game::BladeRayHit hit =
			world.Cast(q + s.normal * game::kEdgeProbeAbove, q - s.normal * game::kEdgeProbeBelow);
		++rays;
		met[i] = game::ProbeMetSurface(hit.hit, hit.kind == game::ContactKind::Fixed, hit.point, onSurface, s.normal);
		if (!met[i]) {
			break;
		}
	}
	s.edgeUnits = game::EdgeDistance(met);
	return game::SlabInWorld(onSurface, s.normal, along, s.edgeUnits);
}

// The surface braced on, asked for again beside the palm, when it holds over
// what the rays met (game::KeepsSurface).
bool KeptSurface(game::HavokBladeWorld& world, const HandBraceSide& s, const NiPoint3& palm, const Found* met,
                 Found& out, UInt32& rays) {
	const float height = game::Dot3(palm - s.point, s.normal);
	const NiPoint3 at = palm - s.normal * height;
	const game::BladeRayHit hit = world.Cast(at + s.normal * game::kEdgeProbeAbove, at - s.normal * game::kEdgeProbeBelow);
	++rays;
	const bool there = hit.layer != game::kContactLayerBiped &&
	                   game::ProbeMetSurface(hit.hit, hit.kind == game::ContactKind::Fixed, hit.point, at, s.normal);
	if (!game::KeepsSurface(height, there, met != nullptr, met != nullptr ? game::Dot3(met->normal, s.normal) : 0.0f)) {
		return false;
	}
	out.hit = true;
	out.point = hit.point;
	out.normal = s.normal;
	out.height = game::Dot3(palm - hit.point, s.normal);
	out.layer = s.layer;
	return true;
}

// The nearest surface the hand can brace on, by four rays from the palm's
// middle - the way the palm faces, the way its back does, the way the fingers
// point and straight down - or the one it braces on while the palm is in it; kept in `s`. The
// weight the hand wants, 0 when none.
float SeekSurface(game::HavokBladeWorld& world, HandBraceSide& s, const NiPoint3& palm, const NiPoint3& facing,
                  const NiPoint3& forward, UInt32& rays) {
	const NiPoint3 tips = palm + forward * kFingerReachUnits;
	const float reach = game::kBraceReachUnits + game::kPalmRestUnits;
	const Found byPalm =
		CastFor(world, palm - facing * kRayBackUnits, facing, reach + kRayBackUnits, palm, tips);
	// Behind the hand too: its back goes onto a surface it faces (game::SideFacing).
	const Found byBack =
		CastFor(world, palm + facing * kRayBackUnits, facing * -1.0f, reach + kRayBackUnits, palm, tips);
	const Found byTips = CastFor(world, palm - forward * kRayBackUnits, forward,
	                             reach + kFingerReachUnits + kRayBackUnits, palm, tips);
	// And straight down: the palm's own way is read from the drawn fingers and may lean (a
	// table under a palm leaning back was met only a centimetre off it, 2026-12-18).
	const NiPoint3 down{0.0f, 0.0f, -1.0f};
	const Found byDown =
		CastFor(world, palm - down * kRayBackUnits, down, reach + kRayBackUnits, palm, tips);
	rays += 4;
	s.palmRay = byPalm.what;
	s.tipsRay = byTips.what;
	s.palmRayHeight = byPalm.height;
	s.tipsRayHeight = byTips.height;
	const Found* best = nullptr;
	for (const Found* f : {&byPalm, &byBack, &byTips, &byDown}) {
		best = f->hit && (best == nullptr || f->height < best->height) ? f : best;
	}
	// The palm at or in the surface it braced on (a controller pushed on into a floor): Havok's rays do
	// not see it from within, so the kept one holds while a probe from above still meets it there.
	Found kept;
	if (s.surface && KeptSurface(world, s, palm, best, kept, rays)) {
		best = &kept;
	}
	if (best != nullptr) {
		// A surface met: kept, its normal eased so one ray's jitter does not shake the hand.
		s.normal = s.surface ? game::Unit3(s.normal * 0.7f + best->normal * 0.3f, best->normal) : best->normal;
		s.point = best->point;
		s.height = best->height;
		s.layer = best->layer;
		s.surface = true;
		// Only as far as the controller already turns the hand onto it (game::AlignShare).
		const float align = game::AlignAngle(facing, best->normal);
		s.alignDeg = align * 57.29578f;
		return game::BraceTargetWeight(true, best->height - game::kPalmRestUnits) * game::AlignShare(align);
	}
	return 0.0f;
}

// The drawn palm's way against the surface's normal (game::PalmNormalWorld, the bone as last drawn):
// the check, for the mark's line, that the hand seen faces as the brace meant.
float DrawnFacing(bool weaponHand, const NiPoint3& normal) {
	NiPoint3 palm;
	return game::PalmNormalWorld(weaponHand, palm) ? game::Dot3(palm, normal) : 0.0f;
}

void Say(HandBraceState& state, int side, const HandBraceSide& s) {
	if (state.lines == 0) {
		return;
	}
	--state.lines;
	if (s.bracing) {
		OBVR_LOG("Hands: the %s hand braces its %s on a surface (layer %u, facing %.2f %.2f %.2f, %.1f units off)%s%.1f",
		         SideName(side), s.side == game::BraceSide::Palm ? "palm" : "back", s.layer, static_cast<double>(s.normal.x), static_cast<double>(s.normal.y),
		         static_cast<double>(s.normal.z), static_cast<double>(s.height),
		         s.edgeUnits > 0.0f ? " - an edge along the fingers at " : " - no edge within ",
		         static_cast<double>(s.edgeUnits > 0.0f ? s.edgeUnits : game::kEdgeProbeAt[game::kEdgeProbes - 1]));
	} else {
		OBVR_LOG("Hands: the %s hand lets go of the surface", SideName(side));
	}
}

}  // namespace

void StepHandBrace(HandBraceState& state, const Config& config, bool inPlace, const NiTransform& camera,
                   bool cameraValid, vr::HandModeResult& hand, float dtSeconds, bool rightFist, bool leftFist) {
	SInt32 weaponType = -1;
	const bool drawn = game::ReadPlayerWeaponState() == game::WeaponState::Drawn;
	const bool bowDrawn = drawn && game::MeleeInHand(&weaponType) == false && game::IsBowType(weaponType);
	game::HavokBladeWorld world;
	state.rays = 0;
	const NiMatrix33& camRot = camera.rot;
	const NiPoint3& camPos = camera.pos;
	const bool marked = test::HandScriptMarkedThisFrame();
	for (int side = 0; side < 2; ++side) {
		const bool weaponHand = side == 0;
		HandBraceSide& s = state.side[side];
		s.palmRay = 0;
		s.tipsRay = 0;
		NiMatrix33& handRot = weaponHand ? hand.weaponHandRotation : hand.offHandRotation;
		NiPoint3& handOffset = weaponHand ? hand.weaponHandOffsetUnits : hand.offHandOffsetUnits;
		const bool handValid = weaponHand ? hand.rightHandValid : hand.leftHandValid;
		const char* why = WhyNot(config, inPlace, cameraValid, handValid, weaponHand, weaponHand ? rightFist : leftFist,
		                         bowDrawn, hand.menuOnTablet);
		NiPoint3 palmLocal;
		NiPoint3 palmNormalLocal;
		if (why == nullptr && !game::HandPalmInController(weaponHand, palmLocal, palmNormalLocal)) {
			why = "the palm not read";
		}
		const NiMatrix33 rotW = camRot * handRot;
		const NiPoint3 posW = camPos + camRot * handOffset;
		float target = 0.0f;
		if (why == nullptr) {
			const NiPoint3 facing = game::Unit3(rotW * palmNormalLocal, NiPoint3{0.0f, 0.0f, -1.0f});
			const NiPoint3 forward = game::Unit3(rotW * NiPoint3{0.0f, 1.0f, 0.0f}, NiPoint3{0.0f, 1.0f, 0.0f});
			target = SeekSurface(world, s, posW + rotW * palmLocal, facing, forward, state.rays);
		}
		// The side onto the surface is chosen as the brace begins and kept until it has let go: a hand
		// turning through edge-on while it rests does not flip.
		if (s.weight <= 0.0f && s.surface && why == nullptr) {
			s.side = game::SideFacing(game::Unit3(rotW * palmNormalLocal, NiPoint3{0.0f, 0.0f, -1.0f}), s.normal);
		}
		s.weight = game::StepBraceWeight(s.weight, target, dtSeconds);
		if (s.weight <= 0.0f) {
			s.surface = false;
		}
		const bool on = why == nullptr && s.surface && s.weight > 0.0f;
		if (on) {
			const game::BracePose braced = game::BracedPose(rotW, posW, palmLocal, palmNormalLocal, s.point,
			                                                s.normal, s.weight, s.side);
			const NiMatrix33 back = InverseRotation(camRot);
			handRot = back * braced.rot;
			handOffset = back * (braced.pos - camPos);
			const NiPoint3 palm = braced.pos + braced.rot * palmLocal;
			const NiPoint3 forward = braced.rot * NiPoint3{0.0f, 1.0f, 0.0f};
			s.facing = game::Dot3(game::Unit3(braced.rot * palmNormalLocal, NiPoint3{0.0f, 0.0f, 0.0f}), s.normal);
			// The fingers close on the surface only with the palm on it.
			if (s.side == game::BraceSide::Palm) {
				game::SetBraceSlab(weaponHand, true, SlabFor(world, s, palm, forward, state.rays), s.weight);
			} else {
				game::SetBraceSlab(weaponHand, false, game::HeldShapeInHand{}, 0.0f);
			}
		} else {
			game::SetBraceSlab(weaponHand, false, game::HeldShapeInHand{}, 0.0f);
		}
		const bool bracing = on && s.weight >= 0.5f;
		if (bracing != s.bracing) {
			s.bracing = bracing;
			Say(state, side, s);
		}
		if (marked) {
			OBVR_LOG("Brace: at the mark %s - the %s hand %s, weight %.2f, %.1f units off, the edge %.1f, %u rays; "
			         "the palm's ray %u (%.1f), the fingers' %u (%.1f); the surface at %.1f %.1f %.1f, the %s on it, the palm's "
			         "way against it %.2f (drawn %.2f), the controller %.0f degrees off it",
			         test::HandScriptMarkName(), SideName(side), why != nullptr ? why : (on ? "braces" : "free"),
			         static_cast<double>(s.weight), static_cast<double>(s.height), static_cast<double>(s.edgeUnits),
			         state.rays, s.palmRay, static_cast<double>(s.palmRayHeight), s.tipsRay,
			         static_cast<double>(s.tipsRayHeight), static_cast<double>(s.point.x), static_cast<double>(s.point.y),
			         static_cast<double>(s.point.z), s.side == game::BraceSide::Palm ? "palm" : "back of the hand",
			         static_cast<double>(s.facing), static_cast<double>(DrawnFacing(weaponHand, s.normal)),
			         static_cast<double>(s.alignDeg));
		}
	}
}

}  // namespace obvr::camera::hands
