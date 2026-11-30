#include "game/HeldNameHook.h"

#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/AimAtSource.h"
#include "game/GameAddresses.h"
#include "game/HeldNameLogic.h"
#include "game/NearbyItems.h"
#include "game/QuickKeys.h"
#include "game/RefFingerprint.h"
#include "game/TakeItem.h"
#include "game/WorldPickTrampoline.h"
#include "platform/Win32Min.h"

namespace obvr::game {
namespace {

// HUDInfoMenu's info update: builds the name, value, weight and owner lines
// for a reference and writes it to crosshairRef (cdecl: ref, outOfReach,
// refresh; nonzero when the element took it) [read, 0x005A4980]. The world
// pick 0x005806D0 calls it once a frame at 0x00580B60 with what its ray hit
// - `push ecx; push esi; call 005A4980; add esp, 0Ch` - after it has written
// the activation's target to InterfaceManager+0xC8, which stays its own.
// Kept here rather than in GameAddresses.h (at its size limit).
constexpr UInt32 kHudInfoUpdate = 0x005A4980;
constexpr UInt32 kHookPickInfoCall = 0x00580B60;
// The call's bytes as read from Oblivion.exe 1.2.0.416 at 0x00580B60:
// call 0x005A4980 (0x00580B65 + 0x00023E1B).
constexpr UInt8 kPickInfoCallBytes[5] = {0xE8, 0x1B, 0x3E, 0x02, 0x00};

struct HookState {
	bool installed = false;
	InfoCallState call;
	RefFingerprint heldPrint;
	UInt32 given = 0;           // HeldNameGiven
	InfoCallSource lastSource = InfoCallSource::Pick;
	HeldNameVerdict lastVerdict = HeldNameVerdict::Off;
	UInt32 lastRef = 0;
	UInt32 lines = 60;
	long long lastTicks = 0;
};

HookState& State() {
	static HookState s;
	return s;
}

UInt32 ReadWord(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

// Seconds since the last call, held to a quarter second (the pick does not
// run behind a menu).
float CallSeconds(HookState& s) {
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	const long long now = ReadPerformanceCounter();
	float dt = 0.0f;
	if (s.lastTicks != 0 && ticksPerSecond > 0) {
		dt = static_cast<float>(static_cast<double>(now - s.lastTicks) / static_cast<double>(ticksPerSecond));
		dt = dt > 0.25f ? 0.25f : (dt > 0.0f ? dt : 0.0f);
	}
	s.lastTicks = now;
	return dt;
}

HeldNameInput ReadHold() {
	const Config& config = GetConfig();
	HeldNameInput in;
	in.enabled = config.fullVrMode && config.hands.handHud.heldName;
	in.holding = PlayerHoldsGrab();
	in.heldRef = in.holding ? GrabbedRef() : 0;
	if (in.heldRef != 0) {
		in.formType = RefBaseFormType(in.heldRef);
		in.carriableLight = in.formType == 0x1A && RefIsTorch(in.heldRef);
		in.refFlags = ReadWord(in.heldRef + addr::kFormFlagsOffset);
	}
	return in;
}

// A line when what the call is given changes, or why a hold is not named:
// a few a session, never one a frame.
void SayChange(HookState& s, const HeldNameInput& in, HeldNameVerdict verdict, const InfoCallArgs& args, UInt32 pickRef) {
	const bool sourceChanged = args.source != s.lastSource || (args.source != InfoCallSource::Pick && args.ref != s.lastRef);
	const bool refusalChanged = in.holding && verdict != s.lastVerdict && verdict != HeldNameVerdict::Shown;
	s.lastSource = args.source;
	s.lastRef = args.ref;
	s.lastVerdict = in.holding ? verdict : HeldNameVerdict::NotHolding;
	if ((!sourceChanged && !refusalChanged) || s.lines == 0) {
		return;
	}
	--s.lines;
	char name[64] = {};
	const UInt32 named = args.source != InfoCallSource::Pick ? args.ref : in.heldRef;
	const UInt32 base = mem::LooksLikeObjectAddress(named) ? RefBaseForm(named) : 0;
	if (base != 0) {
		ReadFormFullName(base, name, sizeof(name));
	}
	OBVR_LOG("Held name: the game's info is given %s %08X (\"%s\", type %02X) - the pick's own %08X; the hold %08X: %s",
	         InfoCallSourceName(args.source), args.ref, name, base != 0 ? RefBaseFormType(named) : 0u, pickRef,
	         in.heldRef, HeldNameVerdictName(verdict));
}

// The held thing's fingerprint, taken at each hold's start (HeldPrintTakenNow).
// A line when the print kept from an earlier hold at that address no longer
// matched - another thing made in its memory, or a load since - the case
// that left a held thing's row unread before 2026-11-30 (a few a session).
void TakeHeldPrint(HookState& s, const HeldNameInput& in, HeldNameVerdict verdict) {
	if (!HeldPrintTakenNow(verdict, in.heldRef, s.heldPrint.ref, RefFromWorld(s.heldPrint, CurrentWorld()),
	                       s.call.lastHeld)) {
		return;
	}
	const RefFingerprint kept = s.heldPrint;
	s.heldPrint = TakeRefFingerprint(in.heldRef);
	static UInt32 s_lines = 12;
	if (kept.ref == in.heldRef && s_lines > 0 && !RefStillThere(kept)) {
		--s_lines;
		OBVR_LOG("Held name: %08X held - its print taken anew; the one kept from an earlier hold there was %s (form "
		         "%08X, now %08X) and would have left its row unread",
		         in.heldRef, RefFromWorld(kept, CurrentWorld()) ? "another thing's" : "from before a load",
		         kept.formId, s.heldPrint.formId);
	}
}

}  // namespace

// In place of the pick's call of the info update (0x00580B60): the same
// arguments, the reference the held thing's while a hand holds one
// (game/HeldNameLogic.h, StepInfoCall).
extern "C" UInt32 __cdecl OBVR_PickInfoCall(UInt32 ref, UInt32 outOfReach, UInt32 refresh) {
	using InfoUpdateFn = UInt32(__cdecl*)(UInt32 ref, UInt32 outOfReach, UInt32 refresh);
	const auto original = reinterpret_cast<InfoUpdateFn>(kHudInfoUpdate);
	HookState& s = State();
	const HeldNameInput in = ReadHold();
	const HeldNameVerdict verdict = HeldNameVerdictFor(in);
	TakeHeldPrint(s, in, verdict);
	InfoCallFrame f;
	f.verdict = verdict;
	f.heldRef = in.heldRef;
	f.lastHeldThere = s.call.lastHeld != 0 && s.heldPrint.ref == s.call.lastHeld && RefStillThere(s.heldPrint);
	f.pickRef = ref;
	f.pickOutOfReach = (outOfReach & 0xFFu) != 0;
	f.dt = CallSeconds(s);
	const InfoCallArgs args = StepInfoCall(s.call, f);
	s.given = args.source != InfoCallSource::Pick ? args.ref : 0;
	SayChange(s, in, verdict, args, ref);
	return original(args.ref, args.outOfReach ? 1u : 0u, refresh & 0xFFu);
}

bool InstallHeldNameHook() {
	HookState& s = State();
	if (s.installed) {
		return true;
	}
	if (!mem::Verify(kHookPickInfoCall, kPickInfoCallBytes, sizeof(kPickInfoCallBytes))) {
		OBVR_LOG("Held name: the bytes at %08X are not the pick's call of the info update; held things keep "
		         "no name", kHookPickInfoCall);
		mem::ReportForeignCode("Held name", kHookPickInfoCall);
		return false;
	}
	UInt8 patch[5]{};
	const UInt32 size = BuildHudReticleUpdateCallPatch(patch, sizeof(patch), kHookPickInfoCall,
	                                                   reinterpret_cast<UInt32>(&OBVR_PickInfoCall));
	if (size != sizeof(patch) || !mem::SafeWrite(kHookPickInfoCall, patch, size)) {
		OBVR_LOG("Held name: failed to wrap the pick's info call at %08X", kHookPickInfoCall);
		return false;
	}
	s.installed = true;
	OBVR_LOG("Held name: the pick's info call at %08X goes through OBVR - a held thing gets its name",
	         kHookPickInfoCall);
	return true;
}

// Read later in the frame than the call, and on frames the pick did not run:
// only while the thing given is still the one fingerprinted and still there
// (HeldNameGivenNow) - a held weapon taken and readied is deleted meanwhile.
UInt32 HeldNameGiven() {
	HookState& s = State();
	if (s.given == 0) {
		return 0;
	}
	const UInt32 now = HeldNameGivenNow(s.given, s.heldPrint.ref, RefStillThere(s.heldPrint));
	if (now == 0) {
		if (s.lines > 0) {
			--s.lines;
			OBVR_LOG("Held name: the thing given its name (%08X) is gone - taken or deleted since the info call; "
			         "its row reads nothing of it",
			         s.given);
		}
		s.given = 0;
	}
	return now;
}

}  // namespace obvr::game
