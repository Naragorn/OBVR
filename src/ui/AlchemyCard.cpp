#include "ui/AlchemyCard.h"

#include <windows.h>

#include <cstdio>
#include <cstring>

#include "camera/CameraHook.h"
#include "core/Log.h"
#include "platform/PluginPath.h"
#include "render/GameDevice.h"
#include "test/HandScriptRuntime.h"
#include "ui/AlchemyCardLogic.h"
#include "ui/AlchemyCardSource.h"
#include "vr/LaserGeometry.h"

namespace obvr::ui {
namespace {

using alchemy_card::CardInput;
using alchemy_card::CardOutput;
using alchemy_card::CardState;

// Everything the card keeps, made once: two views (the newest content and
// the one the overlay carries), so the old picture is never touched while it
// is up and a change costs one copy.
struct Card {
	CardState logic;
	AlchemyCardView pending;   // the newest content
	AlchemyCardView shown;     // what the overlay's picture was painted from
	UInt32 pendingRevision = 0;
	UInt32 shownRevision = 0;
	bool pendingValid = false;
	UInt32 viewRevision = 0;   // the bench view's revision the content was built from
	UInt32 benchRef = 0;
	SInt32 groundSteps = -1;
	float sinceBuild = 0.0f;   // a rebuild once a second: the player's skill can change
	bool warmed = false;       // the overlay's texture handed to the compositor once (CanvasOverlay::Warm)
	bool havePose = false;
	vr::openvr::HmdMatrix34 pose{};
	UInt32 lines = 24;         // the bounded log
	// The instrument (Debug.AlchemyCardTrace, the marks): per change and per frame.
	double buildMicroseconds = 0.0;
	double buildWorst = 0.0;
	double iconMicroseconds = 0.0;
	UInt32 builds = 0;
	double frameMicroseconds = 0.0;
	double frameWorst = 0.0;
	UInt32 frames = 0;
	double paintMicroseconds = 0.0;
	UInt32 paints = 0;
};

Card& TheCard() {
	static Card s_card;
	return s_card;
}

bool SameView(const AlchemyCardView& a, const AlchemyCardView& b) {
	if (a.lines != b.lines || a.poison != b.poison || a.nothing != b.nothing || a.groundSteps != b.groundSteps ||
	    std::strcmp(a.title, b.title) != 0 || std::strcmp(a.note, b.note) != 0) {
		return false;
	}
	for (UInt32 k = 0; k < a.lines; ++k) {
		if (std::strcmp(a.line[k], b.line[k]) != 0 || a.hasIcon[k] != b.hasIcon[k]) {
			return false;
		}
	}
	return true;
}

double MicrosecondsSince(const LARGE_INTEGER& from) {
	LARGE_INTEGER now;
	LARGE_INTEGER f;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&f);
	return static_cast<double>(now.QuadPart - from.QuadPart) * 1.0e6 / static_cast<double>(f.QuadPart);
}

// The newest content: built when the bench's content or the mortar changed,
// once a second while up, the ground bar when its twentieth moved.
void UpdateContent(Card& c, const game::AlchemyBenchView& v, float seconds) {
	c.sinceBuild += seconds > 0.0f ? seconds : 0.0f;
	const SInt32 ground = alchemy_card::GroundSteps(v.groundShare);
	const bool changed = v.revision != c.viewRevision || v.benchRef != c.benchRef;
	if (!v.up || v.count == 0 || (!changed && c.sinceBuild < 1.0f && ground == c.groundSteps)) {
		return;
	}
	static AlchemyCardView s_candidate;  // 25 KB, built in place on a change only
	s_candidate = c.pending;
	double predict = 0.0;
	double icons = 0.0;
	const bool built = alchemy_card::BuildCardView(v, s_candidate, predict, icons);
	c.viewRevision = v.revision;
	c.benchRef = v.benchRef;
	c.groundSteps = ground;
	c.sinceBuild = 0.0f;
	c.buildMicroseconds += predict;
	c.buildWorst = predict > c.buildWorst ? predict : c.buildWorst;
	c.iconMicroseconds += icons;
	++c.builds;
	c.pendingValid = built;
	if (built && (!SameView(s_candidate, c.pending) || c.pendingRevision == 0)) {
		c.pending = s_candidate;
		++c.pendingRevision;
		if (c.lines > 0) {
			--c.lines;
			OBVR_LOG("Alchemy card: %u ingredients in the bowl - \"%s\"%s, %u lines (content %u, %.0f us to predict, "
			         "%.0f us for the icons)",
			         v.count, c.pending.title, c.pending.poison ? " (poison)" : "", c.pending.lines, c.pendingRevision,
			         predict, icons);
		}
	}
}

bool PlaceCard(Card& c, const camera::hands::HandStep& step, const camera::hands::HandShared& shared,
               const game::AlchemyBenchView& v) {
	vr::openvr::HmdMatrix34 head{};
	if (v.up && shared.cyclopeanCameraValid && step.backend.GetRenderPoseMatrix(head)) {
		const NiPoint3 top = vr::WorldPointInTracking(head, shared.cyclopeanCamera.rot, shared.cyclopeanCamera.pos,
		                                              v.bowlTop, step.config.tracker.unitsPerMetre);
		c.pose = alchemy_card::CardPose(top, NiPoint3{head.m[0][3], head.m[1][3], head.m[2][3]});
		c.havePose = true;
	}
	return c.havePose;  // a frame without the head keeps the last place
}

void LogAtMark(Card& c, const CardOutput& out, const game::AlchemyBenchView& v) {
	CanvasOverlay& layer = AlchemyCardLayer();
	char name[96];
	char path[512];
	std::snprintf(name, sizeof(name), "OBVR-AlchemyCard-%s.bmp", test::HandScriptMarkName());
	const bool saved = layer.IsVisible() && platform::BuildGamePath(name, path, sizeof(path)) && layer.SaveBmp(path);
	OBVR_LOG("Alchemy card: (mark %s) %s, alpha %.2f, overlay %s, content %u shown %u, \"%s\" %u lines%s, bench %s "
	         "(%u in the bowl, view %u); per change %.1f us mean, %.1f worst, icons %.1f us mean (%u builds); "
	         "per frame %.2f us mean, %.1f worst (%u frames); paint %.0f us mean (%u)%s%s",
	         test::HandScriptMarkName(), alchemy_card::PhaseName(c.logic.phase), static_cast<double>(out.alpha),
	         layer.IsVisible() ? "up" : "down", c.pendingRevision, c.shownRevision, c.shown.title, c.shown.lines,
	         c.shown.nothing ? " (nothing)" : "", v.up ? "up" : "not up", v.count, v.revision,
	         c.builds ? c.buildMicroseconds / c.builds : 0.0, c.buildWorst, c.builds ? c.iconMicroseconds / c.builds : 0.0,
	         c.builds, c.frames ? c.frameMicroseconds / c.frames : 0.0, c.frameWorst, c.frames,
	         c.paints ? c.paintMicroseconds / c.paints : 0.0, c.paints, saved ? ", picture " : "", saved ? name : "");
}

}  // namespace

