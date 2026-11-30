#include "platform/MicLevel.h"

#include <atomic>
#include <cstring>

#include "core/Log.h"
#include "game/MouthEnvelopeLogic.h"
#include "platform/MicLevelLogic.h"
#include "platform/Win32Min.h"

namespace obvr::platform {
namespace {

// After the last frame that wanted it (MicLevelLogic.h StepMicWant).
constexpr float kLingerSeconds = 5.0f;
// The thread's look at the device: WASAPI's shared mode hands blocks of about
// 10 ms; the device keeps 200 ms (REFERENCE_TIME, 100 ns units), so a late
// look loses nothing.
constexpr UInt32 kPollMs = 10;
constexpr long long kBufferHns = 2000000;
constexpr UInt32 kWaitSliceMs = 50;

// combaseapi.h, mmdeviceapi.h, audioclient.h, wtypes.h.
constexpr UInt32 kClsctxAll = 0x17;
constexpr UInt32 kCoinitMultithreaded = 0;
constexpr UInt32 kDataFlowCapture = 1;  // eCapture
constexpr UInt32 kRoleConsole = 0;      // eConsole: the default recording device
constexpr UInt32 kStgmRead = 0;
constexpr UInt32 kBufferFlagSilent = 0x2;  // AUDCLNT_BUFFERFLAGS_SILENT
constexpr long kBufferEmpty = 0x08890001;  // AUDCLNT_S_BUFFER_EMPTY
constexpr UInt16 kVtLpwstr = 31;

struct Guid {
	UInt32 a;
	UInt16 b;
	UInt16 c;
	UInt8 d[8];
};
struct PropertyKey {
	Guid fmtid;
	UInt32 pid;
};
// PROPVARIANT on x86: the type, three reserved words, then the value.
struct PropVariant {
	UInt16 vt;
	UInt16 reserved[3];
	wchar_t* text;  // VT_LPWSTR's value; the union's other members are not read
	UInt32 rest;
};
static_assert(sizeof(PropVariant) == 16, "PROPVARIANT is 16 bytes on x86");

constexpr Guid kClsidDeviceEnumerator = {0xBCDE0395, 0xE52F, 0x467C, {0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E}};
constexpr Guid kIidDeviceEnumerator = {0xA95664D2, 0x9614, 0x4F35, {0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6}};
constexpr Guid kIidAudioClient = {0x1CB9AD4C, 0xDBFA, 0x4C32, {0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2}};
constexpr Guid kIidCaptureClient = {0xC8ADBD64, 0xE71E, 0x48A0, {0xA4, 0xDE, 0x18, 0x5C, 0x39, 0x5C, 0xD3, 0x17}};
// PKEY_Device_FriendlyName (functiondiscoverykeys_devpkey.h).
constexpr PropertyKey kDeviceFriendlyName = {
	{0xA45C254E, 0xDF1C, 0x4EFD, {0x80, 0x20, 0x67, 0xD1, 0x46, 0xA8, 0x50, 0xE0}}, 14};

// The COM calls by their places in each interface's table: IUnknown 2
// Release; IMMDeviceEnumerator 4 GetDefaultAudioEndpoint; IMMDevice 3
// Activate, 4 OpenPropertyStore; IPropertyStore 5 GetValue; IAudioClient 3
// Initialize, 8 GetMixFormat, 10 Start, 11 Stop, 14 GetService;
// IAudioCaptureClient 3 GetBuffer, 4 ReleaseBuffer, 5 GetNextPacketSize.
using ReleaseFn = unsigned long(__stdcall*)(void* self);
using DefaultEndpointFn = long(__stdcall*)(void* self, UInt32 flow, UInt32 role, void** device);
using ActivateFn = long(__stdcall*)(void* self, const Guid* iid, UInt32 context, void* params, void** out);
using OpenStoreFn = long(__stdcall*)(void* self, UInt32 access, void** store);
using GetValueFn = long(__stdcall*)(void* self, const PropertyKey* key, PropVariant* out);
using InitializeFn = long(__stdcall*)(void* self, UInt32 shareMode, UInt32 flags, long long buffer, long long period,
                                      const void* format, const Guid* session);
using MixFormatFn = long(__stdcall*)(void* self, void** format);
using NoArgFn = long(__stdcall*)(void* self);
using ServiceFn = long(__stdcall*)(void* self, const Guid* iid, void** out);
using GetBufferFn = long(__stdcall*)(void* self, UInt8** data, UInt32* frames, UInt32* flags,
                                     unsigned long long* devicePosition, unsigned long long* counterPosition);
using ReleaseBufferFn = long(__stdcall*)(void* self, UInt32 frames);
using PacketSizeFn = long(__stdcall*)(void* self, UInt32* frames);

template <typename Fn>
Fn Slot(void* object, UInt32 index) {
	return reinterpret_cast<Fn>((*reinterpret_cast<void***>(object))[index]);
}

void Release(void*& object) {
	if (object != nullptr) {
		Slot<ReleaseFn>(object, 2)(object);
		object = nullptr;
	}
}

// ole32's calls, loaded by name on the microphone's thread at its first start
// (as game/GuideTrack.cpp does): OBVR links no COM library.
struct Ole {
	long(__stdcall* initialize)(void* reserved, UInt32 mode) = nullptr;
	void(__stdcall* uninitialize)() = nullptr;
	long(__stdcall* create)(const Guid* clsid, void* outer, UInt32 context, const Guid* iid, void** out) = nullptr;
	void(__stdcall* taskMemFree)(void* memory) = nullptr;
	long(__stdcall* clearVariant)(PropVariant* value) = nullptr;
	bool ok = false;
};

const Ole& OleCalls() {
	static const Ole s_ole = [] {
		Ole o;
		const HMODULE ole32 = LoadLibraryA("ole32.dll");
		if (ole32 == nullptr) {
			return o;
		}
		o.initialize = reinterpret_cast<decltype(o.initialize)>(GetProcAddress(ole32, "CoInitializeEx"));
		o.uninitialize = reinterpret_cast<decltype(o.uninitialize)>(GetProcAddress(ole32, "CoUninitialize"));
		o.create = reinterpret_cast<decltype(o.create)>(GetProcAddress(ole32, "CoCreateInstance"));
		o.taskMemFree = reinterpret_cast<decltype(o.taskMemFree)>(GetProcAddress(ole32, "CoTaskMemFree"));
		o.clearVariant = reinterpret_cast<decltype(o.clearVariant)>(GetProcAddress(ole32, "PropVariantClear"));
		o.ok = o.initialize != nullptr && o.uninitialize != nullptr && o.create != nullptr && o.taskMemFree != nullptr;
		return o;
	}();
	return s_ole;
}

// Between the game thread and the microphone's.
struct Shared {
	std::atomic<bool> wanted{false};   // the game thread: keep it open
	std::atomic<bool> running{false};  // a microphone thread is alive
	std::atomic<float> opening{0.0f};  // the microphone's thread: the mouth's opening
};

Shared& TheShared() {
	static Shared s_shared;
	return s_shared;
}

struct Capture {
	void* enumerator = nullptr;
	void* device = nullptr;
	void* client = nullptr;
	void* capture = nullptr;
	void* format = nullptr;  // the mix format, the system's memory (CoTaskMemFree)
	MicFormat fmt;
	char name[96] = "?";
};

struct OpenResult {
	const char* why = nullptr;  // null: open and started
	long hr = 0;
};

// The device's name as the system's sound settings show it, for the log (a
// wrong microphone shows there); ASCII, the rest as '?'.
void ReadDeviceName(const Ole& ole, Capture& c) {
	void* store = nullptr;
	if (Slot<OpenStoreFn>(c.device, 4)(c.device, kStgmRead, &store) < 0 || store == nullptr) {
		return;
	}
	PropVariant value{};
	if (Slot<GetValueFn>(store, 5)(store, &kDeviceFriendlyName, &value) >= 0 && value.vt == kVtLpwstr &&
	    value.text != nullptr) {
		UInt32 i = 0;
		for (; value.text[i] != 0 && i + 1 < sizeof(c.name); ++i) {
			const wchar_t ch = value.text[i];
			c.name[i] = ch >= 32 && ch < 127 ? static_cast<char>(ch) : '?';
		}
		c.name[i] = '\0';
	}
	if (ole.clearVariant != nullptr) {
		ole.clearVariant(&value);
	}
	Release(store);
}

// The default recording device opened in shared mode with its own mix
// format, and started.
OpenResult OpenCapture(const Ole& ole, Capture& c) {
	OpenResult r;
	r.hr = ole.create(&kClsidDeviceEnumerator, nullptr, kClsctxAll, &kIidDeviceEnumerator, &c.enumerator);
	if (r.hr < 0 || c.enumerator == nullptr) {
		r.why = "the system's audio devices could not be asked";
		return r;
	}
	r.hr = Slot<DefaultEndpointFn>(c.enumerator, 4)(c.enumerator, kDataFlowCapture, kRoleConsole, &c.device);
	if (r.hr < 0 || c.device == nullptr) {
		r.why = "no recording device";
		return r;
	}
	ReadDeviceName(ole, c);
	r.hr = Slot<ActivateFn>(c.device, 3)(c.device, &kIidAudioClient, kClsctxAll, nullptr, &c.client);
	if (r.hr < 0 || c.client == nullptr) {
		r.why = "the recording device gave no audio client";
		return r;
	}
	r.hr = Slot<MixFormatFn>(c.client, 8)(c.client, &c.format);
	if (r.hr < 0 || c.format == nullptr) {
		r.why = "the recording device has no format";
		return r;
	}
	const auto* bytes = static_cast<const UInt8*>(c.format);
	UInt16 extra = 0;
	std::memcpy(&extra, bytes + 16, 2);
	c.fmt = ReadMicFormat(bytes, 18u + extra);
	if (!MicFormatUsable(c.fmt)) {
		r.why = "the recording device's samples are of a kind this cannot read";
		return r;
	}
	r.hr = Slot<InitializeFn>(c.client, 3)(c.client, 0, 0, kBufferHns, 0, c.format, nullptr);
	if (r.hr < 0) {
		r.why = "the recording device refused to open";
		return r;
	}
	r.hr = Slot<ServiceFn>(c.client, 14)(c.client, &kIidCaptureClient, &c.capture);
	if (r.hr < 0 || c.capture == nullptr) {
		r.why = "the recording device gave no capture";
		return r;
	}
	r.hr = Slot<NoArgFn>(c.client, 10)(c.client);
	if (r.hr < 0) {
		r.why = "the recording device refused to start";
		return r;
	}
	return r;
}

void CloseCapture(const Ole& ole, Capture& c) {
	if (c.client != nullptr) {
		Slot<NoArgFn>(c.client, 11)(c.client);  // Stop: refused harmlessly when it never started
	}
	Release(c.capture);
	Release(c.client);
	if (c.format != nullptr && ole.taskMemFree != nullptr) {
		ole.taskMemFree(c.format);
	}
	c.format = nullptr;
	Release(c.device);
	Release(c.enumerator);
}

// What one listening heard, for the line at its end.
struct Heard {
	game::MouthEnvelope envelope;
	game::MouthEnvelopeTuning tuning;
	UInt32 blocks = 0;
	UInt32 openBlocks = 0;
	float loudestDb = -120.0f;
};

// Every block waiting: its level, the envelope, the opening handed to the
// game thread. False when the device failed (it went away, was unplugged).
bool Drain(Capture& c, Heard& h, long& hr) {
	for (UInt32 guard = 0; guard < 64; ++guard) {
		UInt32 packet = 0;
		hr = Slot<PacketSizeFn>(c.capture, 5)(c.capture, &packet);
		if (hr < 0) {
			return false;
		}
		if (packet == 0) {
			return true;
		}
		UInt8* data = nullptr;
		UInt32 frames = 0;
		UInt32 flags = 0;
		hr = Slot<GetBufferFn>(c.capture, 3)(c.capture, &data, &frames, &flags, nullptr, nullptr);
		if (hr < 0) {
			return false;
		}
		if (hr == kBufferEmpty) {
			return true;
		}
		const float db = MicBlockLevelDb(data, frames, c.fmt, (flags & kBufferFlagSilent) != 0);
		Slot<ReleaseBufferFn>(c.capture, 4)(c.capture, frames);
		const float seconds = static_cast<float>(frames) / static_cast<float>(c.fmt.rate);
		const float opening = game::StepMouthEnvelope(h.envelope, db, seconds, h.tuning);
		TheShared().opening.store(opening, std::memory_order_relaxed);
		++h.blocks;
		h.openBlocks += opening > 0.05f ? 1u : 0u;
		h.loudestDb = db > h.loudestDb ? db : h.loudestDb;
	}
	return true;
}

// Listens until the mirror no longer wants the microphone (true) or the
// device fails (false); one line at the start and one at the end.
bool ListenUntilDone(Capture& c) {
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	const long long start = ReadPerformanceCounter();
	OBVR_LOG("Microphone: listening to \"%s\" (%u Hz, %u channel(s), %s) for the mouth in the mirror - only how loud "
	         "it is, nothing of it is kept",
	         c.name, c.fmt.rate, c.fmt.channels, MicSampleKindName(c.fmt.kind));
	Heard h;
	long hr = 0;
	bool ok = true;
	while (TheShared().wanted.load(std::memory_order_acquire)) {
		ok = Drain(c, h, hr);
		if (!ok) {
			break;
		}
		Sleep(kPollMs);
	}
	TheShared().opening.store(0.0f, std::memory_order_relaxed);
	const double seconds =
		ticksPerSecond > 0 ? static_cast<double>(ReadPerformanceCounter() - start) / static_cast<double>(ticksPerSecond)
		                   : 0.0;
	OBVR_LOG("Microphone: closed after %.1f s%s (0x%08X) - %u block(s), the mouth open in %u (%.0f %%), the loudest "
	         "%.0f dB, the room at %.0f dB",
	         seconds, ok ? "" : ", the device failed", static_cast<unsigned>(hr), h.blocks, h.openBlocks,
	         h.blocks > 0 ? 100.0 * h.openBlocks / h.blocks : 0.0, static_cast<double>(h.loudestDb),
	         static_cast<double>(h.envelope.floorDb));
	return ok;
}

// A wait that ends early once the mirror no longer wants the microphone.
void WaitWhileWanted(UInt32 ms) {
	for (UInt32 waited = 0; waited < ms && TheShared().wanted.load(std::memory_order_acquire); waited += kWaitSliceMs) {
		Sleep(kWaitSliceMs);
	}
}

DWORD __stdcall MicMain(void*) {
	Shared& sh = TheShared();
	const Ole& ole = OleCalls();
	const long init = ole.ok ? ole.initialize(nullptr, kCoinitMultithreaded) : -1;
	UInt32 failures = 0;
	const char* said = nullptr;
	while (sh.wanted.load(std::memory_order_acquire)) {
		Capture c;
		OpenResult r;
		if (!ole.ok) {
			r.why = "ole32's calls were not found";
		} else if (init < 0) {
			r.why = "COM could not start on the microphone's thread";
			r.hr = init;
		} else {
			r = OpenCapture(ole, c);
		}
		const bool listened = r.why == nullptr && ListenUntilDone(c);
		CloseCapture(ole, c);
		if (listened) {
			failures = 0;
			said = nullptr;
			continue;
		}
		++failures;
		if (r.why != nullptr && r.why != said) {
			said = r.why;
			OBVR_LOG("Microphone: none to listen to - %s (0x%08X); the mouth in the mirror stays shut, tried again "
			         "while the mirror is up",
			         r.why, static_cast<unsigned>(r.hr));
		}
		WaitWhileWanted(MicRetryMs(failures));
	}
	sh.opening.store(0.0f, std::memory_order_relaxed);
	if (init >= 0) {
		ole.uninitialize();  // S_OK and S_FALSE each want one
	}
	sh.running.store(false, std::memory_order_release);
	return 0;
}

}  // namespace

void WantMicrophone(bool wanted) {
	static MicWantState s_want;
	static long long s_lastTicks = 0;
	static bool s_threadRefusedSaid = false;
	if (!wanted && !s_want.open) {
		s_lastTicks = 0;  // never opened, or closed: nothing to time, no clock read
		return;
	}
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	const long long now = ReadPerformanceCounter();
	const float seconds = s_lastTicks != 0 && ticksPerSecond > 0
	                          ? static_cast<float>(static_cast<double>(now - s_lastTicks) / static_cast<double>(ticksPerSecond))
	                          : 0.0f;
	s_lastTicks = now;
	const bool open = StepMicWant(s_want, wanted, seconds, kLingerSeconds);
	Shared& sh = TheShared();
	sh.wanted.store(open, std::memory_order_release);
	if (!open || sh.running.load(std::memory_order_acquire)) {
		return;
	}
	// A thread that just saw `wanted` false may still be ending: it clears
	// `running` as its last step, and the next frame starts a new one.
	sh.running.store(true, std::memory_order_release);
	HANDLE thread = CreateThread(nullptr, 0, &MicMain, nullptr, 0, nullptr);
	if (thread == nullptr) {
		sh.running.store(false, std::memory_order_release);
		if (!s_threadRefusedSaid) {
			s_threadRefusedSaid = true;
			OBVR_LOG("Microphone: its thread could not be started - the mouth in the mirror stays shut");
		}
		return;
	}
	CloseHandle(thread);
}

float MicrophoneMouthOpening() { return TheShared().opening.load(std::memory_order_relaxed); }

}  // namespace obvr::platform
