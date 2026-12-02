#pragma once

// A narrow Win32 layer.
//
// OBVR.dll is built in two environments:
//   * MSVC / clang-cl on Windows with the full Windows SDK
//   * clang --target=i686-pc-windows-msvc on Linux without the SDK
//
// In the second case there is no <windows.h>. Rather than tie the project to
// a cross toolchain that carries the SDK, this header declares the handful of
// needed imports itself. The DLL only needs kernel32, msvcrt and one function
// out of user32, and all three are loaded in the Oblivion process anyway.

#include <cstddef>

#include "core/Types.h"

#if defined(OBVR_NO_WINSDK)

using HANDLE = void*;
using HMODULE = void*;
using BOOL = int;
using DWORD = unsigned long;

#define OBVR_STDCALL __stdcall
#define OBVR_IMPORT extern "C" __declspec(dllimport)

// Not constexpr: reinterpret_cast is not allowed in constant expressions.
inline HANDLE InvalidHandle() { return reinterpret_cast<HANDLE>(-1); }

constexpr DWORD PAGE_EXECUTE_READWRITE = 0x40;
constexpr DWORD PAGE_READWRITE = 0x04;
constexpr DWORD MEM_COMMIT = 0x1000;
constexpr DWORD MEM_RESERVE = 0x2000;
// MEM_RELEASE requires a size of 0 and frees the whole reservation.
constexpr DWORD MEM_RELEASE = 0x8000;
constexpr DWORD GENERIC_WRITE = 0x40000000;
constexpr DWORD GENERIC_READ = 0x80000000;
constexpr DWORD FILE_SHARE_READ = 0x1;
constexpr DWORD CREATE_ALWAYS = 2;
constexpr DWORD OPEN_EXISTING = 3;
constexpr DWORD FILE_ATTRIBUTE_NORMAL = 0x80;
constexpr DWORD INVALID_FILE_ATTRIBUTES = 0xFFFFFFFF;
constexpr DWORD INVALID_FILE_SIZE = 0xFFFFFFFF;
constexpr DWORD FILE_BEGIN = 0;
constexpr DWORD INVALID_SET_FILE_POINTER = 0xFFFFFFFF;
constexpr DWORD MOVEFILE_REPLACE_EXISTING = 0x1;
constexpr DWORD MOVEFILE_WRITE_THROUGH = 0x8;

OBVR_IMPORT BOOL OBVR_STDCALL VirtualProtect(void* address, UInt32 size, DWORD newProtect, DWORD* oldProtect);
OBVR_IMPORT void* OBVR_STDCALL VirtualAlloc(void* address, UInt32 size, DWORD allocationType, DWORD protect);
OBVR_IMPORT BOOL OBVR_STDCALL VirtualFree(void* address, UInt32 size, DWORD freeType);
OBVR_IMPORT HANDLE OBVR_STDCALL GetCurrentProcess();
OBVR_IMPORT BOOL OBVR_STDCALL FlushInstructionCache(HANDLE process, const void* baseAddress, UInt32 size);
OBVR_IMPORT HANDLE OBVR_STDCALL CreateFileA(const char* fileName, DWORD access, DWORD shareMode, void* security, DWORD creation, DWORD flags, HANDLE templateFile);
OBVR_IMPORT int OBVR_STDCALL MoveFileExA(const char* existingName, const char* newName, DWORD flags);
OBVR_IMPORT BOOL OBVR_STDCALL DeleteFileA(const char* fileName);
OBVR_IMPORT DWORD OBVR_STDCALL GetFileSize(HANDLE file, DWORD* highSize);
OBVR_IMPORT DWORD OBVR_STDCALL SetFilePointer(HANDLE file, long distance, long* distanceHigh, DWORD method);
OBVR_IMPORT BOOL OBVR_STDCALL ReadFile(HANDLE file, void* buffer, DWORD bytes, DWORD* read, void* overlapped);
OBVR_IMPORT BOOL OBVR_STDCALL WriteFile(HANDLE file, const void* buffer, DWORD bytes, DWORD* written, void* overlapped);
OBVR_IMPORT BOOL OBVR_STDCALL FlushFileBuffers(HANDLE file);
OBVR_IMPORT BOOL OBVR_STDCALL CloseHandle(HANDLE object);
OBVR_IMPORT BOOL OBVR_STDCALL CreateDirectoryA(const char* path, void* security);
// The reason CreateDirectoryA refused: ERROR_ALREADY_EXISTS sends the
// profiler's writer to the next free name (perf/ProfileLogic.h).
OBVR_IMPORT DWORD OBVR_STDCALL GetLastError();
constexpr DWORD ERROR_ALREADY_EXISTS = 183;
OBVR_IMPORT DWORD OBVR_STDCALL WaitForSingleObject(HANDLE object, DWORD milliseconds);

