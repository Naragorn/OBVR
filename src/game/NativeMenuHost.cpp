#include "game/NativeMenuHost.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/MenuQueSignature.h"
#include "game/MenuType.h"
#include "obse/NativeMenuApi.h"
#include "platform/PluginPath.h"
#include "platform/Win32Min.h"
#include "ui/NativeSettings.h"

namespace obvr::game::native {
namespace {

// What the host keeps: xOBSE's console and MenuQue's poll, set once.
struct HostState {
	obse::ConsoleApi* console = nullptr;
	bool (*poll)(int*) = nullptr;
};
HostState& Host() {
	static HostState s_state;
	return s_state;
}

bool Readable(const void* p) { return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(p)); }

}  // namespace

void SetConsole(obse::ConsoleApi* console) { Host().console = console; }

bool Run(const char* command) {
	obse::ConsoleApi* const console = Host().console;
	const bool ran = console != nullptr && console->RunScriptLine2(command, nullptr, true);
	// Which line, the first several times: "a UI update command failed" alone
	// left the semicolon to be found by elimination (2026-09-25).
	static UInt32 s_failLinesLeft = 8;
	if (!ran && s_failLinesLeft > 0) {
		--s_failLinesLeft;
		OBVR_LOG("Native menus: script line failed: %s", command);
	}
	return ran;
}

bool Text(const char* trait, const char* text) {
	char command[1024];
	return ui::NativeTextCommand(trait, text, command, sizeof(command)) && Run(command);
}

bool Number(const char* trait, int value) {
	char command[192];
	return ui::NativeFloatCommand(trait, value, command, sizeof(command)) && Run(command);
}

bool AssetExists(const char* name) {
	char path[512];
	return platform::BuildGamePath(name, path, sizeof(path)) && GetFileAttributesA(path) != 0xFFFFFFFFu;
}

bool CheckBackend() {
	const auto module = GetModuleHandleA("Submodule.Game.dll");
	if (module == nullptr) {
		OBVR_LOG("Native menus: MenuQue missing; legacy menus retained");
		return false;
	}
	const auto base = reinterpret_cast<UInt32>(module);
	if (!MenuQueModuleIsV16b(reinterpret_cast<const UInt8*>(module))) {
		OBVR_LOG("Native menus: unsupported MenuQue binary; legacy menus retained");
		return false;
	}
	if (!AssetExists("Data\\Menus\\Generic\\OBVR_Onboarding.xml") || !AssetExists("Data\\Menus\\Generic\\OBVR_Settings.xml") ||
	    !AssetExists("Data\\Menus\\Prefabs\\OBVR\\button_highlight.xml")) {
		OBVR_LOG("Native menus: XML assets missing; legacy menus retained");
		return false;
	}
	Host().poll = reinterpret_cast<bool (*)(int*)>(base + 0xEA30);
	OBVR_LOG("Native menus: MenuQue v16b poll verified, native onboarding and settings ready");
	return true;
}

bool Poll(int* button) { return Host().poll != nullptr && Host().poll(button); }

void* MenuRoot(UInt32 id) {
	const UInt16 count = *reinterpret_cast<const UInt16*>(addr::kTileMenuArrayCount);
	const auto data = *reinterpret_cast<void***>(addr::kTileMenuArrayData);
	const UInt32 index = id - kMenuIdFirst;
	if (!Readable(data) || count <= index) {
		return nullptr;
	}
	return data[index];
}

void* GenericRoot() { return MenuRoot(kMenuIdGeneric); }

UInt32 TopMenu() {
	void* manager = *reinterpret_cast<void**>(addr::kInterfaceManagerPointer);
	if (!Readable(manager)) {
		return 0;
	}
	using Fn = UInt32(__fastcall*)(void*, void*);
	return reinterpret_cast<Fn>(addr::kGetTopVisibleMenuId)(manager, nullptr);
}

// Oblivion.exe 1.2.0.416, read in 0x005898F0 (a tile's menu: the TileMenu's
// +0x44) and the fade walk 0x00583F40 (the menu's fade state at +0x24).
UInt32 GenericMenuState(const void* root) {
	if (!Readable(root)) {
		return 0;
	}
	const auto* menu = *reinterpret_cast<const UInt8* const*>(static_cast<const UInt8*>(root) + 0x44);
	if (!Readable(menu)) {
		return 0;
	}
	return *reinterpret_cast<const UInt32*>(menu + 0x24);
}

bool InterfaceMode(UInt8& mode, UInt8& fading) {
	const auto* manager = *reinterpret_cast<const UInt8* const*>(addr::kInterfaceManagerPointer);
	if (!Readable(manager)) {
		return false;
	}
	mode = manager[0x08];
	fading = manager[0x09];
	return true;
}

}  // namespace obvr::game::native
