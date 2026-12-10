#include "game/AimAtSource.h"

#include "camera/FrameLogic.h"
#include "core/AddressSpace.h"
#include "core/AroundCall.h"
#include "core/MathFns.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/CrosshairTarget.h"
#include "game/GameAddresses.h"
#include "game/PlayerAim.h"
#include "game/SpellRelease.h"

// The callbacks the stubs reach. cdecl and extern "C", as the cast hook's
// is, so the names the stubs are built against are the names the linker
// sees.
extern "C" void __cdecl OBVR_AimSourceBeforeKey(void* caster);
extern "C" void __cdecl OBVR_AimSourceBeforeFactory(void* caster);
extern "C" void __cdecl OBVR_AimSourceBeforeArrow(void* arrow);
extern "C" void __cdecl OBVR_AimSourceBeforeAttack(void* actor);
extern "C" void __cdecl OBVR_AimSourceAfterKey();
extern "C" void __cdecl OBVR_AimSourceAfterFactory();
extern "C" void __cdecl OBVR_AimSourceAfterArrow();
extern "C" void __cdecl OBVR_AimSourceAfterAttack();
extern "C" void __cdecl OBVR_AimSourceBeforeGrab(void* actor);
extern "C" void __cdecl OBVR_AimSourceAfterGrab();
extern "C" void __cdecl OBVR_AimSourceBeforeGrabHandler(void* actor);
extern "C" void __cdecl OBVR_AimSourceAfterGrabHandler();

