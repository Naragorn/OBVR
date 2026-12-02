// tools/hand-scripts/tablet-mirror-camera.txt played through the hand mode:
// the scenario's own file read by the game's parser, its hands made as the
// runtime makes them (test/HandScriptPose.h, the tip put on the page by
// test/HandScriptPage.h from the face the hand mode placed the frame before),
// and every frame given to vr::HandMode::Update - at the stand-in headset's
// 72 Hz, at 90, and at a slow game's 45, 30 and 15. What the game adds - the menus opened by the B, the world render,
// the photo's file - is not here; what the script's hands do to the Mirror
// tab is: the tab chosen, each tap's and each A's photo, the swipes' turns,
// nothing clicked or dropped underneath.

#include <cmath>
#include <cstdio>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "test/HandScript.h"
#include "test/HandScriptPage.h"
#include "test/HandScriptPose.h"
#include "vr/HandMode.h"
#include "vr/MirrorCameraLogic.h"
#include "vr/TabletTabStrip.h"
#include "vr/TabletTabs.h"

using namespace obvr;
using namespace obvr::test;
using namespace obvr::vr;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// The scenario's settings: its `ini` lines over the game's defaults.
HandSettings ScenarioSettings() {
	HandSettings s;
	s.enabled = true;
	s.tablet.enabled = true;
	s.tablet.held.leanDegrees = s.tablet.held.rollDegrees = s.tablet.held.acrossCm = s.tablet.held.outCm = 0.0f;
	s.tablet.drawnFinger = false;
	s.tablet.unroll = TabletUnroll::Vertical;
	s.pokeTipForward = 0.08f;
	return s;
}

// In the world with the inventory up on the tablet: a page of the menus' own
// shape (745 by 792) in a 1600 x 1200 layer, three tabs over it (page,
// figure, mirror - [Tablet] Figure=tab), the head 1.6 m up looking ahead.
HandModeFrame InventoryUp() {
	HandModeFrame f;
	f.dtSeconds = 1.0f / 72.0f;
	f.headValid = true;
	f.headPosition = NiPoint3{0.0f, 1.6f, 0.0f};
	f.menuMode = true;
	f.inWorld = true;
	f.inventoryOpen = true;
	f.layerPixelsWidth = 1600.0f;
	f.layerPixelsHeight = 1200.0f;
	f.cursorValid = true;
	f.cursorX = 800.0f;
	f.cursorY = 600.0f;
	f.tablet.up = true;
	f.tablet.paper = UiRect{400.0f, 250.0f, 1145.0f, 1042.0f, true};
	f.tablet.crop = f.tablet.paper;
	SetTabs(f.tablet, TabsFor(TabsWanted{true, true, true, true}));
	f.menuQuad.valid = true;
	f.menuQuad.centre = NiPoint3{0.0f, 1.6f, -2.0f};
	f.menuQuad.width = 1.6f;
	f.menuQuad.height = 1.2f;
	return f;
}

// What the hands did between two marks.
struct Stretch {
	std::string endsAt;  // the mark that ends it
	int shots = 0;
	int flips = 0;
	int clicks = 0;      // the game's click sent with the mirror up
	int drops = 0;       // the inventory's drop said with the mirror up
	int scrolls = 0;
	float shotGapLeast = 1e9f;  // seconds between two photos in it
	TabletTab tab = TabletTab::Page;        // as it ends
	MirrorLens lens = MirrorLens::Selfie;   // as it ends
};

std::string ReadScenario() {
	std::ifstream in(std::string(OBVR_REPO_DIR) + "/tools/hand-scripts/tablet-mirror-camera.txt", std::ios::binary);
	std::stringstream read;
	read << in.rdbuf();
	// Without the carriage returns a Windows checkout puts at the lines' ends.
	std::string text;
	for (const char c : read.str()) {
		if (c != '\r') {
			text += c;
		}
	}
	return text;
}

// The whole script, a frame at a time, as the game walks it.
std::vector<Stretch> Play(const HandScript& script, float framesASecond, bool& pageLost) {
	const HandSettings s = ScenarioSettings();
	HandModeFrame f = InventoryUp();
	f.dtSeconds = 1.0f / framesASecond;
	HandMode mode;
	HandScriptRun run;
	HandScriptEvents events;
	std::vector<Stretch> stretches;
	Stretch now;
	MirrorLens lens = MirrorLens::Selfie;
	UInt32 lostFrames = 0;
	float sinceShot = 1e9f;
	pageLost = false;
	for (int frame = 0; frame < 90 * 600 && !run.finished; ++frame) {
		StepHandScript(script, run, f.dtSeconds, events);
		f.left = ScriptedHandPose(run.pose.left, f.head, f.headPosition);
		f.right = ScriptedHandPose(run.pose.right, f.head, f.headPosition);
		PutTipOnPage(f.right, run.pose.right, run.page);
		PutTipOnPage(f.left, run.pose.left, run.page);
		pageLost = StepScriptPageLost(lostFrames, run.pose.right.onPage || run.pose.left.onPage, run.page.valid) || pageLost;
		const HandModeResult r = mode.Update(f, s);
		run.page = ScriptPageFor(r, f, s);
		const bool mirrorUp = r.tabletTab == TabletTab::Mirror;
		sinceShot += f.dtSeconds;
		if (r.tabletTouch.mirror == MirrorGesture::Shot) {
			++now.shots;
			now.shotGapLeast = sinceShot < now.shotGapLeast ? sinceShot : now.shotGapLeast;
			sinceShot = 0.0f;
		}
		now.flips += r.tabletTouch.mirror == MirrorGesture::Flip ? 1 : 0;
		lens = StepMirrorLens(lens, r.tabletTouch.mirror);
		now.clicks += mirrorUp && r.controls.menuClick ? 1 : 0;
		now.drops += mirrorUp && r.dropGate != DropGate::None ? 1 : 0;
		now.scrolls += mirrorUp && r.menuScroll != 0 ? 1 : 0;
		now.tab = r.tabletTab;
		now.lens = lens;
		for (const ScriptStep* said : events.said) {
			if (said->op == ScriptOp::Mark) {
				now.endsAt = said->text;
				stretches.push_back(now);
				now = Stretch{};
			}
		}
	}
	return stretches;
}

