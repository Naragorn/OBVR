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
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