namespace obvr::game {
namespace {

// One stub per site, each with its own slots: the return address the stub
// keeps aside and the address of the arguments it records. The stub's bytes
// carry the slots' addresses, and the slots are plain data here, never in the
// stub's own page: `pop [slot]` into the page the stub runs from is code
// writing its own page, and an x86 emulator (FEX, on an ARM headset) that
// catches such a write runs the instruction again. A pop run twice puts the
// call's first argument into the return slot - which is what a tester's
// crash on a Steam Frame reads like: executing 3F800000, the pace 1.0, on
// the first call through the attack update's stub (log of 2026-12-09;
// derived from the log and FEX's handling, not reproduced here).
struct Site {
	mem::AroundCallSlots slots;
	UInt32 returnSlot = 0;
	UInt32 argumentsSlot = 0;
	bool installed = false;
};

// The three sites. The key handler is where an NPC's attacks read the
// heading; the projectile factory is where every spell's launch rotation is
// read, whoever called for it; the generic creator's arrow constructor is
// where an arrow that did not come through the key handler is made. See
// GameAddresses.h for the run that showed the player's spell and arrow do
// not come through the handler.
Site g_key;
Site g_factory;
Site g_arrow;

// The attack update, at its three player call sites - three stubs, one
// owner: they never nest, so one token for all of them is enough for the
// restore.
Site g_attackFromInput;
Site g_attackFromPlayerA;
Site g_attackFromPlayerB;
Site g_attackOwner;

// The grab update, for the hand-tracked mode: the same rotation swap, plus
// the grab distance.
Site g_grab;
// The grab handler around it, where the grab starts: the same swap, so the
// start looks along the hand's line (kCallGrabHandler).
Site g_grabHandler;
bool g_grabWanted = false;
float g_grabDistanceUnits = 0.0f;
bool g_grabHavePoint = false;
bool g_grabStartHitValid = false;
NiPoint3 g_grabStartHit{0.0f, 0.0f, 0.0f};
NiPoint3 g_grabPoint{0.0f, 0.0f, 0.0f};
float g_grabMinUnits = 0.0f;
bool g_grabDistanceSwapped = false;
float g_grabDistanceSaved = 0.0f;
bool g_grabReported = false;
// How often the engine's grab update has run: it runs only while something
// is held, so a count that does not move after the key went down means the
// engine took nothing.
UInt32 g_grabUpdates = 0;

AimSourcePose g_pose;

// The spell's start (SetSpellOrigin): wanted and where, and the node moved
// for the factory call with the world translation it had - put back on the
// way out.
bool g_originWanted = false;
NiPoint3 g_originPoint{0.0f, 0.0f, 0.0f};
UInt32 g_originNode = 0;
float g_originSaved[3] = {0.0f, 0.0f, 0.0f};
UInt32 g_originLines = 4;

// The rotation as it was on the way in, and whether it is currently swapped.
// g_swapped is also the reentrancy guard the stubs rely on: a second entry
// while one stands - the factory inside the handler, say - is left alone
// rather than overwriting the saved values, and only the site that swapped
// puts them back on its way out (g_swapOwner).
PlayerRotation g_saved{};
bool g_swapped = false;
const Site* g_swapOwner = nullptr;

bool g_reported = false;

// The caster's magic node for the factory (kCasterMagicNodeSlot), asked the
// way the factory asks it, moved to the wanted start; the world translation
// it had is kept for RestoreSpellOrigin. Nothing when no node is answered.
void MoveSpellOrigin(void* caster) {
	if (g_originNode != 0) {
		return;
	}
	const UInt32 vtable = *reinterpret_cast<const UInt32*>(caster);
	if (!addr::IsGameVtable(vtable)) {
		return;
	}
	const UInt32 slot = *reinterpret_cast<const UInt32*>(vtable + addr::kCasterMagicNodeSlot);
	using MagicNodeFn = UInt32(__thiscall*)(void* caster);
	const UInt32 node = reinterpret_cast<MagicNodeFn>(slot)(caster);
	if (!mem::LooksLikeObjectAddress(node)) {
		if (g_originLines > 0) {
			--g_originLines;
			OBVR_LOG("Aim: the spell's start not moved - the caster's magic node (%08X through %08X) is %08X",
			         vtable + addr::kCasterMagicNodeSlot, slot, node);
		}
		return;
	}
	auto* at = reinterpret_cast<float*>(node + addr::kNodeWorldTranslateOffset);
	g_originSaved[0] = at[0];
	g_originSaved[1] = at[1];
	g_originSaved[2] = at[2];
	at[0] = g_originPoint.x;
	at[1] = g_originPoint.y;
	at[2] = g_originPoint.z;
	g_originNode = node;
	if (g_originLines > 0) {
		--g_originLines;
		const float dx = g_originPoint.x - g_originSaved[0];
		const float dy = g_originPoint.y - g_originSaved[1];
		const float dz = g_originPoint.z - g_originSaved[2];
		OBVR_LOG("Aim: the spell starts at the casting hand (%.1f %.1f %.1f) - the magic node %08X (through %08X) "
		         "stood at %.1f %.1f %.1f, %.1f units off",
		         static_cast<double>(g_originPoint.x), static_cast<double>(g_originPoint.y),
		         static_cast<double>(g_originPoint.z), node, slot, static_cast<double>(g_originSaved[0]),
		         static_cast<double>(g_originSaved[1]), static_cast<double>(g_originSaved[2]),
		         static_cast<double>(math::Sqrt(dx * dx + dy * dy + dz * dz)));
	}
}

void RestoreSpellOrigin() {
	if (g_originNode == 0) {
		return;
	}
	auto* at = reinterpret_cast<float*>(g_originNode + addr::kNodeWorldTranslateOffset);
	at[0] = g_originSaved[0];
	at[1] = g_originSaved[1];
	at[2] = g_originSaved[2];
	g_originNode = 0;
}

// Big enough for the 46-byte stub.
constexpr UInt32 kStubCapacity = 64;

// The player, on the same terms PlayerAim follows a pointer.
UInt32 PlayerAddressOrZero() {
	const UInt32 address = *reinterpret_cast<const UInt32*>(addr::kPlayerPointer);
	if (!mem::LooksLikeObjectAddress(address)) {
		return 0;
	}
	return address;
}

UInt32 ArgumentsOf(const Site& site) {
	return *reinterpret_cast<const UInt32*>(site.slots.arguments);
}

// Writes the return addresses found above the arguments to the log, nearest
// first - the callers of the call being wrapped. For the two probes.
void LogCallers(const char* what, UInt32 argumentsAddress) {
	const auto* stack = reinterpret_cast<const UInt32*>(argumentsAddress);
	int found = 0;
	for (UInt32 i = 0; i < 256 && found < 10; ++i) {
		const UInt32 value = stack[i];
		if (value < addr::kTextStart + 6 || value >= addr::kTextEnd) {
			continue;
		}
		const UInt8* preceding = reinterpret_cast<const UInt8*>(value - 6);
		if (!camera::LooksLikeReturnAddress(value, addr::kTextStart, addr::kTextEnd, preceding)) {
			continue;
		}
		OBVR_LOG("Aim source: %s caller %d at [args+%03X] = %08X", what, found, i * 4, value);
		++found;
	}
}

// Sets the player's rotation to the gaze and remembers what it was. Returns
// whether it did.
bool Swap(const Site& owner, const char* what) {
	if (g_swapped) {
		return false;
	}
	if (!ReadPlayerRotation(g_saved)) {
		return false;
	}

	// The same arithmetic the turn used, so the sign has the measurement
	// behind it: the head's turn is subtracted from the engine's heading.
	const float yaw = camera::PlayerYawForGaze(g_saved.yaw, g_pose.headYaw);
	if (!WritePlayerYaw(yaw)) {
		return false;
	}
	WritePlayerPitch(g_pose.pitch);
	g_swapped = true;
	g_swapOwner = &owner;

	if (!g_reported) {
		g_reported = true;
		OBVR_LOG("Aim: %s takes the gaze at the source - heading %.4f set to %.4f and pitch "
		         "%.4f to %.4f for the length of one engine call, the body never turned",
		         what, static_cast<double>(g_saved.yaw), static_cast<double>(yaw),
		         static_cast<double>(g_saved.pitch), static_cast<double>(g_pose.pitch));
	}
	return true;
}

bool BuildStub(Site& site, UInt32 target, UInt32 before, UInt32 after, const char* name,
               UInt32& stubAddress) {
	auto* stub = static_cast<UInt8*>(mem::AllocExecutable(kStubCapacity));
	if (stub == nullptr) {
		OBVR_LOG("Aim: no executable memory for the %s stub", name);
		return false;
	}
	site.slots.returnAddress = reinterpret_cast<UInt32>(&site.returnSlot);
	site.slots.arguments = reinterpret_cast<UInt32>(&site.argumentsSlot);

	stubAddress = reinterpret_cast<UInt32>(stub);
	const UInt32 size = mem::BuildAroundCallStub(
		stub, kStubCapacity, stubAddress, target, before, after, site.slots);
	if (size == 0) {
		OBVR_LOG("Aim: the %s stub does not fit into %u bytes", name, kStubCapacity);
		return false;
	}
	return true;
}

void InstallVtableSlot(Site& site, UInt32 slot, UInt32 target, UInt32 before, UInt32 after,
                       const char* name) {
	const UInt8 expected[4] = {static_cast<UInt8>(target & 0xFF),
	                           static_cast<UInt8>((target >> 8) & 0xFF),
	                           static_cast<UInt8>((target >> 16) & 0xFF),
	                           static_cast<UInt8>((target >> 24) & 0xFF)};
	if (!mem::Verify(slot, expected, sizeof(expected))) {
		// Another game version, or another mod there first. The slot is
		// left to whoever holds it.
		OBVR_LOG("Aim: the vtable slot at %08X does not hold %08X - %s is left as it is", slot,
		         target, name);
		return;
	}
	UInt32 stubAddress = 0;
	if (!BuildStub(site, target, before, after, name, stubAddress)) {
		return;
	}
	if (!mem::SafeWrite(slot, &stubAddress, sizeof(stubAddress))) {
		OBVR_LOG("Aim: could not write the vtable slot at %08X for %s", slot, name);
		return;
	}
	site.installed = true;
	OBVR_LOG("Aim: %s wrapped - the vtable slot at %08X goes through %08X around %08X", name,
	         slot, stubAddress, target);
}

void InstallCallSite(Site& site, UInt32 callSite, UInt32 target, UInt32 before, UInt32 after,
                     const char* name) {
	// The five bytes an untouched site holds: E8 and the displacement to the
	// function it is said to call. Anything else is another game version or
	// another mod there first, and the site is left to it.
	const UInt32 displacement = mem::CallRelativeDisplacement(callSite, target);
	const UInt8 expected[5] = {0xE8, static_cast<UInt8>(displacement & 0xFF),
	                           static_cast<UInt8>((displacement >> 8) & 0xFF),
	                           static_cast<UInt8>((displacement >> 16) & 0xFF),
	                           static_cast<UInt8>((displacement >> 24) & 0xFF)};
	if (!mem::Verify(callSite, expected, sizeof(expected))) {
		OBVR_LOG("Aim: the call at %08X is not `call %08X` - %s is left as it is", callSite,
		         target, name);
		mem::ReportForeignCode("Aim", callSite);
		return;
	}
	UInt32 stubAddress = 0;
	if (!BuildStub(site, target, before, after, name, stubAddress)) {
		return;
	}
	UInt8 patch[5];
	if (mem::BuildCallSitePatch(patch, sizeof(patch), callSite, stubAddress) != sizeof(patch) ||
	    !mem::SafeWrite(callSite, patch, sizeof(patch))) {
		OBVR_LOG("Aim: could not patch the call at %08X for %s", callSite, name);
		return;
	}
	site.installed = true;
	OBVR_LOG("Aim: %s wrapped - the call at %08X goes through %08X around %08X", name, callSite,
	         stubAddress, target);
}

// Sets the player's rotation to the given one and remembers what it was -
// Swap with the rotation handed in rather than taken from the gaze.
bool SwapTo(const Site& owner, float rotZ, float rotX) {
	if (g_swapped || !ReadPlayerRotation(g_saved)) {
		return false;
	}
	if (!WritePlayerYaw(rotZ)) {
		return false;
	}
	WritePlayerPitch(rotX);
	g_swapped = true;
	g_swapOwner = &owner;
	return true;
}

// Where the grab's start casts its ray from: the first-person camera node's
// world translation (kFirstPersonCameraNodePointer).
bool ReadGrabRayOrigin(NiPoint3& origin) {
	const UInt32 node = *reinterpret_cast<const UInt32*>(addr::kFirstPersonCameraNodePointer);
	if (!mem::LooksLikeObjectAddress(node)) {
		return false;
	}
	const auto* at = reinterpret_cast<const float*>(node + addr::kNodeWorldTranslateOffset);
	origin = NiPoint3{at[0], at[1], at[2]};
	return true;
}

}  // namespace

void InstallAimAtSource() {
	InstallVtableSlot(g_key, addr::kPlayerCasterVtableKeyHandlerSlot, addr::kAnimationKeyHandler,
	                  reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeKey),
	                  reinterpret_cast<UInt32>(&OBVR_AimSourceAfterKey),
	                  "the player's animation-key handler");
	InstallCallSite(g_factory, addr::kCallMagicProjectileFactory, addr::kMagicProjectileFactory,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeFactory),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterFactory),
	                "the magic projectile factory");
	InstallCallSite(g_arrow, addr::kCallArrowProjectileCreatorConstructor,
	                addr::kArrowProjectileCreatorConstructor,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeArrow),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterArrow),
	                "the generic creator's arrow constructor probe");
	InstallCallSite(g_attackFromInput, addr::kCallAttackUpdateFromInput, addr::kAttackUpdate,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeAttack),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterAttack),
	                "the attack update from the input handler");
	InstallCallSite(g_attackFromPlayerA, addr::kCallAttackUpdateFromPlayerA, addr::kAttackUpdate,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeAttack),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterAttack),
	                "the attack update from the player (A)");
	InstallCallSite(g_attackFromPlayerB, addr::kCallAttackUpdateFromPlayerB, addr::kAttackUpdate,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeAttack),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterAttack),
	                "the attack update from the player (B)");
	InstallCallSite(g_grab, addr::kCallGrabUpdate, addr::kGrabUpdate,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeGrab),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterGrab),
	                "the grab update from the grab handler");
	InstallCallSite(g_grabHandler, addr::kCallGrabHandler, addr::kGrabHandler,
	                reinterpret_cast<UInt32>(&OBVR_AimSourceBeforeGrabHandler),
	                reinterpret_cast<UInt32>(&OBVR_AimSourceAfterGrabHandler),
	                "the grab handler from the player's input");
	// The spell's release in the same animation update (game/SpellRelease.h).
	InstallSpellRelease();
}

