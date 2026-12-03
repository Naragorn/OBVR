#include "game/BodyStep.h"

#include "core/Log.h"
#include "game/ActorBuildLogic.h"

namespace obvr::game {

namespace {

// A jump's feet, said at the landing (24 a session): how long they went with
// the body and where they were set down against the animation's place - the
// headset's check of BodyStepLogic.h's carry ("die beine flackern frameweise
// wenn ich auf der stelle springe", Nadi, 2026-11-28).
void SayJumpFeet(const FeetPlantState& s, const FeetPlantInput& in) {
	static bool s_wasAirborne = false;
	static UInt32 s_frames = 0;
	static float s_rootFrom = 0.0f;
	static float s_rootMost = 0.0f;
	static UInt32 s_linesLeft = 24;
	if (in.airborne) {
		if (!s_wasAirborne) {
			s_frames = 0;
			s_rootFrom = in.root.z;
			s_rootMost = in.root.z;
		}
		++s_frames;
		s_rootMost = in.root.z > s_rootMost ? in.root.z : s_rootMost;
	} else if (s_wasAirborne && s_linesLeft > 0) {
		--s_linesLeft;
		const FootPlant& f = s.foot[0];
		OBVR_LOG("Body IK: a jump - the planted feet went with the body for %u frames (its root up to %.1f units over "
		         "the take-off%s); the right foot set down %.1f units across and %.1f up from the animation's place",
		         s_frames, static_cast<double>(s_rootMost - s_rootFrom), in.rootValid ? "" : ", the root not read",
		         static_cast<double>(f.valid ? FootPlantAcross(f.at, in.wanted[0]) : 0.0f),
		         static_cast<double>(f.valid ? f.at.z - in.wanted[0].z : 0.0f));
	}
	s_wasAirborne = in.airborne;
}

}  // namespace

const FeetPlantVerdict& SayFootSteps(const FeetPlantVerdict& v, const FeetPlantState& s, const FeetPlantInput& in) {
	static UInt32 s_stepsSaid = 0;
	for (int side = 0; side < 2; ++side) {
		if (!v.began[side] || s_stepsSaid >= 60) {
			continue;
		}
		++s_stepsSaid;
		const float turned = math::WrapAngle(in.bodyYaw - s.foot[side].yaw) * math::kRadiansToDegrees;
		OBVR_LOG("Body IK: the %s foot steps after the body - %.1f units off where it stood, the body turned %.0f "
		         "degrees since",
		         side == 0 ? "right" : "left", static_cast<double>(FootPlantAcross(s.foot[side].at, in.wanted[side])),
		         static_cast<double>(turned));
	}
	SayJumpFeet(s, in);
	return v;
}

NiMatrix33 KickedFoot(const NiMatrix33& calfBefore, const NiMatrix33& footBefore, const NiMatrix33& calfNow) {
	static UInt32 s_linesLeft = 6;
	static int s_said = -1;  // the verdict last said: -1 none yet, 0 changed, 1 kept
	const NiMatrix33 foot = FootWithShin(calfBefore, footBefore, calfNow);
	const float shin = Determinant(calfNow);
	const float turned = Determinant(foot);
	const int kept = KeepsBuild(shin, turned) ? 1 : 0;
	if (kept != s_said && s_linesLeft > 0) {
		--s_linesLeft;
		s_said = kept;
		OBVR_LOG("Body IK: the kicking foot turned with its shin - %s: its world matrix of determinant %.4f, the "
		         "shin's %.4f (the foot's before the turn %.4f, the race's build)",
		         kept != 0 ? "the shin's size" : "NOT THE SHIN'S SIZE", static_cast<double>(turned),
		         static_cast<double>(shin), static_cast<double>(Determinant(footBefore)));
	}
	return foot;
}

}  // namespace obvr::game