// For the one thread OBVR runs: a poller that waits for Oblivion to build its
// Direct3D device, so the end of the frame can be hooked before the main menu
// is drawn rather than after the first world camera exists.
OBVR_IMPORT HANDLE OBVR_STDCALL CreateThread(void* attributes, UInt32 stackSize,
                                             DWORD(OBVR_STDCALL* start)(void*),
                                             void* parameter, DWORD flags, DWORD* threadId);
OBVR_IMPORT void OBVR_STDCALL Sleep(DWORD milliseconds);

// For the hang watchdog's report: it stops the render thread for a moment,
// reads where it stands and what return addresses lie on its stack, and
// lets it go again. The thread context is winnt.h's x86 CONTEXT, spelled
// out here field by field (SDK 10.0.26100 winnt.h: ContextFlags, six debug
// registers, the 112-byte 80387 save area, four segment registers, six
// integer registers, Ebp, Eip, SegCs, EFlags, Esp, SegSs, then 512 bytes of
// extended registers - 716 bytes), because the SDK-free branch has no
// windows.h. CONTEXT_CONTROL and CONTEXT_INTEGER carry the i386 flag.
constexpr DWORD CONTEXT_CONTROL = 0x00010001;
constexpr DWORD CONTEXT_INTEGER = 0x00010002;
constexpr DWORD THREAD_SUSPEND_RESUME = 0x0002;
constexpr DWORD THREAD_GET_CONTEXT = 0x0008;
constexpr DWORD THREAD_QUERY_INFORMATION = 0x0040;
constexpr DWORD PAGE_NOACCESS = 0x01;
constexpr DWORD PAGE_GUARD = 0x100;
struct ThreadContext;
struct MemoryBasicInfo;
OBVR_IMPORT DWORD OBVR_STDCALL GetCurrentThreadId();
OBVR_IMPORT HANDLE OBVR_STDCALL OpenThread(DWORD access, BOOL inherit, DWORD threadId);
OBVR_IMPORT DWORD OBVR_STDCALL SuspendThread(HANDLE thread);
OBVR_IMPORT DWORD OBVR_STDCALL ResumeThread(HANDLE thread);
OBVR_IMPORT BOOL OBVR_STDCALL GetThreadContext(HANDLE thread, ThreadContext* context);
OBVR_IMPORT UInt32 OBVR_STDCALL VirtualQuery(const void* address, MemoryBasicInfo* info,
                                             UInt32 length);
OBVR_IMPORT void OBVR_STDCALL OutputDebugStringA(const char* text);
// A remembered object's bytes are asked for by reading them (ReadOwnMemory
// below, game/RefMemory.cpp): the system copies them out or fails, with no
// exception raised in this process and no scan of the region around them.
// The render sampler reads another module's code (render/RenderSampler.cpp)
// and the grass settings their names (game/GrassSettings.cpp) the same way:
// OBVR asks no IsBadReadPtr, whose caught fault the crash loggers' vectored
// handlers see first (docs/flicker-inventory.md X-1).
OBVR_IMPORT BOOL OBVR_STDCALL ReadProcessMemory(HANDLE process, const void* address, void* buffer, UInt32 bytes,
                                                UInt32* bytesRead);
OBVR_IMPORT DWORD OBVR_STDCALL GetPrivateProfileStringA(const char* section, const char* key, const char* defaultValue, char* buffer, DWORD size, const char* fileName);