UInt32 GrabUpdateCount() { return g_grabUpdates; }

bool PlayerHoldsGrab() {
	const UInt32 player = PlayerAddressOrZero();
	return player != 0 &&
	       *reinterpret_cast<const UInt32*>(player + addr::kPlayerGrabModeOffset) != 0;
}

bool GrabStartHit(NiPoint3& hit) {
	if (!g_grabStartHitValid) {
		return false;
	}
	hit = g_grabStartHit;
	return true;
}

void SetGrabAtHand(bool wanted, float distanceUnits, bool havePoint, const NiPoint3& point,
                   float minUnits) {
	if (!wanted) {
		g_grabStartHitValid = false;
	}
	g_grabWanted = wanted;
	g_grabDistanceUnits = distanceUnits;
	g_grabHavePoint = havePoint;
	g_grabPoint = point;
	g_grabMinUnits = minUnits;
}

// The attack update from the input handler decides whether the turn
// machinery stands down: it is the call every frame of the player.s attack
// goes through, and the one whose absence would leave nothing covering the
// bow and the swing.
bool AimAtSourceInstalled() { return g_attackFromInput.installed; }

void SetAimSourcePose(const AimSourcePose& pose) { g_pose = pose; }

void SetSpellOrigin(bool wanted, const NiPoint3& point) {
	g_originWanted = wanted;
	g_originPoint = point;
}

}  // namespace obvr::game

