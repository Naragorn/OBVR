#include "core/CrashHandler.h"

#include <cstdio>

#include "core/CrashReport.h"
#include "core/CrashSoundMap.h"
#include "core/ExitReport.h"
#include "core/Log.h"
#include "core/StackScan.h"
#include "core/Watchdog.h"
#include "platform/Win32Min.h"

namespace obvr::crash {
namespace {

// EXCEPTION_CONTINUE_SEARCH (winnt.h / excpt.h): let the next handler -
// Windows' own, the end of the chain - take it.
constexpr long kContinueSearch = 0;

constexpr UInt32 kStackWordsWanted = 2048;
constexpr UInt32 kCodeAddressesNamed = 24;

bool g_installed = false;
ExceptionFilterFn g_previous = nullptr;
ReportGate g_gate;
bool ReadWord(UInt32 address, UInt32* out) { return ReadOwnMemory(reinterpret_cast<const void*>(address), out, sizeof(*out)); }

// The crash in the game's sound loop (core/CrashSoundMap.h): the map and the
// node pool's free list written out, a line each. No heap: the free list's
// nodes go to a static array.
void ReportSoundMap(const ThreadContext& context) {
	static UInt32 s_free[kMostFree];
	UInt32 head = 0;
	bool ended = false;
	const UInt32 freeCount = ReadWord(kNodePoolFreeHead, &head) ? WalkFreeList(head, &ReadWord, s_free, kMostFree, &ended) : 0;
	UInt32 map = 0;
	ReadWord(context.esi + kAudioManagerSoundMap, &map);
	SoundMapWalk walk = WalkSoundMap(map, &ReadWord, s_free, freeCount);
	walk.freeWalked = freeCount;
	walk.freeEnded = ended;
	static char text[2048];
	FormatSoundMapWalk(walk, context.esi, context.eax, InList(context.eax, s_free, freeCount), text, sizeof(text));
	for (char* line = text; *line != '\0';) {
		char* end = line;
		while (*end != '\0' && *end != '\n') {
			++end;
		}
		const bool more = *end == '\n';
		*end = '\0';
		OBVR_LOG("CRASH: %s", line);
		line = more ? end + 1 : end;
	}
	// eax: the node GetNext (0x00452600) just read, when it had a next; a bucket's index when it had none.
	UInt32 words[3] = {0, 0, 0};
	const bool read = ReadWord(context.eax, &words[0]) && ReadWord(context.eax + 4, &words[1]) && ReadWord(context.eax + 8, &words[2]);
	OBVR_LOG("CRASH: eax %08X as a node: %s next %08X key %08X sound %08X", context.eax, read ? "read -" : "not readable -", words[0],
	         words[1], words[2]);
}

// The first words at the crash's esp, as they stand: the scan below names only
// those inside a module, which hides how far a return address sits from esp
// and what lies between - a float taken for a return address, say.
void ReportStackTop(const UInt32* stack, UInt32 count) {
	char line[200] = "";
	UInt32 used = 0;
	for (UInt32 i = 0; i < count && i < 16; ++i) {
		const int wrote = std::snprintf(line + used, sizeof(line) - used, "%s%08X", i == 0 ? "" : " ", stack[i]);
		if (wrote < 0 || used + static_cast<UInt32>(wrote) >= sizeof(line) - 1) {
			break;
		}
		used += static_cast<UInt32>(wrote);
	}
	OBVR_LOG("CRASH: the stack from esp: %s", count == 0 ? "not readable" : line);
}

// The crash's saver (SetCrashSaver), owned by its accessor.
CrashSaver& Saver() {
	static CrashSaver saver = nullptr;
	return saver;
}

void Report(const ExceptionPointersMin* pointers) {
	const ExceptionRecordMin* const record = pointers != nullptr ? pointers->record : nullptr;
	const ThreadContext* const context = pointers != nullptr ? pointers->context : nullptr;
	if (record == nullptr) {
		OBVR_LOG("CRASH: an exception without its record - nothing more to say");
		return;
	}
	char what[128];
	DescribeException(record->code, record->information, record->numberParameters, what, sizeof(what));
	char where[128];
	watchdog::NameCodeAddress(reinterpret_cast<UInt32>(record->address), where, sizeof(where));
	OBVR_LOG("CRASH: %s at %s (code %08X, thread %u) - the frame's last step \"%s\"", what, where,
	         static_cast<UInt32>(record->code), static_cast<UInt32>(GetCurrentThreadId()), watchdog::LastStep());
	if (context == nullptr) {
		return;
	}
	OBVR_LOG("CRASH: eax %08X ebx %08X ecx %08X edx %08X esi %08X edi %08X ebp %08X esp %08X eip %08X",
	         context->eax, context->ebx, context->ecx, context->edx, context->esi, context->edi, context->ebp,
	         context->esp, context->eip);
	if (IsSoundMapCrash(context->eip)) {
		ReportSoundMap(*context);
	}

	// The stack from the crash's esp, bounded by its region as the
	// watchdog's report bounds it.
	UInt32 count = 0;
	MemoryBasicInfo region{};
	if (QueryMemory(reinterpret_cast<const void*>(context->esp), region) && region.state == MEM_COMMIT &&
	    (region.protect & PAGE_GUARD) == 0 && region.protect != PAGE_NOACCESS) {
		count = watchdog::StackWordsAvailable(context->esp, reinterpret_cast<UInt32>(region.baseAddress),
		                                      region.regionSize, kStackWordsWanted);
	}
	const UInt32* const stack = reinterpret_cast<const UInt32*>(context->esp);
	ReportStackTop(stack, count);
	UInt32 code[kCodeAddressesNamed];
	const UInt32 kept =
		count == 0 ? 0 : watchdog::CollectCodeWords(stack, count, &watchdog::IsModuleAddress, code, kCodeAddressesNamed);
	char line[1000] = "";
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
	line[sizeof(line) - 1] = '\0';
	OBVR_LOG("CRASH: code addresses on the stack, nearest first (return addresses among stale ones): %s",
	         kept == 0 ? "none" : line);
	OBVR_LOG("CRASH: %s - send this OBVR.log with the report", g_previous != nullptr
	                                                              ? "handed on to the crash filter set before OBVR's"
	                                                              : "no other crash filter was set");
}

long __stdcall Filter(ExceptionPointersMin* pointers) {
	// Once: a crash inside the report, or a chain back to this filter,
	// passes on at once (core/CrashReport.h).
	if (Enter(g_gate) != FilterStep::Report) {
		return kContinueSearch;
	}
	Report(pointers);
	if (Saver() != nullptr) {
		Saver()();
	}
	return g_previous != nullptr ? g_previous(pointers) : kContinueSearch;
}

}  // namespace

void SetCrashSaver(CrashSaver saver) { Saver() = saver; }

void InstallOnce() {
	if (g_installed) {
		return;
	}
	g_installed = true;
	g_previous = InstallUnhandledFilter(&Filter);
	char previous[128] = "none";
	if (g_previous != nullptr) {
		watchdog::NameCodeAddress(reinterpret_cast<UInt32>(g_previous), previous, sizeof(previous));
	}
	OBVR_LOG("Crash report: OBVR's filter set; the one before it %s", previous);
	// A quit without an exception passes no filter (core/ExitReport.h).
	exitreport::InstallOnce();
}

}  // namespace obvr::crash