// For writing Oblivion's own render resolution, which a headset wants square
// and a monitor wants wide. The game reads its INI once, at startup, so a
// change made here takes effect on the next run - which is stated in the log
// rather than hoped to be noticed.
OBVR_IMPORT BOOL OBVR_STDCALL WritePrivateProfileStringA(const char* section, const char* key, const char* value, const char* fileName);
OBVR_IMPORT DWORD OBVR_STDCALL GetEnvironmentVariableA(const char* name, char* buffer, DWORD size);
OBVR_IMPORT DWORD OBVR_STDCALL GetModuleFileNameA(HMODULE module, char* fileName, DWORD size);
OBVR_IMPORT DWORD OBVR_STDCALL GetFileAttributesA(const char* fileName);

// For asking OBVR.ini whether it changed before reading it again. The
// structure is WIN32_FILE_ATTRIBUTE_DATA spelled out: attributes, three
// FILETIMEs of two 32-bit halves each, then the size's high and low halves -
// 36 bytes, which the SDK branch checks against the real type below.
struct FileTimeHalves {
	DWORD low;
	DWORD high;
};
struct FileAttributeData {
	DWORD attributes;
	FileTimeHalves creation;
	FileTimeHalves lastAccess;
	FileTimeHalves lastWrite;
	DWORD sizeHigh;
	DWORD sizeLow;
};
constexpr int GetFileExInfoStandard = 0;
OBVR_IMPORT BOOL OBVR_STDCALL GetFileAttributesExA(const char* fileName, int infoLevel,
                                                   FileAttributeData* info);

// For the frame time the position smoothing needs. A high resolution counter
// rather than GetTickCount, whose resolution of 10 to 16 ms is of the same
// order as a frame itself.
//
// The counter is a 64-bit value, declared here as two 32-bit halves so that
// this header needs no 64-bit integer type of its own. x86 is little endian,
// so the low half comes first.
struct LargeInteger {
	UInt32 low;
	SInt32 high;
};

OBVR_IMPORT BOOL OBVR_STDCALL QueryPerformanceCounter(LargeInteger* count);
OBVR_IMPORT BOOL OBVR_STDCALL QueryPerformanceFrequency(LargeInteger* frequency);

// For the OpenVR backend. openvr_api.dll is loaded at runtime rather than
// linked, so that OBVR still loads without SteamVR installed.
//
// GetProcAddress returns void* here instead of FARPROC. The call site casts
// to the concrete function pointer anyway, and replicating FARPROC would be
// one more declaration for no gain.
OBVR_IMPORT HMODULE OBVR_STDCALL LoadLibraryA(const char* fileName);

// For checking whether Oblivion has already loaded d3d9.dll, which decides
// which of the two ways into its resolution is still open.
OBVR_IMPORT HMODULE OBVR_STDCALL GetModuleHandleA(const char* moduleName);

// For naming whoever else wrote into the Direct3D factory's method table.
// The module is asked for by address, because a pointer found in a shared
// slot says nothing about itself until it is placed in a file on disk.
constexpr DWORD GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT = 0x00000002;
constexpr DWORD GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS = 0x00000004;
OBVR_IMPORT BOOL OBVR_STDCALL GetModuleHandleExA(DWORD flags, const char* name, HMODULE* module);
OBVR_IMPORT void* OBVR_STDCALL GetProcAddress(HMODULE module, const char* name);
OBVR_IMPORT BOOL OBVR_STDCALL FreeLibrary(HMODULE module);

// From user32.dll, for the recenter key. This is the only import outside
// kernel32 and msvcrt, and it is a deliberate trade: the alternative would be
// to read Oblivion's own input state, which would mean one more reverse
// engineered address to keep correct. user32 is loaded in every GUI process,
// so it costs nothing at runtime.
OBVR_IMPORT short OBVR_STDCALL GetAsyncKeyState(int virtualKey);
OBVR_IMPORT void* OBVR_STDCALL GetForegroundWindow();
OBVR_IMPORT DWORD OBVR_STDCALL GetWindowThreadProcessId(void* window, DWORD* processId);
OBVR_IMPORT DWORD OBVR_STDCALL GetCurrentProcessId();