// The callbacks run inside engine calls OBVR does not own: a few reads, a
// few writes, no allocation, nothing that can throw.

extern "C" void __cdecl OBVR_AimSourceBeforeKey(void* caster) {
	using namespace obvr;
	const UInt32 player = game::PlayerAddressOrZero();
	const bool isPlayer =
		player != 0 && reinterpret_cast<UInt32>(caster) == player + addr::kPlayerMagicCasterOffset;
	const SInt32 action = game::ReadPlayerAction();

	// The first entries, whatever they decide, so a run that aims nowhere
	// says whether the handler was reached at all and with what.
	static int s_entriesToLog = 8;
	if (s_entriesToLog > 0) {
		--s_entriesToLog;
		OBVR_LOG("Aim source: key handler entered - caster %08X, player %08X, action %d, "
		         "wanted %d, headYaw %.4f",
		         reinterpret_cast<UInt32>(caster), player, action, game::g_pose.wanted ? 1 : 0,
		         static_cast<double>(game::g_pose.headYaw));
	}

	if (camera::AimSourceSwapDue(game::g_pose.wanted, isPlayer, action)) {
		game::Swap(game::g_key, "a key");
	}
}

extern "C" void __cdecl OBVR_AimSourceBeforeFactory(void* caster) {
	using namespace obvr;
	const UInt32 player = game::PlayerAddressOrZero();
	const bool isPlayer =
		player != 0 && reinterpret_cast<UInt32>(caster) == player + addr::kPlayerMagicCasterOffset;

	static int s_entriesToLog = 6;
	if (s_entriesToLog > 0) {
		--s_entriesToLog;
		game::PlayerRotation now{};
		const bool read = game::ReadPlayerRotation(now);
		OBVR_LOG("Aim source: projectile factory entered - caster %08X, player %08X, wanted %d, "
		         "swapped already %d, player heading now %.4f pitch %.4f (read %d)",
		         reinterpret_cast<UInt32>(caster), player, game::g_pose.wanted ? 1 : 0,
		         game::g_swapped ? 1 : 0, static_cast<double>(now.yaw),
		         static_cast<double>(now.pitch), read ? 1 : 0);
		game::LogCallers("factory", game::ArgumentsOf(game::g_factory));
	}

	// No action gate here: the factory runs only when a projectile is made.
	if (game::g_pose.wanted && isPlayer) {
		game::Swap(game::g_factory, "a spell");
	}
	if (game::g_originWanted && isPlayer) {
		game::MoveSpellOrigin(caster);
	}
}

