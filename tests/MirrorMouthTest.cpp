// Checks the mouth in the mirror (game/MirrorMouthLogic.h, docs/mirror-spec.md
// 16): the opening as the two jaw shapes, what a mirror render writes (the
// voice, a shut mouth over an open one, nothing over a shut one, nothing with
// the head not shown or the setting off), what the mirror's going writes, the
// refusals in their order and which stop for the session, the read-back's
// tolerance, and the state a write leaves.

#include <cmath>
#include <cstdio>
#include <limits>

#include "game/MirrorMouthLogic.h"

using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b) { return std::fabs(a - b) <= 1e-6f; }

void TestPhonemes() {
	std::printf("The opening as the two jaw shapes\n");
	MouthPhonemes p = MouthPhonemesFor(0.0f);
	Check(p.aah == 0.0f && p.bigAah == 0.0f && MouthShut(p), "shut: neither");
	p = MouthPhonemesFor(0.25f);
	Check(Near(p.aah, 0.5f) && p.bigAah == 0.0f, "a quarter: Aah half, no BigAah");
	p = MouthPhonemesFor(0.5f);
	Check(Near(p.aah, 1.0f) && p.bigAah == 0.0f, "half: Aah full");
	p = MouthPhonemesFor(0.75f);
	Check(Near(p.aah, 0.5f) && Near(p.bigAah, 0.5f), "three quarters: the two crossing");
	p = MouthPhonemesFor(1.0f);
	Check(p.aah == 0.0f && Near(p.bigAah, 1.0f), "wide open: BigAah alone");
	bool sumAtMostOne = true;
	bool bigRises = true;
	float lastBig = 0.0f;
	for (int i = 0; i <= 100; ++i) {
		const MouthPhonemes q = MouthPhonemesFor(static_cast<float>(i) / 100.0f);
		sumAtMostOne = sumAtMostOne && q.aah + q.bigAah <= 1.0f + 1e-6f;
		bigRises = bigRises && q.bigAah >= lastBig;
		lastBig = q.bigAah;
	}
	Check(sumAtMostOne, "the two together never past one");
	Check(bigRises, "BigAah only grows with the opening");
	p = MouthPhonemesFor(3.0f);
	Check(p.aah == 0.0f && Near(p.bigAah, 1.0f), "past one: as one");
	p = MouthPhonemesFor(-1.0f);
	Check(MouthShut(p), "below zero: shut");
	p = MouthPhonemesFor(std::numeric_limits<float>::quiet_NaN());
	Check(MouthShut(p), "not a number: shut");
	Check(kPhonemeAah == 0 && kPhonemeBigAah == 1 && kPhonemeBigAah < kPhonemeCount, "the jaw's places in the list");
}

MirrorMouthState Talking(float opening) {
	MirrorMouthState s;
	SetMirrorMouthFrame(s, true, opening);
	return s;
}

void TestRender() {
	std::printf("What a mirror render writes\n");
	MirrorMouthState s = Talking(0.5f);
	MirrorMouthPlan p = PlanMirrorMouthRender(s, true);
	Check(p.write && Near(p.weights.aah, 1.0f), "talking, the head shown: the voice's weights");
	NoteMirrorMouthWrite(s, p, MirrorMouthRefusal::None);
	Check(Near(s.written.aah, 1.0f) && s.readBackDone && s.refusal == MirrorMouthRefusal::None, "kept as written");
	p = PlanMirrorMouthRender(s, true);
	Check(p.write, "the same open weights again at the next render (an update between may undo them)");
	SetMirrorMouthFrame(s, true, 0.0f);
	p = PlanMirrorMouthRender(s, true);
	Check(p.write && MouthShut(p.weights), "silent after talking: the mouth shut once");
	NoteMirrorMouthWrite(s, p, MirrorMouthRefusal::None);
	p = PlanMirrorMouthRender(s, true);
	Check(!p.write, "silent over shut: nothing written, no morph");
	MirrorMouthState hidden = Talking(0.8f);
	p = PlanMirrorMouthRender(hidden, false);
	Check(!p.write, "the head not in the mirror, nothing of ours in the face: nothing");
	MirrorMouthState left = Talking(0.8f);
	NoteMirrorMouthWrite(left, PlanMirrorMouthRender(left, true), MirrorMouthRefusal::None);
	p = PlanMirrorMouthRender(left, false);
	Check(p.write && MouthShut(p.weights), "the head gone from the mirror after talking: shut");
	MirrorMouthState off;
	SetMirrorMouthFrame(off, false, 0.9f);
	Check(off.opening == 0.0f, "the setting off: no opening kept");
	Check(!PlanMirrorMouthRender(off, true).write, "the setting off: nothing written");
	MirrorMouthState clamp;
	SetMirrorMouthFrame(clamp, true, 7.0f);
	Check(clamp.opening == 1.0f, "an opening past one is one");
}

