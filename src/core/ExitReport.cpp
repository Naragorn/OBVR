#include "core/ExitReport.h"

#include <intrin.h>

#include <cstdio>

#include "core/AddressProbeLogic.h"
#include "core/Log.h"
#include "core/StackScan.h"
#include "core/Watchdog.h"
#include "platform/ImportHook.h"
#include "platform/Win32Min.h"

#pragma intrinsic(_ReturnAddress)

namespace obvr::exitreport {
namespace {

using ExitProcessFn = void(__stdcall*)(UInt32 code);

constexpr UInt32 kOblivionBase = 0x00400000;
constexpr DWORD kMemFree = 0x10000;  // MEM_FREE
constexpr UInt32 kStackWordsWanted = 1024;
constexpr UInt32 kCodeAddressesNamed = 16;

// The kernel32 ExitProcess the import held, owned by its accessor.
ExitProcessFn& Real() {
	static ExitProcessFn real = nullptr;
	return real;
}

// Free room below 4 GB: the sum of the free regions and the largest one.
void FreeAddressSpace(UInt32& totalMb, UInt32& largestMb) {
	UInt32 total = 0;
	UInt32 largest = 0;
	UInt32 address = 0x10000;
	MemoryBasicInfo region{};
	while (address < 0xFFFF0000u && QueryMemory(reinterpret_cast<const void*>(address), region)) {
		const UInt32 size = region.regionSize;
		if (size == 0) {
			break;
		}
		if (region.state == kMemFree) {
			total += size;
			largest = size > largest ? size : largest;
		}
		const UInt32 next = reinterpret_cast<UInt32>(region.baseAddress) + size;
		if (next <= address) {
			break;  // wrapped
		}
		address = next;
	}
	totalMb = total >> 20;
	largestMb = largest >> 20;
}

// What reserving finds (core/AddressProbeLogic.h): VirtualAlloc(MEM_RESERVE)
// with no access, released at once.
ReservableRoom Reservable() {
	return ProbeReservable(
		[](UInt32 bytes) { return VirtualAlloc(nullptr, bytes, MEM_RESERVE, PAGE_NOACCESS); },
		[](void* it) { VirtualFree(it, 0, MEM_RELEASE); });
}

void ReportCodeOnStack(UInt32 esp) {
	MemoryBasicInfo region{};
	UInt32 count = 0;
	if (QueryMemory(reinterpret_cast<const void*>(esp), region) && region.state == MEM_COMMIT) {
		count = watchdog::StackWordsAvailable(esp, reinterpret_cast<UInt32>(region.baseAddress),
		                                      region.regionSize, kStackWordsWanted);
	}
	UInt32 code[kCodeAddressesNamed];
	const UInt32 kept = count == 0 ? 0
	                               : watchdog::CollectCodeWords(reinterpret_cast<const UInt32*>(esp), count,
	                                                            &watchdog::IsModuleAddress, code, kCodeAddressesNamed);
	char line[900] = "";
	UInt32 used = 0;
	char name[96];
	for (UInt32 i = 0; i < kept; ++i) {
		watchdog::NameCodeAddress(code[i], name, sizeof(name));
		const int wrote = std::snprintf(line + used, sizeof(line) - used, "%s%s", i == 0 ? "" : ", ", name);
		if (wrote < 0 || used + static_cast<UInt32>(wrote) >= sizeof(line) - 1) {
			break;
		}
		used += static_cast<UInt32>(wrote);
	}
	OBVR_LOG("Exit: code addresses on the stack, nearest first: %s", kept == 0 ? "none" : line);
}

void __stdcall ReportedExitProcess(UInt32 code) {
	const UInt32 caller = reinterpret_cast<UInt32>(_ReturnAddress());
	char callerName[96];
	watchdog::NameCodeAddress(caller, callerName, sizeof(callerName));
	UInt32 freeMb = 0;
	UInt32 largestMb = 0;
	FreeAddressSpace(freeMb, largestMb);
	const ReservableRoom room = Reservable();
	OBVR_LOG("Exit: the game quits itself - ExitProcess(%u) called from %s, thread %u; the frame's last step \"%s\"; "
	         "the address space below 4 GB: %u MB reservable, the largest block %u MB (VirtualQuery's free regions: "
	         "%u MB, the largest %u MB)",
	         code, callerName, static_cast<UInt32>(GetCurrentThreadId()), watchdog::LastStep(), room.totalMb,
	         room.largestMb, freeMb, largestMb);
	UInt32 marker = 0;
	ReportCodeOnStack(reinterpret_cast<UInt32>(&marker) & ~3u);
	Real()(code);
}

// Whether Oblivion.exe carries the 4GB patch: IMAGE_FILE_LARGE_ADDRESS_AWARE
// (0x0020) in the PE file header's Characteristics, which sits 22 bytes past
// the PE signature (e_lfanew at +0x3C). Without it the game has 2 GB, and a
// player's LOD set that fits flat ran out in VR (2026-12-18: slowLODGen, no
// 4GB patch, the log ending at a door's load).
void ReportAddressSpace() {
	UInt32 peOffset = 0;
	UInt16 characteristics = 0;
	const bool read =
		ReadOwnMemory(reinterpret_cast<const void*>(kOblivionBase + 0x3C), &peOffset, sizeof(peOffset)) &&
		peOffset < 0x1000 &&
		ReadOwnMemory(reinterpret_cast<const void*>(kOblivionBase + peOffset + 22), &characteristics,
		              sizeof(characteristics));
	UInt32 freeMb = 0;
	UInt32 largestMb = 0;
	FreeAddressSpace(freeMb, largestMb);
	const ReservableRoom room = Reservable();
	if (!read) {
		OBVR_LOG("Memory: Oblivion.exe's header not readable - whether it has the 4GB patch is unknown; "
		         "%u MB of address space reservable, the largest block %u MB (VirtualQuery: %u MB, %u MB)",
		         room.totalMb, room.largestMb, freeMb, largestMb);
		return;
	}
	const bool largeAddressAware = (characteristics & 0x0020) != 0;
	OBVR_LOG("Memory: Oblivion.exe %s (characteristics %04X) - %u MB of address space reservable at the first frame, "
	         "the largest block %u MB (%u reservations asked; VirtualQuery's free regions: %u MB, the largest %u MB - "
	         "under Wine about the room below 2 GB only)%s",
	         largeAddressAware ? "has the 4GB patch (large address aware)" : "has NO 4GB patch - the game gets 2 GB",
	         characteristics, room.totalMb, room.largestMb, room.asked, freeMb, largestMb,
	         largeAddressAware ? "" : "; VR's eye pictures and big LOD or texture packs can run it out - a silent "
	                                  "quit at a load is the sign");
}

}  // namespace

void InstallOnce() {
	static bool installed = false;
	if (installed) {
		return;
	}
	installed = true;
	ReportAddressSpace();
	void* previous = nullptr;
	if (platform::ReplaceImport(kOblivionBase, "KERNEL32.dll", "ExitProcess",
	                            reinterpret_cast<void*>(&ReportedExitProcess), &previous) &&
	    previous != nullptr) {
		Real() = reinterpret_cast<ExitProcessFn>(previous);
		OBVR_LOG("Exit report: Oblivion.exe's ExitProcess goes through OBVR - a quit the game decides itself is "
		         "logged with its caller and the address space left");
		return;
	}
	OBVR_LOG("Exit report: Oblivion.exe's ExitProcess import not found - a silent quit is not logged");
}

}  // namespace obvr::exitreport