extern "C" void __cdecl OBVR_AimSourceBeforeArrow(void* arrow) {
	using namespace obvr;
	static int s_entriesToLog = 4;
	if (s_entriesToLog > 0) {
		--s_entriesToLog;
		OBVR_LOG("Aim source: an arrow is being made through the generic creator - object %08X, "
		         "swapped already %d",
		         reinterpret_cast<UInt32>(arrow), game::g_swapped ? 1 : 0);
		game::LogCallers("arrow", game::ArgumentsOf(game::g_arrow));
	}
}

namespace obvr::game {
namespace {

// Only the site that swapped puts the rotation back: a factory entered from
// inside the key handler must not undo the handler.s swap on its way out.
void Restore(const Site& owner) {
	if (!g_swapped || g_swapOwner != &owner) {
		return;
	}
	WritePlayerYaw(g_saved.yaw);
	WritePlayerPitch(g_saved.pitch);
	g_swapped = false;
	g_swapOwner = nullptr;
}

}  // namespace
}  // namespace obvr::game

extern "C" void __cdecl OBVR_AimSourceAfterKey() { obvr::game::Restore(obvr::game::g_key); }
extern "C" void __cdecl OBVR_AimSourceAfterFactory() {
	obvr::game::Restore(obvr::game::g_factory);
	obvr::game::RestoreSpellOrigin();
}
extern "C" void __cdecl OBVR_AimSourceAfterArrow() { obvr::game::Restore(obvr::game::g_arrow); }
extern "C" void __cdecl OBVR_AimSourceAfterAttack() { obvr::game::Restore(obvr::game::g_attackOwner); }