// From winmm.dll, for OBVR's own wave files (the slap, game/GameSound.h):
// a plain file played once, asynchronously, through the system mixer.
OBVR_IMPORT BOOL OBVR_STDCALL PlaySoundA(const char* sound, HMODULE module, DWORD flags);
#define SND_ASYNC 0x0001
#define SND_NODEFAULT 0x0002
#define SND_LOOP 0x0008
#define SND_FILENAME 0x00020000

// For the hand-tracked mode: the controllers drive the game through the
// keys and mouse buttons the player has bound, injected the way the input
// harness injects them - keybd_event with a scan code, which DirectInput
// on modern Windows is fed from (measured: the harness's cursor probe
// follows injected movement). The constants are winuser.h's.
constexpr DWORD KEYEVENTF_KEYUP = 0x0002;
constexpr DWORD KEYEVENTF_SCANCODE = 0x0008;
constexpr DWORD KEYEVENTF_EXTENDEDKEY = 0x0001;
constexpr DWORD MOUSEEVENTF_MOVE = 0x0001;
constexpr DWORD MOUSEEVENTF_LEFTDOWN = 0x0002;
constexpr DWORD MOUSEEVENTF_LEFTUP = 0x0004;
constexpr DWORD MOUSEEVENTF_RIGHTDOWN = 0x0008;
constexpr DWORD MOUSEEVENTF_RIGHTUP = 0x0010;
constexpr DWORD MOUSEEVENTF_WHEEL = 0x0800;
constexpr int WHEEL_DELTA = 120;
constexpr UInt32 MAPVK_VK_TO_VSC = 0;
OBVR_IMPORT void OBVR_STDCALL keybd_event(UInt8 virtualKey, UInt8 scanCode, DWORD flags,
                                          UInt32 extraInfo);
OBVR_IMPORT void OBVR_STDCALL mouse_event(DWORD flags, DWORD dx, DWORD dy, DWORD data,
                                          UInt32 extraInfo);
OBVR_IMPORT UInt32 OBVR_STDCALL MapVirtualKeyA(UInt32 code, UInt32 mapType);

// For sizing Oblivion's window when the fullscreen flag is cleared.
//
// This is not an extra: in exclusive fullscreen Direct3D sizes the game's
// window itself, so Oblivion never had to. Windowed, that stops happening and
// the window keeps whatever it was created with - 320x240, as DXVK reported
// when it built the swapchain behind a 3200x3200 back buffer. The mouse was
// mapped against that, and the device was eventually lost.
//
// RECT is spelled out here because the SDK-free branch has no windows.h. Its
// four LONGs are the same four fields in the same order either way.
struct WindowRect {
	SInt32 left;
	SInt32 top;
	SInt32 right;
	SInt32 bottom;
};

OBVR_IMPORT BOOL OBVR_STDCALL GetWindowRect(void* window, WindowRect* rect);
OBVR_IMPORT BOOL OBVR_STDCALL GetClientRect(void* window, WindowRect* rect);
OBVR_IMPORT BOOL OBVR_STDCALL SetWindowPos(void* window, void* insertAfter, int x, int y,
                                           int width, int height, UInt32 flags);

// From msvcrt.dll. Deliberately sin/cos rather than sinf/cosf: the float
// variants are missing from older msvcrt revisions, the double ones are
// present everywhere.
extern "C" int __cdecl _snprintf(char* buffer, unsigned int count, const char* format, ...);
extern "C" double __cdecl atof(const char* text);
extern "C" double __cdecl sin(double value);
extern "C" double __cdecl cos(double value);

#else

#include <windows.h>
#include <mmsystem.h>

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

inline HANDLE InvalidHandle() { return INVALID_HANDLE_VALUE; }

#endif

// One reading of the high resolution counter, and its frequency, regardless
// of which branch above supplied the import.
//
// The Windows SDK spells the argument LARGE_INTEGER while the SDK-free branch
// spells it LargeInteger. Both are two 32-bit halves in the same order, so the
// generated code is identical and only the name differs - which is exactly
// what these two wrappers hide, so that callers need no #if of their own.
#if defined(OBVR_NO_WINSDK)

