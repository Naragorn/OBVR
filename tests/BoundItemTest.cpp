// Checks the read of the engine's bound mark on an extra-data list
// (game/BoundItem.h): the one bit Oblivion.exe 0x0041DF40 tests.

#include <cstdio>
#include <cstring>

#include "game/BoundItem.h"

using namespace obvr;
using namespace obvr::game;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

}  // namespace

int main() {
	std::printf("The bound mark on a worn stack\n");
	// An extra-data list: vtable, first entry, twelve bytes of presence bits.
	UInt8 list[0x14];
	std::memset(list, 0, sizeof(list));
	Check(!ExtraListMarksBound(nullptr), "no worn stack: not bound");
	Check(!ExtraListMarksBound(list), "a worn stack with no extras marked: not bound");
	std::memset(list + 0x08, 0xFF, 0x0C);
	list[0x10] = 0x7F;
	Check(!ExtraListMarksBound(list), "every other extra present (worn, a poison, ...): not bound");
	std::memset(list, 0, sizeof(list));
	list[0x10] = 0x80;
	Check(ExtraListMarksBound(list), "the engine's bit alone (byte +0x10, bit 7): bound");
	std::memset(list, 0xFF, sizeof(list));
	Check(ExtraListMarksBound(list), "with the others: bound");
	std::printf("A bound weapon's place\n");
	{
		BoundPlaceState s;
		UInt32 places[5] = {0, 0, 0, 0, 0};
		const auto frame = [&](bool known, UInt32 equipped, bool boundNow) {
			const bool asks = BoundPlaceAsks(s, known, equipped);
			const UInt32 gone = StepBoundPlace(s, known, equipped, asks && boundNow);
			return ForgetAtPlaces(places, 5, gone);
		};
		Check(!BoundPlaceAsks(s, true, 0), "an empty slot is not asked about");
		Check(BoundPlaceAsks(s, true, 0xC0C), "a weapon new to the slot is asked about");
		Check(!BoundPlaceAsks(s, false, 0xC0C), "not while the slot cannot be read");
		places[1] = 0xC0C;
		Check(frame(true, 0xC0C, false) == 0, "a plain weapon: nothing forgotten");
		for (UInt32 i = 0; i < kBoundAskFrames; ++i) {
			frame(true, 0xC0C, false);
		}
		Check(!BoundPlaceAsks(s, true, 0xC0C), "a plain weapon is asked about for a while only");
		// The dagger comes, its mark two frames later.
		places[2] = 0x2627C;
		Check(frame(true, 0x2627C, false) == 0 && places[1] == 0xC0C, "the weapon before it keeps its place");
		Check(BoundPlaceAsks(s, true, 0x2627C), "the mark not there yet: asked again");
		frame(true, 0x2627C, false);
		frame(true, 0x2627C, true);
		Check(s.bound == 0x2627C && !BoundPlaceAsks(s, true, 0x2627C), "marked: known as bound, asked no more");
		Check(frame(false, 0, false) == 0 && places[2] == 0x2627C, "a load in between: its place stays");
		Check(frame(true, 0x2627C, true) == 0 && places[2] == 0x2627C, "still worn after it: its place stays");
		Check(frame(true, 0xC0C, false) == 1 && places[2] == 0 && places[1] == 0xC0C,
		      "the weapon before it back in the slot: the dagger's place forgets it, the other stays");
		Check(frame(true, 0xC0C, false) == 0, "once only");
		// To the fists, with no weapon worn before.
		places[3] = 0x2627C;
		frame(true, 0x2627C, true);
		Check(frame(true, 0, false) == 1 && places[3] == 0, "the slot empty after it: forgotten too");
		// A plain weapon dropped keeps its place.
		frame(true, 0xC0C, false);
		Check(frame(true, 0, false) == 0 && places[1] == 0xC0C, "a plain weapon gone from the slot keeps its place");
		Check(ForgetAtPlaces(places, 5, 0) == 0, "no id empties nothing (the empty places stay empty)");
	}
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