const Stretch* Find(const std::vector<Stretch>& stretches, const char* mark) {
	for (const Stretch& s : stretches) {
		if (s.endsAt == mark) {
			return &s;
		}
	}
	return nullptr;
}

// One stretch against what the scenario's comment says of it.
void CheckStretch(const std::vector<Stretch>& stretches, const char* mark, int shots, int flips, TabletTab tab,
                  MirrorLens lens) {
	const Stretch* s = Find(stretches, mark);
	char what[160];
	std::snprintf(what, sizeof(what), "up to \"%s\": %d photo(s), %d turn(s), the %s tab, the %s", mark, shots, flips,
	              TabletTabName(tab), MirrorLensName(lens));
	Check(s != nullptr && s->shots == shots && s->flips == flips && s->tab == tab && s->lens == lens, what);
	if (s != nullptr && !(s->shots == shots && s->flips == flips && s->tab == tab && s->lens == lens)) {
		std::printf("        played: %d photo(s), %d turn(s), the %s tab, the %s\n", s->shots, s->flips,
		            TabletTabName(s->tab), MirrorLensName(s->lens));
	}
	std::snprintf(what, sizeof(what), "up to \"%s\": nothing clicked, dropped or scrolled under the mirror", mark);
	Check(s != nullptr && s->clicks == 0 && s->drops == 0 && s->scrolls == 0, what);
}

// The whole scenario at one frame rate, against what its comments say.
void CheckPlay(const HandScript& script, const std::string& text, float framesASecond) {
	std::printf(" at %.0f frames a second\n", static_cast<double>(framesASecond));
	bool pageLost = false;
	const std::vector<Stretch> stretches = Play(script, framesASecond, pageLost);
	Check(stretches.size() == 10, "its ten marks reached");
	Check(!pageLost, "the page there whenever a hand is sent to it (no WARNING)");
	CheckStretch(stretches, "open", 0, 0, TabletTab::Page, MirrorLens::Selfie);
	CheckStretch(stretches, "mirror-shown", 0, 0, TabletTab::Mirror, MirrorLens::Selfie);
	CheckStretch(stretches, "selfie-photo", 1, 0, TabletTab::Mirror, MirrorLens::Selfie);
	CheckStretch(stretches, "selfie-photo-a", 1, 0, TabletTab::Mirror, MirrorLens::Selfie);
	CheckStretch(stretches, "back-lens", 0, 1, TabletTab::Mirror, MirrorLens::Back);
	CheckStretch(stretches, "back-photo", 1, 0, TabletTab::Mirror, MirrorLens::Back);
	CheckStretch(stretches, "back-photo-a", 1, 0, TabletTab::Mirror, MirrorLens::Back);
	CheckStretch(stretches, "five-in-a-row", 5, 0, TabletTab::Mirror, MirrorLens::Back);
	CheckStretch(stretches, "selfie-again", 0, 1, TabletTab::Mirror, MirrorLens::Selfie);
	CheckStretch(stretches, "page-again", 0, 0, TabletTab::Page, MirrorLens::Selfie);
	const Stretch* five = Find(stretches, "five-in-a-row");
	Check(five != nullptr && five->shotGapLeast > 0.9f && five->shotGapLeast < 1.6f, "the five a second apart");
	// The scenario's own counts are the ones played: two photos of the selfie
	// (the tap, the left A), seven of the back camera, a turn each way.
	int selfie = 0;
	int back = 0;
	MirrorLens lens = MirrorLens::Selfie;
	for (const Stretch& s : stretches) {
		// A stretch's photos are taken with the lens it began with: the swipes' stretches hold none.
		(lens == MirrorLens::Selfie ? selfie : back) += s.shots;
		lens = s.lens;
	}
	char line[96];
	std::snprintf(line, sizeof(line), "\ncount %d Mirror: a photo asked (selfie)\n", selfie);
	Check(text.find(line) != std::string::npos, "its count of the selfie's photos is the played one");
	std::snprintf(line, sizeof(line), "\ncount %d Mirror: a photo asked (back camera)\n", back);
	Check(text.find(line) != std::string::npos, "its count of the back camera's photos too");
	std::snprintf(line, sizeof(line), "\ncount %d Mirror: photo saved\n", selfie + back);
	Check(text.find(line) != std::string::npos, "and the files' count their sum");
}

void TestScenario() {
	std::printf("tablet-mirror-camera.txt through the hand mode\n");
	const std::string text = ReadScenario();
	HandScript script;
	ScriptParseError error;
	const bool parsed = ParseHandScript(text, script, error);
	Check(!text.empty() && parsed, "the scenario's file parses");
	if (!parsed) {
		std::printf("        line %u: %s\n", error.line, error.message.c_str());
		return;
	}
	for (const float framesASecond : {72.0f, 90.0f, 45.0f, 30.0f, 15.0f}) {
		CheckPlay(script, text, framesASecond);
	}
}

}  // namespace

int main() {
	TestScenario();
	std::printf("%d failure(s)\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
