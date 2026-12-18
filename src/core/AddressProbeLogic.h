#pragma once

#include "core/Types.h"

namespace obvr::exitreport {

// How much address space the game can really take, asked of the allocator
// itself (Nadi, 2026-12-18, after OBNG's probe): under Wine, VirtualQuery
// reports the gaps outside the regions Wine reserved as not free, so the
// Memory line's sum of free regions counted about the room below 2 GB -
// 153 MB "free" while VirtualAlloc(MEM_RESERVE) took a 992 MB block at
// 0x80000000 (OBNG [Probe] AddressSpaceTry, measured). So the line also says
// what reserving finds: the largest block one reservation gets (halving
// search) and the total a run of reservations of 256, then 64, then 16 MB
// gets; everything reserved is released at once. A reservation takes address
// space only, no memory; held for the moment of the count, an allocation of
// another thread in that moment could fail - so it is asked only at the
// first frame and at the game's own quit. Pure, covered by
// address_probe_test.

inline constexpr UInt32 kProbeMb = 1u << 20;
inline constexpr UInt32 kProbeUnitMb = 16;      // the finest step
inline constexpr UInt32 kProbeMostMb = 4096;    // a 32-bit process's whole space
inline constexpr UInt32 kProbeMostHeld = kProbeMostMb / kProbeUnitMb;

struct ReservableRoom {
	UInt32 largestMb = 0;
	UInt32 totalMb = 0;
	UInt32 asked = 0;  // reservations tried, for the log
};

// `reserve(bytes)` returns a reservation or null; `release(it)` gives it
// back.
template <class Reserve, class Release>
ReservableRoom ProbeReservable(Reserve reserve, Release release) {
	ReservableRoom out;
	// The largest block: the biggest multiple of the unit one reservation gets.
	UInt32 low = 0;                                  // units known to fit
	UInt32 high = kProbeMostMb / kProbeUnitMb + 1;  // units known not to
	while (high - low > 1) {
		const UInt32 mid = low + (high - low) / 2;
		void* const got = reserve(mid * kProbeUnitMb * kProbeMb);
		++out.asked;
		if (got != nullptr) {
			release(got);
			low = mid;
		} else {
			high = mid;
		}
	}
	out.largestMb = low * kProbeUnitMb;
	// The total: reservations held until none more fits, coarse to fine.
	void* held[kProbeMostHeld] = {};
	UInt32 count = 0;
	const UInt32 steps[3] = {256, 64, kProbeUnitMb};
	for (UInt32 step : steps) {
		while (count < kProbeMostHeld && out.totalMb + step <= kProbeMostMb) {
			void* const got = reserve(step * kProbeMb);
			++out.asked;
			if (got == nullptr) {
				break;
			}
			held[count++] = got;
			out.totalMb += step;
		}
	}
	for (UInt32 i = 0; i < count; ++i) {
		release(held[i]);
	}
	return out;
}

}  // namespace obvr::exitreport
