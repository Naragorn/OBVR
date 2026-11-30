// Checks the camera base held through a conversation (camera/DialogBase.h),
// pass by pass as the camera pass keeps its history: a conversation begun in
// first person takes the pass from two before it, as always; one begun in
// third person (the dialogue's flip to first person, after a knockdown or for
// a player in third person) never takes a chase camera's pass - Nadi's log of
// 2026-11-28, line 15275: "the camera's base held at 187.4 272.3 184.8 ...
// (this pass's 158.6 293.0 121.1, the one before 187.5 272.3 184.8, two
// before 187.4 272.3 184.8)", the conversation drawn 0.9 m over the eyes
// (docs/flicker-inventory.md SCAN-10).

#include <cstdio>

#include "camera/DialogBase.h"

using obvr::NiPoint3;
using obvr::camera::DialogBaseFor;
using obvr::camera::DialogBaseSample;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

bool Same(const NiPoint3& a, const NiPoint3& b) { return a.x == b.x && a.y == b.y && a.z == b.z; }

// The camera pass's history step: the last pass moves to [1], this one to [0].
void Note(DialogBaseSample (&h)[2], const NiPoint3& pos, bool thirdPerson) {
	h[1] = h[0];
	h[0] = DialogBaseSample{true, pos, thirdPerson};
}

void TestLogged() {
	std::printf("The logged knockdown into a conversation\n");
	DialogBaseSample h[2];
	Note(h, NiPoint3{187.4f, 272.3f, 184.8f}, true);  // the chase camera, two passes before
	Note(h, NiPoint3{187.5f, 272.3f, 184.8f}, true);  // and one before
	const NiPoint3 now{158.6f, 293.0f, 121.1f};         // the conversation's first pass, first person
	const NiPoint3 base = DialogBaseFor(now, false, h);
	std::printf("    the base held at %.1f %.1f %.1f\n", static_cast<double>(base.x), static_cast<double>(base.y),
	            static_cast<double>(base.z));
	Check(Same(base, now), "begun in third person: this pass's own base, not the chase camera's 64 units over it");
}

void TestFirstPerson() {
	std::printf("A conversation begun in first person, as always\n");
	DialogBaseSample h[2];
	Note(h, NiPoint3{10.0f, 20.0f, 148.3f}, false);
	Note(h, NiPoint3{10.0f, 20.0f, 148.0f}, false);
	Check(Same(DialogBaseFor(NiPoint3{10.0f, 20.0f, 107.0f}, false, h), NiPoint3{10.0f, 20.0f, 148.3f}),
	      "the pass two before: not the one the engine already lowered");
	DialogBaseSample one[2];
	Note(one, NiPoint3{1.0f, 2.0f, 140.0f}, false);
	Check(Same(DialogBaseFor(NiPoint3{1.0f, 2.0f, 100.0f}, false, one), NiPoint3{1.0f, 2.0f, 140.0f}),
	      "only one pass before: that one");
	const DialogBaseSample none[2];
	Check(Same(DialogBaseFor(NiPoint3{1.0f, 2.0f, 100.0f}, false, none), NiPoint3{1.0f, 2.0f, 100.0f}),
	      "none before (straight after a load): this pass's own");
}

void TestSwitchBetween() {
	std::printf("The view switched between the passes\n");
	DialogBaseSample h[2];
	Note(h, NiPoint3{0.0f, 0.0f, 180.0f}, true);   // two before: third person
	Note(h, NiPoint3{0.0f, 0.0f, 150.0f}, false);  // one before: first person
	Check(Same(DialogBaseFor(NiPoint3{0.0f, 0.0f, 110.0f}, false, h), NiPoint3{0.0f, 0.0f, 150.0f}),
	      "the newest pass in this pass's view");
	DialogBaseSample third[2];
	Note(third, NiPoint3{0.0f, 0.0f, 150.0f}, false);
	Note(third, NiPoint3{0.0f, 0.0f, 180.0f}, true);
	Check(Same(DialogBaseFor(NiPoint3{0.0f, 0.0f, 182.0f}, true, third), NiPoint3{0.0f, 0.0f, 180.0f}),
	      "in third person all through: its own pass before, as always");
}

}  // namespace

int main() {
	TestLogged();
	TestFirstPerson();
	TestSwitchBetween();
	std::printf(g_failures == 0 ? "all ok\n" : "%d FAILED\n", g_failures);
	return g_failures == 0 ? 0 : 1;
}
