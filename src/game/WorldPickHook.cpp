#include "game/WorldPickHook.h"

#include "camera/FrameLogic.h"
#include "core/AddressSpace.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/CrosshairTarget.h"
#include "game/GameAddresses.h"
#include "game/HeldNameHook.h"
#include "game/HudTiles.h"
#include "game/WorldPickTrampoline.h"

namespace obvr::game {
namespace {

NiPoint3 g_direction{};
bool g_gazeValid = false;
// The hand's laser, when the hand-tracked mode points with it: origin and
// direction both, in first and third person alike.
NiPoint3 g_handOrigin{};
NiPoint3 g_handDirection{};
bool g_handValid = false;
bool g_reportedHand = false;
bool g_installed = false;
bool g_reportedUse = false;
bool g_reportedHudReticleUpdate = false;

constexpr UInt32 kTrampolineSize = 64;

bool IsThirdPerson() {
	const auto* const player = *reinterpret_cast<const UInt8* const*>(addr::kPlayerPointer);
	const UInt32 address = reinterpret_cast<UInt32>(player);
	return mem::LooksLikeObjectAddress(address) &&
	       player[addr::kPlayerIsThirdPersonOffset] != 0;
}

bool Sane(float value) {
	constexpr float kLimit = 1.0e7f;
	return value > -kLimit && value < kLimit;
}

bool SaneDirection(const NiPoint3& direction) {
	if (!Sane(direction.x) || !Sane(direction.y) || !Sane(direction.z)) {
		return false;
	}
	const float lengthSquared = direction.x * direction.x + direction.y * direction.y +
	                            direction.z * direction.z;
	return lengthSquared > 0.25f && lengthSquared < 2.25f;
}

}  // namespace

using HudReticleUpdateFn = void(__cdecl*)();

namespace {

bool g_hideEnemyHealthTile = false;
bool g_enemyHealthTileWasShown = false;
UInt32 g_enemyHealthTileLines = 6;

// The game's own enemy health bar hidden after the engine's update
// (WorldPickHook.h, SetEnemyHealthTileHidden): the aux root's visible trait
// written false through the same Tile::UpdateFloat the HUD code uses. Each
// time the engine has it up (its root sized and visible before the write),
// a line - whether the game shows it in VR at all was an open question
// (docs/hud-on-hands-spec.md).
void HideEnemyHealthTileAfterUpdate() {
	if (!g_hideEnemyHealthTile) {
		g_enemyHealthTileWasShown = false;
		return;
	}
	void* const auxRoot = *reinterpret_cast<void* const*>(addr::kHudAuxRootPointer);
	if (!mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(auxRoot))) {
		return;
	}
	vr::HudTile tiles[8];
	const UInt32 count = ReadTilesUnderRoot(auxRoot, tiles, 8);
	const bool shown = count > 0 && tiles[0].hasSize;
	if (shown != g_enemyHealthTileWasShown) {
		g_enemyHealthTileWasShown = shown;
		if (g_enemyHealthTileLines > 0) {
			--g_enemyHealthTileLines;
			OBVR_LOG("Enemy health: the game's own bar (HUDReticle's root \"%s\", %u tile(s)) %s - %s",
			         count > 0 ? tiles[0].name : "?", count,
			         shown ? "came up: visible and sized" : "is down again",
			         shown ? "hidden under the crosshair, the bars over the fighters show instead"
			               : "nothing to hide");
			if (shown) {
				for (UInt32 i = 0; i < count; ++i) {
					OBVR_LOG("Enemy health: ... tile %u \"%s\" parent %d at %.0f,%.0f %.0fx%.0f%s alpha %.0f", i,
					         tiles[i].name, tiles[i].parent, static_cast<double>(tiles[i].x),
					         static_cast<double>(tiles[i].y), static_cast<double>(tiles[i].width),
					         static_cast<double>(tiles[i].height), tiles[i].hasSize ? "" : " (no size or hidden)",
					         static_cast<double>(tiles[i].alpha));
				}
			}
		}
	}
	using UpdateFloatFn = void(__thiscall*)(void* self, UInt32 trait, float value);
	reinterpret_cast<UpdateFloatFn>(addr::kTileUpdateFloat)(auxRoot, 0x00000FA1u, 1.0f);
}

void UpdateHudReticle() {
	auto original = reinterpret_cast<HudReticleUpdateFn>(addr::kHudReticleUpdate);
	const UInt32 playerAddress = *reinterpret_cast<const UInt32*>(addr::kPlayerPointer);
	if (!mem::LooksLikeObjectAddress(playerAddress)) {
		original();
		return;
	}

	auto* const thirdPerson = reinterpret_cast<UInt8*>(
		playerAddress + addr::kPlayerIsThirdPersonOffset);
	const bool haveTarget = ReadCrosshairTarget().haveRef;
	const bool spoof = camera::HudReticleUpdateFirstPersonSpoofWanted(
		GetConfig().tracker.crosshairTooltipsThirdPerson, *thirdPerson != 0, haveTarget);
	if (!spoof) {
		original();
		return;
	}

	const UInt8 saved = *thirdPerson;
	*thirdPerson = 0;
	original();
	*thirdPerson = saved;
	if (!g_reportedHudReticleUpdate) {
		g_reportedHudReticleUpdate = true;
		OBVR_LOG("Crosshair tooltip: live third-person target kept visible through the "
		         "HUDReticle opacity update");
	}
}

}  // namespace

extern "C" void __cdecl OBVR_UpdateHudReticleForThirdPerson() {
	UpdateHudReticle();
	HideEnemyHealthTileAfterUpdate();
}

void SetEnemyHealthTileHidden(bool hidden) { g_hideEnemyHealthTile = hidden; }