extern "C" void __cdecl OBVR_AimSourceBeforeGrab(void* actor) {
	++obvr::game::g_grabUpdates;
	using namespace obvr;
	const UInt32 player = game::PlayerAddressOrZero();
	if (!game::g_grabWanted || !game::g_pose.wanted || player == 0 ||
	    reinterpret_cast<UInt32>(actor) != player) {
		return;
	}
	// Already turned when the handler around this update turned it.
	if (game::g_swapOwner != &game::g_grabHandler && !game::Swap(game::g_grab, "a grab")) {
		return;
	}
	// The hand's point, looked at from the engine's own origin: the rotation
	// swapped above is overwritten while it stands (the saved one is what
	// goes back), and the distance is the distance to the point.
	float units = game::g_grabDistanceUnits;
	NiPoint3 origin{};
	float rotZ = 0.0f;
	float rotX = 0.0f;
	float toPoint = 0.0f;
	const bool atPoint = game::g_grabHavePoint && game::ReadGrabRayOrigin(origin) &&
	                     camera::GrabHoldTarget(origin, game::g_grabPoint, game::g_grabMinUnits,
	                                            rotZ, rotX, toPoint) &&
	                     game::WritePlayerYaw(rotZ);
	if (atPoint) {
		game::WritePlayerPitch(rotX);
		units = toPoint;
	}
	static bool s_pointReported = false;
	if (!s_pointReported) {
		s_pointReported = true;
		OBVR_LOG("Aim: the held object is carried %s - %.1f units from the engine's camera",
		         atPoint ? "to the hand's point, looked at from the engine's own camera"
		                 : "along the hand's line from the eyes (no hand point)",
		         static_cast<double>(units));
	}
	auto* distance = reinterpret_cast<float*>(player + addr::kPlayerGrabDistanceOffset);
	game::g_grabDistanceSaved = *distance;
	*distance = units;
	game::g_grabDistanceSwapped = true;
	if (!game::g_grabReported) {
		game::g_grabReported = true;
		OBVR_LOG("Aim: the grab update runs with the hand's direction and a distance of %.1f "
		         "units in place of the engine's %.1f - the held object follows the hand",
		         static_cast<double>(units),
		         static_cast<double>(game::g_grabDistanceSaved));
	}
}