CanvasOverlay& AlchemyCardLayer() {
	static CanvasOverlay s_layer{"obvr.alchemycard", "OBVR Alchemy Card", kAlchemyCardWidth, kAlchemyCardHeight};
	return s_layer;
}

void StepAlchemyCard(const camera::hands::HandStep& step, const camera::hands::HandShared& shared,
                     const vr::HandModeFrame& frame) {
	LARGE_INTEGER start;
	QueryPerformanceCounter(&start);
	Card& c = TheCard();
	CanvasOverlay& layer = AlchemyCardLayer();
	// Warmed at the first world frame (the bench's step runs from there), so the
	// first hand-over's import (90-110 ms on Windows, render/OverlayWarmup.h)
	// never lands on the card's first showing; CameraHook's warm list is left as it is.
	if (!c.warmed && step.config.warmOverlays && step.active && frame.inWorld && !step.menuIsUp) {
		c.warmed = true;  // tried once; a failed warm-up leaves the first Show to hand it over
		const render::OverlayWarmResult r = layer.Warm(step.backend, render::GetGameDevice());
		OBVR_LOG("Alchemy card: the overlay's warm-up - %s", render::OverlayWarmResultName(r));
	}
	const game::AlchemyBenchView& v = alchemy_card::SourceView(step.dt);
	UpdateContent(c, v, step.dt);
	// Filling, grinding, and all ground with nothing shared ("nothing in common" stays); not
	// once the potion is made (the card fades as the bottle rises) or with an empty bowl.
	const bool benchWants = v.up && v.count > 0 &&
	                        (v.state == static_cast<UInt8>(game::AlchemyBenchViewState::Filled) ||
	                         v.state == static_cast<UInt8>(game::AlchemyBenchViewState::Grinding) ||
	                         v.state == static_cast<UInt8>(game::AlchemyBenchViewState::Ground));
	CardInput in;
	in.wanted = benchWants && c.pendingValid && step.active && frame.inWorld && frame.headValid;
	in.suspended = step.menuIsUp;
	in.contentRevision = c.pendingRevision;
	in.seconds = step.dt;
	const CardOutput out = alchemy_card::StepCard(c.logic, in);
	const bool placed = out.show && PlaceCard(c, step, shared, v);
	if (placed) {
		if (out.paintRevision != c.shownRevision && out.paintRevision == c.pendingRevision) {
			c.shown = c.pending;  // copied only when the overlay is to carry it, painted in Show below
		}
		const bool repaint = out.paintRevision != c.shownRevision;
		LARGE_INTEGER paintStart;
		QueryPerformanceCounter(&paintStart);
		layer.Show(step.backend, render::GetGameDevice(), c.pose, alchemy_card::kWidthMetres, out.alpha,
		           out.paintRevision, PaintAlchemyCardFor, &c.shown);
		c.shownRevision = out.paintRevision;
		if (repaint) {
			c.paintMicroseconds += MicrosecondsSince(paintStart);
			++c.paints;
		}
	} else {
		layer.Hide(step.backend);
	}
	if ((out.started || out.ended) && c.lines > 0) {
		--c.lines;
		OBVR_LOG("Alchemy card: %s - \"%s\"", out.started ? "appears" : "gone", c.shown.title);
	}
	const double took = MicrosecondsSince(start);
	c.frameMicroseconds += took;
	c.frameWorst = took > c.frameWorst ? took : c.frameWorst;
	++c.frames;
	if (step.config.alchemyCardTrace && (v.up || c.logic.phase != alchemy_card::Phase::Hidden)) {
		OBVR_LOG("Alchemy card trace: %s alpha %.3f shown %d content %u painted %u view %s %u rev %u menu %d %.1f us",
		         alchemy_card::PhaseName(c.logic.phase), static_cast<double>(out.alpha), layer.IsVisible() ? 1 : 0,
		         c.pendingRevision, c.shownRevision, v.up ? "up" : "down", v.count, v.revision, step.menuIsUp ? 1 : 0,
		         took);
	}
	if (step.scriptMarked) {
		LogAtMark(c, out, v);
	}
}

}  // namespace obvr::ui