void SetWorldPickDirection(const NiPoint3& direction, bool valid) {
	g_direction = direction;
	g_gazeValid = valid && SaneDirection(direction);
}

void SetWorldPickHandRay(const NiPoint3& origin, const NiPoint3& direction, bool valid) {
	g_handOrigin = origin;
	g_handDirection = direction;
	g_handValid = valid && SaneDirection(direction) && Sane(origin.x) && Sane(origin.y) &&
	              Sane(origin.z);
}

// `stack` is the ESP that Oblivion had at 0058080C. These offsets are the
// values proved by the surrounding instructions documented in GameAddresses.
extern "C" void __cdecl OBVR_ReplaceWorldPickRay(UInt8* stack) {
	if (stack == nullptr) {
		return;
	}
	const camera::WorldPickOverride policy =
		camera::WorldPickOverrideWanted(IsThirdPerson(), g_gazeValid, g_installed, g_handValid);
	if (!policy.replaceDirection) {
		return;
	}
	auto write = [stack](UInt32 offset, float value) {
		*reinterpret_cast<float*>(stack + offset) = value;
	};
	if (policy.replaceOrigin) {
		// The hand's laser: from the controller, along the beam the menus are
		// pointed with, so the crosshair on it marks what Activate takes.
		write(0x20, g_handOrigin.x);
		write(0x24, g_handOrigin.y);
		write(0x28, g_handOrigin.z);
		write(0x34, g_handDirection.x);
		write(0x38, g_handDirection.y);
		write(0x3C, g_handDirection.z);
		if (!g_reportedHand) {
			g_reportedHand = true;
			OBVR_LOG("Crosshair target: Activate, the grab and HUDInfo take the hand's laser "
			         "(%s person)", IsThirdPerson() ? "third" : "first");
		}
		return;
	}

	// Deliberately leave esp+20/+24/+28 untouched. Those are Oblivion's player
	// activation origin; replacing them with the chase camera behind the actor
	// makes the ray collide with the player's own body before reaching a chest.
	write(0x34, g_direction.x);
	write(0x38, g_direction.y);
	write(0x3C, g_direction.z);

	if (!g_reportedUse) {
		g_reportedUse = true;
		OBVR_LOG("Crosshair target: third-person Activate and HUDInfo use the HMD direction "
		         "from Oblivion's player-safe pick origin");
	}
}

bool InstallWorldPickHook() {
	// The same pick's call of the info update, for the name of what a hand
	// holds (game/HeldNameHook.h) - apart from the ray, so either stands alone.
	InstallHeldNameHook();
	if (!mem::Verify(addr::kHookWorldPickRay, kWorldPickOriginalBytes,
	                 addr::kHookWorldPickRayPatchSize)) {
		OBVR_LOG("Crosshair target: bytes at %08X do not match the world-pick ray site; "
		         "third-person activation stays vanilla", addr::kHookWorldPickRay);
		mem::ReportForeignCode("Crosshair target", addr::kHookWorldPickRay);
		return false;
	}

	auto* const trampoline = static_cast<UInt8*>(mem::AllocExecutable(kTrampolineSize));
	if (trampoline == nullptr) {
		OBVR_LOG("Crosshair target: no executable memory for the world-pick trampoline");
		return false;
	}
	const UInt32 trampolineAddress = reinterpret_cast<UInt32>(trampoline);
	const UInt32 trampolineSize = BuildWorldPickTrampoline(
		trampoline, kTrampolineSize, trampolineAddress,
		reinterpret_cast<UInt32>(&OBVR_ReplaceWorldPickRay));
	if (trampolineSize == 0) {
		OBVR_LOG("Crosshair target: world-pick trampoline did not fit");
		return false;
	}

	UInt8 patch[addr::kHookWorldPickRayPatchSize]{};
	const UInt32 patchSize = BuildWorldPickPatch(
		patch, sizeof(patch), addr::kHookWorldPickRay, trampolineAddress);
	if (patchSize != sizeof(patch) ||
	    !mem::SafeWrite(addr::kHookWorldPickRay, patch, patchSize)) {
		OBVR_LOG("Crosshair target: failed to patch the world-pick ray at %08X",
		         addr::kHookWorldPickRay);
		return false;
	}

	g_installed = true;
	OBVR_LOG("Crosshair target: HMD world-pick hook installed at %08X, trampoline %08X (%u bytes)",
	         addr::kHookWorldPickRay, trampolineAddress, trampolineSize);

	if (!mem::Verify(addr::kHookHudReticleUpdateCall, kHudReticleUpdateOriginalCall,
	                 sizeof(kHudReticleUpdateOriginalCall))) {
		OBVR_LOG("Crosshair tooltip: bytes at %08X are not the HUDReticle update call; "
		         "third-person context icons keep vanilla state",
		         addr::kHookHudReticleUpdateCall);
		mem::ReportForeignCode("Crosshair tooltip", addr::kHookHudReticleUpdateCall);
		return true;
	}
	UInt8 callPatch[5]{};
	const UInt32 callPatchSize = BuildHudReticleUpdateCallPatch(
		callPatch, sizeof(callPatch), addr::kHookHudReticleUpdateCall,
		reinterpret_cast<UInt32>(&OBVR_UpdateHudReticleForThirdPerson));
	if (callPatchSize != sizeof(callPatch) ||
	    !mem::SafeWrite(addr::kHookHudReticleUpdateCall, callPatch, callPatchSize)) {
		OBVR_LOG("Crosshair tooltip: failed to wrap the HUDReticle update at %08X",
		         addr::kHookHudReticleUpdateCall);
		return true;
	}
	OBVR_LOG("Crosshair tooltip: HUDReticle opacity hook installed at %08X",
	         addr::kHookHudReticleUpdateCall);
	return true;
}

}  // namespace obvr::game