inline long long ReadPerformanceCounter() {
	LargeInteger value{0, 0};
	QueryPerformanceCounter(&value);
	return (static_cast<long long>(value.high) << 32) | value.low;
}

inline long long ReadPerformanceFrequency() {
	LargeInteger value{0, 0};
	QueryPerformanceFrequency(&value);
	return (static_cast<long long>(value.high) << 32) | value.low;
}

#else

inline long long ReadPerformanceCounter() {
	LARGE_INTEGER value{};
	QueryPerformanceCounter(&value);
	return value.QuadPart;
}

inline long long ReadPerformanceFrequency() {
	LARGE_INTEGER value{};
	QueryPerformanceFrequency(&value);
	return value.QuadPart;
}

#endif

// A file's last write time and size, as one 64-bit value each, regardless of
// which branch supplied the import. False when the file is not there or
// cannot be asked - the caller decides what that means.
#if defined(OBVR_NO_WINSDK)

inline bool ReadFileStamp(const char* path, UInt64& lastWrite, UInt64& size) {
	FileAttributeData data{};
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data)) {
		return false;
	}
	lastWrite = (static_cast<UInt64>(data.lastWrite.high) << 32) | data.lastWrite.low;
	size = (static_cast<UInt64>(data.sizeHigh) << 32) | data.sizeLow;
	return true;
}

#else

static_assert(sizeof(WIN32_FILE_ATTRIBUTE_DATA) == 36,
              "WIN32_FILE_ATTRIBUTE_DATA is 36 bytes, as FileAttributeData spells it");

inline bool ReadFileStamp(const char* path, UInt64& lastWrite, UInt64& size) {
	WIN32_FILE_ATTRIBUTE_DATA data{};
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data)) {
		return false;
	}
	lastWrite = (static_cast<UInt64>(data.ftLastWriteTime.dwHighDateTime) << 32) |
	            data.ftLastWriteTime.dwLowDateTime;
	size = (static_cast<UInt64>(data.nFileSizeHigh) << 32) | data.nFileSizeLow;
	return true;
}

#endif

// For the log archive (core/LogArchiveLogic.h): a file's last write in local
// time, the local time now (the profiler's folder names), a copy, and the
// names in a folder. Both branches answer the same way.
#if defined(OBVR_NO_WINSDK)

OBVR_IMPORT BOOL OBVR_STDCALL FileTimeToLocalFileTime(const FileTimeHalves* fileTime, FileTimeHalves* localTime);
// For the name of a capture's folder (perf/ProfileLogic.h): the time now.
OBVR_IMPORT void OBVR_STDCALL GetSystemTimeAsFileTime(FileTimeHalves* systemTime);
OBVR_IMPORT BOOL OBVR_STDCALL CopyFileA(const char* existingName, const char* newName, BOOL failIfExists);
// WIN32_FIND_DATAA spelled out: attributes, three FILETIMEs, the size's two
// halves, two reserved DWORDs, the name (MAX_PATH) and the 8.3 name - 320
// bytes with its padding, which the SDK branch checks against the real type.
struct FindData {
	DWORD attributes;
	FileTimeHalves creation;
	FileTimeHalves lastAccess;
	FileTimeHalves lastWrite;
	DWORD sizeHigh;
	DWORD sizeLow;
	DWORD reserved0;
	DWORD reserved1;
	char fileName[260];
	char alternateFileName[14];
};
static_assert(sizeof(FindData) == 320, "FindData is WIN32_FIND_DATAA's 320 bytes");
OBVR_IMPORT HANDLE OBVR_STDCALL FindFirstFileA(const char* pattern, FindData* data);
OBVR_IMPORT BOOL OBVR_STDCALL FindNextFileA(HANDLE find, FindData* data);
OBVR_IMPORT BOOL OBVR_STDCALL FindClose(HANDLE find);

inline bool ReadLocalWriteTicks(const char* path, UInt64& ticks) {
	FileAttributeData data{};
	FileTimeHalves local{};
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data) || !FileTimeToLocalFileTime(&data.lastWrite, &local)) {
		return false;
	}
	ticks = (static_cast<UInt64>(local.high) << 32) | local.low;
	return true;
}