void TestClose() {
	std::printf("The mirror gone\n");
	MirrorMouthState s = Talking(1.0f);
	NoteMirrorMouthWrite(s, PlanMirrorMouthRender(s, true), MirrorMouthRefusal::None);
	SetMirrorMouthFrame(s, false, 0.0f);
	MirrorMouthPlan p = PlanMirrorMouthClose(s);
	Check(p.write && MouthShut(p.weights), "an open mouth of ours: shut once");
	NoteMirrorMouthWrite(s, p, MirrorMouthRefusal::None);
	Check(!PlanMirrorMouthClose(s).write, "then nothing more");
	MirrorMouthState never;
	Check(!PlanMirrorMouthClose(never).write, "never written: nothing");
}

void TestRefusalOrder() {
	std::printf("The refusals in their order\n");
	MirrorMouthChecks c;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::NoFace, "nothing read: no face");
	c.face = true;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::SlotsOutside, "the face, its methods not checked");
	c.slotsInCode = true;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::NoFaceNode, "no FaceGen node");
	c.nodeFound = true;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::NotFaceGen, "a node that is not FaceGen's");
	c.nodesFaceGen = true;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::MorphUnknown, "the morph's call not found");
	c.morphKnown = true;
	Check(MirrorMouthRefusalFor(c) == MirrorMouthRefusal::None, "all of it: written");
	MirrorMouthChecks onlyMorph;
	onlyMorph.morphKnown = true;
	onlyMorph.nodesFaceGen = true;
	Check(MirrorMouthRefusalFor(onlyMorph) == MirrorMouthRefusal::NoFace, "the face is asked first");
}

void TestStops() {
	std::printf("Which refusals stop for the session\n");
	Check(!MirrorMouthRefusalStops(MirrorMouthRefusal::None), "written: goes on");
	Check(!MirrorMouthRefusalStops(MirrorMouthRefusal::NoFace), "no face (loading): goes on");
	Check(!MirrorMouthRefusalStops(MirrorMouthRefusal::NoFaceNode), "no node (no body yet): goes on");
	Check(MirrorMouthRefusalStops(MirrorMouthRefusal::SlotsOutside), "methods outside the code: stops");
	Check(MirrorMouthRefusalStops(MirrorMouthRefusal::NotFaceGen), "a node not FaceGen's: stops");
	Check(MirrorMouthRefusalStops(MirrorMouthRefusal::MorphUnknown), "the morph not found: stops");
	Check(MirrorMouthRefusalStops(MirrorMouthRefusal::ReadBack), "no read-back: stops");
	bool named = true;
	for (int r = 0; r <= static_cast<int>(MirrorMouthRefusal::Count); ++r) {
		named = named && MirrorMouthRefusalName(static_cast<MirrorMouthRefusal>(r))[0] != 0;
	}
	Check(named, "every refusal has a name");
}

void TestNoteRefusals() {
	std::printf("What a refused write leaves\n");
	MirrorMouthState s = Talking(1.0f);
	NoteMirrorMouthWrite(s, PlanMirrorMouthRender(s, true), MirrorMouthRefusal::None);
	MirrorMouthPlan p = PlanMirrorMouthRender(s, true);
	NoteMirrorMouthWrite(s, p, MirrorMouthRefusal::NoFace);
	Check(!s.stopped && Near(s.written.bigAah, 1.0f) && s.refusal == MirrorMouthRefusal::NoFace,
	      "a passing refusal: the face keeps what it had, the next frame tries again");
	Check(PlanMirrorMouthRender(s, true).write, "and the next render writes");
	NoteMirrorMouthWrite(s, p, MirrorMouthRefusal::ReadBack);
	Check(s.stopped && MouthShut(s.written), "a stopping refusal: off, the old weights put back by the caller");
	Check(!PlanMirrorMouthRender(s, true).write, "stopped: no render writes");
	Check(!PlanMirrorMouthClose(s).write, "stopped: the mirror's going writes nothing");
	MirrorMouthState first = Talking(0.3f);
	NoteMirrorMouthWrite(first, PlanMirrorMouthRender(first, true), MirrorMouthRefusal::NotFaceGen);
	Check(first.stopped && !first.readBackDone, "stopped before any write was read back");
}

void TestReadBack() {
	std::printf("A weight read back\n");
	Check(PhonemeReadsBack(0.5f, 0.5f), "the same: read back");
	Check(PhonemeReadsBack(0.5f, 0.50005f), "within a ten-thousandth: read back");
	Check(!PhonemeReadsBack(0.5f, 0.0f), "zero for a half (the face stopped): not");
	Check(!PhonemeReadsBack(0.5f, 0.51f), "a hundredth off: not");
	Check(!PhonemeReadsBack(0.5f, std::numeric_limits<float>::quiet_NaN()), "not a number: not");
}

}  // namespace

int main() {
	TestPhonemes();
	TestRender();
	TestClose();
	TestRefusalOrder();
	TestStops();
	TestNoteRefusals();
	TestReadBack();
	if (g_failures > 0) {
		std::printf("%d failing check(s)\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