extern "C" void __cdecl OBVR_AimSourceAfterGrab() {
	using namespace obvr;
	if (game::g_grabDistanceSwapped) {
		const UInt32 player = game::PlayerAddressOrZero();
		if (player != 0) {
			*reinterpret_cast<float*>(player + addr::kPlayerGrabDistanceOffset) =
				game::g_grabDistanceSaved;
		}
		game::g_grabDistanceSwapped = false;
	}
	game::Restore(game::g_grab);
}

// The grab handler: while OBVR holds the grab key, the whole handler - the
// start included - runs with the player looking along the hand's line, the
// line the pick found the object on. The update inside it keeps this turn
// and only adds the distance.
extern "C" void __cdecl OBVR_AimSourceBeforeGrabHandler(void* actor) {
	using namespace obvr;
	const UInt32 player = game::PlayerAddressOrZero();
	if (!game::g_grabWanted || !game::g_pose.wanted || player == 0 ||
	    reinterpret_cast<UInt32>(actor) != player) {
		return;
	}
	// The start casts its own ray from the first-person camera along the
	// player's rotation and takes what it hits (kCallGrabHandler), so the
	// rotation looks at the point the pick hit - the laser's point, where
	// the object is. The line from the head through the hand passed beside
	// the object and hit the table or the floor behind it: the refusals.
	// Only for the start: with a grab running (the mode at +0x57C set, the
	// handler's own "already grabbing" test at 0x0067127F) the held object
	// goes along the hand's line, as the update inside is carried by this swap.
	const bool grabRunning =
		*reinterpret_cast<const UInt32*>(player + addr::kPlayerGrabModeOffset) != 0;
	NiPoint3 origin{};
	NiPoint3 hit{};
	float rotZ = 0.0f;
	float rotX = 0.0f;
	static int s_linesLeft = 6;
	if (!grabRunning && game::ReadGrabRayOrigin(origin) && game::ReadPickHit(hit) &&
	    camera::GrabStartRotation(origin, hit, rotZ, rotX)) {
		const bool swapped = game::SwapTo(game::g_grabHandler, rotZ, rotX);
		if (swapped) {
			game::g_grabStartHit = hit;
			game::g_grabStartHitValid = true;
		}
		if (swapped && s_linesLeft > 0) {
			--s_linesLeft;
			OBVR_LOG("Aim: the grab's start looks at the pick's hit (%.0f, %.0f, %.0f) from the "
			         "camera (%.0f, %.0f, %.0f) - heading %.4f, pitch %.4f",
			         static_cast<double>(hit.x), static_cast<double>(hit.y),
			         static_cast<double>(hit.z), static_cast<double>(origin.x),
			         static_cast<double>(origin.y), static_cast<double>(origin.z),
			         static_cast<double>(rotZ), static_cast<double>(rotX));
		}
		return;
	}
	if (!grabRunning && s_linesLeft > 0) {
		--s_linesLeft;
		OBVR_LOG("Aim: the grab's start found no pick hit - it looks along the hand's line");
	}
	game::Swap(game::g_grabHandler, "the grab handler");
}

extern "C" void __cdecl OBVR_AimSourceAfterGrabHandler() { obvr::game::Restore(obvr::game::g_grabHandler); }

extern "C" void __cdecl OBVR_AimSourceBeforeAttack(void* actor) {
	using namespace obvr;
	const UInt32 player = game::PlayerAddressOrZero();
	const bool isPlayer = player != 0 && reinterpret_cast<UInt32>(actor) == player;
	const SInt32 action = game::ReadPlayerAction();

	// Not every entry: the input handler calls this every frame of an
	// attack. The first few with something in flight are enough to show the
	// path is the one the stack said it was.
	static int s_entriesToLog = 8;
	if (s_entriesToLog > 0 && (action == 2 || action == 5)) {
		--s_entriesToLog;
		OBVR_LOG("Aim source: attack update entered - actor %08X, player %08X, action %d, "
		         "wanted %d, headYaw %.4f",
		         reinterpret_cast<UInt32>(actor), player, action, game::g_pose.wanted ? 1 : 0,
		         static_cast<double>(game::g_pose.headYaw));
	}

	if (camera::AimSourceSwapDue(game::g_pose.wanted, isPlayer, action)) {
		game::Swap(game::g_attackOwner, "an attack");
	}
}