inline bool ReadLocalNowTicks(UInt64& ticks) {
	FileTimeHalves now{};
	FileTimeHalves local{};
	GetSystemTimeAsFileTime(&now);
	if (!FileTimeToLocalFileTime(&now, &local)) return false;
	ticks = (static_cast<UInt64>(local.high) << 32) | local.low;
	return true;
}

template <typename F>
void ForEachFileName(const char* pattern, F each) {
	FindData data{};
	HANDLE find = FindFirstFileA(pattern, &data);
	if (find == InvalidHandle()) return;
	do {
		each(static_cast<const char*>(data.fileName));
	} while (FindNextFileA(find, &data));
	FindClose(find);
}

#else

static_assert(sizeof(WIN32_FIND_DATAA) == 320, "WIN32_FIND_DATAA is 320 bytes, as FindData spells it");

inline bool ReadLocalWriteTicks(const char* path, UInt64& ticks) {
	WIN32_FILE_ATTRIBUTE_DATA data{};
	FILETIME local{};
	if (!GetFileAttributesExA(path, GetFileExInfoStandard, &data) ||
	    !FileTimeToLocalFileTime(&data.ftLastWriteTime, &local)) {
		return false;
	}
	ticks = (static_cast<UInt64>(local.dwHighDateTime) << 32) | local.dwLowDateTime;
	return true;
}

inline bool ReadLocalNowTicks(UInt64& ticks) {
	FILETIME now{};
	FILETIME local{};
	GetSystemTimeAsFileTime(&now);
	if (!FileTimeToLocalFileTime(&now, &local)) return false;
	ticks = (static_cast<UInt64>(local.dwHighDateTime) << 32) | local.dwLowDateTime;
	return true;
}

template <typename F>
void ForEachFileName(const char* pattern, F each) {
	WIN32_FIND_DATAA data{};
	HANDLE find = FindFirstFileA(pattern, &data);
	if (find == INVALID_HANDLE_VALUE) return;
	do {
		each(static_cast<const char*>(data.cFileName));
	} while (FindNextFileA(find, &data));
	FindClose(find);
}

#endif

// The render thread's registers and one region of its stack, for the hang
// watchdog's report. Spelled out once for both branches: the x86 CONTEXT of
// winnt.h (SDK 10.0.26100) is ContextFlags, six debug registers, the
// 112-byte 80387 save area, four segment registers, six integer registers,
// Ebp, Eip, SegCs, EFlags, Esp, SegSs and 512 bytes of extended registers -
// 716 bytes - and MEMORY_BASIC_INFORMATION is seven 32-bit fields. The SDK
// branch checks both against the real types below.
struct ThreadContext {
	DWORD contextFlags;
	DWORD dr0, dr1, dr2, dr3, dr6, dr7;
	DWORD floatSave[28];
	DWORD segGs, segFs, segEs, segDs;
	DWORD edi, esi, ebx, edx, ecx, eax;
	DWORD ebp;
	DWORD eip;
	DWORD segCs;
	DWORD eflags;
	DWORD esp;
	DWORD segSs;
	UInt8 extendedRegisters[512];
};
static_assert(sizeof(ThreadContext) == 716, "x86 CONTEXT is 716 bytes");

struct MemoryBasicInfo {
	void* baseAddress;
	void* allocationBase;
	DWORD allocationProtect;
	UInt32 regionSize;
	DWORD state;
	DWORD protect;
	DWORD type;
};
static_assert(sizeof(MemoryBasicInfo) == 28, "x86 MEMORY_BASIC_INFORMATION is 28 bytes");

#if defined(OBVR_NO_WINSDK)

inline bool ReadThreadContext(HANDLE thread, ThreadContext& context) {
	context.contextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
	return GetThreadContext(thread, &context) != 0;
}

inline bool QueryMemory(const void* address, MemoryBasicInfo& info) {
	return VirtualQuery(address, &info, sizeof(info)) == sizeof(info);
}

