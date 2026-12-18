// Checks the reservable address space's count (core/AddressProbeLogic.h)
// against a made-up allocator with blocks of known sizes.

#include <cstdint>
#include <cstdio>
#include <vector>

#include "core/AddressProbeLogic.h"

using namespace obvr;
using namespace obvr::exitreport;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

// Free blocks in MB; a reservation takes the front of the first block it fits in.
struct FakeSpace {
	std::vector<UInt32> free;
	std::vector<std::pair<UInt32, UInt32>> taken;  // block, MB
	UInt32 live = 0;

	void* Reserve(UInt32 bytes) {
		const UInt32 mb = bytes / kProbeMb;
		for (UInt32 i = 0; i < free.size(); ++i) {
			if (free[i] >= mb) {
				free[i] -= mb;
				taken.push_back({i, mb});
				++live;
				return reinterpret_cast<void*>(static_cast<std::uintptr_t>(taken.size()));
			}
		}
		return nullptr;
	}
	void Release(void* it) {
		const auto& t = taken[reinterpret_cast<std::uintptr_t>(it) - 1];
		free[t.first] += t.second;
		--live;
	}
};

ReservableRoom Probe(FakeSpace& s) {
	return ProbeReservable([&](UInt32 bytes) { return s.Reserve(bytes); }, [&](void* it) { s.Release(it); });
}

}  // namespace

int main() {
	std::printf("The reservable room\n");
	FakeSpace wine;
	wine.free = {15, 86, 992, 40};  // OBNG's reading: little below 2 GB, one big block above
	const ReservableRoom r = Probe(wine);
	Check(r.largestMb == 992, "the largest block: 992 MB, found to the unit");
	Check(r.totalMb == 1104, "the total, coarse to fine: 1104 MB of the 1133 (the 15 MB block and the leftovers under a unit)");
	Check(wine.live == 0 && wine.free[2] == 992, "everything reserved is given back");
	FakeSpace none;
	none.free = {8};
	const ReservableRoom z = Probe(none);
	Check(z.largestMb == 0 && z.totalMb == 0, "nothing a unit big: 0 and 0");
	FakeSpace big;
	big.free = {5000};
	const ReservableRoom b = Probe(big);
	Check(b.largestMb == kProbeMostMb && b.totalMb == kProbeMostMb, "more than the space: capped at 4 GB");
	Check(r.asked < 200, "a bounded number of asks");
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
