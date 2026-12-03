// Checks the mouth in the mirror (game/MirrorMouthLogic.h, docs/mirror-spec.md
// 16): the opening as the two jaw shapes, what a mirror render writes (the
// voice, a shut mouth over an open one, nothing over a shut one, nothing with
// the head not shown or the setting off), what the mirror's going writes, the
// refusals in their order and which stop for the session, the read-back's
// tolerance, and the state a write leaves.

#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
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

// The shipped bytes of the face's phoneme methods (Oblivion.exe 1.2.0416,
// read 2026-12-03): 0x0054BF70 reads the current phonemes (+0x100, the
// keyframe's +0x48), 0x0054BFB0 writes the speech's (+0xC8, its +0x4C).
const std::uint8_t kShippedGet[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xF8, 0x10, 0x7D, 0x1D, 0x8B, 0x91, 0x00, 0x01,
                                    0x00, 0x00, 0x81, 0xC1, 0x00, 0x01, 0x00, 0x00, 0x50, 0x8B, 0x42, 0x48, 0xFF,
                                    0xD0, 0xD9, 0x5C, 0x24, 0x04, 0xD9, 0x44, 0x24, 0x04, 0xC2, 0x04, 0x00};
const std::uint8_t kShippedSet[] = {0x8B, 0x44, 0x24, 0x04, 0x83, 0xF8, 0x10, 0x7D, 0x1A, 0xD9, 0x44, 0x24, 0x08,
                                    0x8B, 0x91, 0xC8, 0x00, 0x00, 0x00, 0x81, 0xC1, 0xC8, 0x00, 0x00, 0x00, 0x51,
                                    0xD9, 0x1C, 0x24, 0x50, 0x8B, 0x42, 0x4C, 0xFF, 0xD0, 0xC2, 0x08, 0x00};

void TestPhonemeMethods() {
	std::printf("The face's phoneme methods as their bytes read\n");
	const PhonemeMethod get = ReadPhonemeMethod(kShippedGet, sizeof(kShippedGet));
	Check(get.valid && get.keyframe == 0x100 && get.slot == 0x48, "the getter: the current phonemes at +0x100, +0x48");
	const PhonemeMethod set = ReadPhonemeMethod(kShippedSet, sizeof(kShippedSet));
	Check(set.valid && set.keyframe == 0xC8 && set.slot == 0x4C, "the setter: the speech's phonemes at +0xC8, +0x4C");
	// The bug of 2026-12-03 (tablet-mirror-mouth 20261203-110809): written
	// through the setter, the speech's keyframe took the weight, the getter
	// and the morph read the current one - "1.000 written, 0.000 read back".
	const PhonemeAccess a = PhonemeAccessFor(get, set);
	Check(a.valid && a.keyframe == 0x100, "written where the getter and the morph read: the current phonemes");
	Check(a.getSlot == 0x48 && a.setSlot == 0x4C, "that keyframe's read and write");
	std::uint8_t bent[sizeof(kShippedSet)];
	std::memcpy(bent, kShippedSet, sizeof(bent));
	bent[20] = 0xC0;  // add ecx's operand no longer the load's
	Check(!ReadPhonemeMethod(bent, sizeof(bent)).valid, "the keyframe's load and add disagree: not read");
	Check(!ReadPhonemeMethod(kShippedSet, 20).valid, "cut before the call: not read");
	const std::uint8_t other[] = {0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08, 0xC3};
	Check(!ReadPhonemeMethod(other, sizeof(other)).valid, "another function: not read");
	Check(!ReadPhonemeMethod(nullptr, 40).valid, "no bytes: not read");
	Check(!PhonemeAccessFor(get, PhonemeMethod{}).valid && !PhonemeAccessFor(PhonemeMethod{}, set).valid,
	      "either method not read: no access");
	PhonemeMethod far = get;
	far.keyframe = 0x1E0;
	Check(!PhonemeAccessFor(far, set).valid, "a keyframe past the face's 0x1E0 bytes: no access");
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
	TestPhonemeMethods();
	if (g_failures > 0) {
		std::printf("%d failing check(s)\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