inline bool ReadOwnMemory(const void* address, void* out, UInt32 bytes) {
	UInt32 read = 0;
	return ReadProcessMemory(GetCurrentProcess(), address, out, bytes, &read) != 0 && read == bytes;
}

#else

static_assert(sizeof(ThreadContext) == sizeof(CONTEXT), "ThreadContext mirrors CONTEXT");
static_assert(offsetof(ThreadContext, eip) == offsetof(CONTEXT, Eip), "Eip offset");
static_assert(offsetof(ThreadContext, esp) == offsetof(CONTEXT, Esp), "Esp offset");
static_assert(offsetof(ThreadContext, ebp) == offsetof(CONTEXT, Ebp), "Ebp offset");
static_assert(sizeof(MemoryBasicInfo) == sizeof(MEMORY_BASIC_INFORMATION),
              "MemoryBasicInfo mirrors MEMORY_BASIC_INFORMATION");
static_assert(offsetof(MemoryBasicInfo, protect) == offsetof(MEMORY_BASIC_INFORMATION, Protect),
              "Protect offset");

inline bool ReadThreadContext(HANDLE thread, ThreadContext& context) {
	CONTEXT* real = reinterpret_cast<CONTEXT*>(&context);
	real->ContextFlags = CONTEXT_CONTROL | CONTEXT_INTEGER;
	return GetThreadContext(thread, real) != 0;
}

inline bool QueryMemory(const void* address, MemoryBasicInfo& info) {
	return VirtualQuery(address, reinterpret_cast<MEMORY_BASIC_INFORMATION*>(&info),
	                    sizeof(info)) == sizeof(info);
}

inline bool ReadOwnMemory(const void* address, void* out, UInt32 bytes) {
	SIZE_T read = 0;
	return ReadProcessMemory(GetCurrentProcess(), address, out, bytes, &read) != 0 && read == bytes;
}

#endif

// The crash handler's view of an exception (core/CrashHandler.cpp): x86
// EXCEPTION_RECORD (winnt.h: code, flags, the next record, the address, the
// parameter count, fifteen ULONG_PTR parameters - 80 bytes) and
// EXCEPTION_POINTERS (the record and the CONTEXT). Spelled out once for both
// branches, checked against the SDK's types in its branch.
struct ExceptionRecordMin {
	DWORD code;
	DWORD flags;
	ExceptionRecordMin* next;
	void* address;
	DWORD numberParameters;
	UInt32 information[15];
};
static_assert(sizeof(ExceptionRecordMin) == 80, "x86 EXCEPTION_RECORD is 80 bytes");

struct ExceptionPointersMin {
	ExceptionRecordMin* record;
	ThreadContext* context;
};

using ExceptionFilterFn = long(__stdcall*)(ExceptionPointersMin* pointers);

#if defined(OBVR_NO_WINSDK)

OBVR_IMPORT void* OBVR_STDCALL SetUnhandledExceptionFilter(void* filter);

// Sets `filter` as the process's unhandled exception filter and answers the
// one it replaced (null when none was set).
inline ExceptionFilterFn InstallUnhandledFilter(ExceptionFilterFn filter) {
	return reinterpret_cast<ExceptionFilterFn>(SetUnhandledExceptionFilter(reinterpret_cast<void*>(filter)));
}

#else

static_assert(sizeof(ExceptionRecordMin) == sizeof(EXCEPTION_RECORD), "ExceptionRecordMin mirrors EXCEPTION_RECORD");
static_assert(offsetof(ExceptionRecordMin, information) == offsetof(EXCEPTION_RECORD, ExceptionInformation),
              "ExceptionInformation offset");
static_assert(sizeof(ExceptionPointersMin) == sizeof(EXCEPTION_POINTERS), "ExceptionPointersMin mirrors EXCEPTION_POINTERS");

inline ExceptionFilterFn InstallUnhandledFilter(ExceptionFilterFn filter) {
	return reinterpret_cast<ExceptionFilterFn>(
		SetUnhandledExceptionFilter(reinterpret_cast<LPTOP_LEVEL_EXCEPTION_FILTER>(filter)));
}

#endif
