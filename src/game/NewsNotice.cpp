#include "game/NewsNotice.h"

#include "platform/Win32Min.h"

#include <cstdio>
#include <cstdlib>

#include "core/Config.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "core/NewsNotice.h"
#include "core/UpdateNotice.h"
#include "game/MenuType.h"
#include "game/NativeMenuHost.h"
#include "game/NativeMenuPrototype.h"
#include "obse/NativeMenuApi.h"
#include "platform/PluginPath.h"
#include "platform/UpdateFetch.h"

namespace obvr::game {
namespace {

// The game's message box. ShowMessageBox: cdecl(text, callback, the first
// button's result, the buttons' labels ..., null), true when built; the game
// copies the texts. The callback runs on the main thread once the box is
// closed. Verified by its tail, not its entry, which another plugin may have
// detoured: push ecx; push edx; call 0x005BC8B0 (game/MessageBoxTrace.cpp);
// add esp,14h; pop ecx; ret. GetMessageMenuResult: cdecl(), the pressed button
// from InterfaceManager +0xB0, which it sets back to -1. Read in 1.2.0.416
// (md5 cdd2f0c5...), 2026-12-31; named alike by xOBSE's GameAPI.cpp and
// tes4decomp, and used by OBNG's update notice.
constexpr UInt32 kShowMessageBox = 0x00579C10;
constexpr UInt32 kShowTail = 0x00579CB5;
constexpr UInt8 kShowTailBytes[] = {0x51, 0x52, 0xE8, 0xF4, 0x2B, 0x04, 0x00, 0x83, 0xC4, 0x14, 0x59, 0xC3};
constexpr UInt32 kPressedButton = 0x00578D70;
constexpr UInt8 kPressedButtonBytes[] = {0x53, 0x6A, 0x01, 0x6A, 0x00, 0xE8, 0xE6, 0x93, 0x00, 0x00, 0x8A, 0x98, 0xB0, 0x00, 0x00, 0x00};

using ShowMessageBoxFn = bool(__cdecl*)(const char* text, void(__cdecl* callback)(), int firstResult, const char* first, ...);
using PressedButtonFn = char(__cdecl*)();

struct NewsRun {
	bool decided = false;
	bool over = false;  // nothing left to do in this start
	news::Box box = news::Box::None;
	news::News news;
	news::Seen seen;
	news::Opening opening;
};
NewsRun& Run() {
	static NewsRun s_run;
	return s_run;
}

// Beside OBVR.dll, as OBVR_Hints.ini; a harness run has its own, so it never
// marks anything as read for the player.
bool SeenPath(char (&path)[512]) {
	return platform::BuildPluginPath(HarnessRunActive() ? "OBVR_News-test.ini" : "OBVR_News.ini", path, sizeof(path));
}

UInt32 ReadNumber(const char* key, const char* path) {
	char value[16] = {};
	GetPrivateProfileStringA("News", key, "0", value, sizeof(value), path);
	return static_cast<UInt32>(std::strtoul(value, nullptr, 10));
}

news::Seen ReadSeen() {
	char path[512];
	news::Seen seen;
	if (SeenPath(path)) {
		seen.closed = ReadNumber("Closed", path);
		seen.waiting = ReadNumber("Waiting", path);
	}
	return seen;
}

bool WriteSeen(const news::Seen& seen) {
	char path[512];
	char closed[16];
	char waiting[16];
	std::snprintf(closed, sizeof(closed), "%u", static_cast<unsigned>(seen.closed));
	std::snprintf(waiting, sizeof(waiting), "%u", static_cast<unsigned>(seen.waiting));
	return SeenPath(path) && WritePrivateProfileStringA("News", "Closed", closed, path) != 0 &&
	       WritePrivateProfileStringA("News", "Waiting", waiting, path) != 0;
}

// An update there is and a window that can say so: without MenuQue or its XML
// the notice never opens, and must not keep the news waiting.
bool UpdateToTell() {
	char tag[32] = {};
	const bool newer = platform::LatestReleaseTag(tag, sizeof(tag)) && update::IsNewerVersion(tag, OBVR_VERSION_STRING);
	return (newer || GetConfig().forceUpdateNotice) && NativeSettingsAvailable() &&
	       native::AssetExists("Data\\Menus\\Generic\\OBVR_Update.xml");
}

// Which of the two this start shows, once both answers are in.
void Decide(NewsRun& run) {
	if (run.decided || !platform::UpdateCheckDone()) {
		return;
	}
	run.decided = true;
	run.seen = ReadSeen();
	platform::LatestNews(run.news);
	run.box = news::Choose(UpdateToTell(), run.news.number, run.seen);
	if (run.news.number != 0) {
		OBVR_LOG("News: number %u, %s", static_cast<unsigned>(run.news.number),
		         run.news.number <= run.seen.closed ? "seen before"
		         : run.box == news::Box::News       ? "the main menu will show it"
		                                            : "the update notice goes first");
	}
}

// The game calls it once the box is closed, on the main thread.
void __cdecl Closed() {
	reinterpret_cast<PressedButtonFn>(kPressedButton)();  // sets the game's result back
	const UInt32 number = Run().news.number;
	OBVR_LOG("News: number %u closed%s", static_cast<unsigned>(number),
	         WriteSeen({number, 0}) ? "" : " - COULD NOT WRITE OBVR_News.ini, it will come again");
}

void Open(const NewsRun& run) {
	if (!mem::Verify(kShowTail, kShowTailBytes, sizeof(kShowTailBytes)) ||
	    !mem::Verify(kPressedButton, kPressedButtonBytes, sizeof(kPressedButtonBytes))) {
		OBVR_LOG("News: the game's message box is not its own code - not shown");
		return;
	}
	const bool shown =
		reinterpret_cast<ShowMessageBoxFn>(kShowMessageBox)(run.news.text, &Closed, 0, "OK", static_cast<const char*>(nullptr));
	OBVR_LOG("News: number %u %s", static_cast<unsigned>(run.news.number),
	         shown ? "shown over the main menu" : "not shown, the game did not open the message box");
}

void Tick() {
	NewsRun& run = Run();
	if (run.over) {
		return;
	}
	Decide(run);
	if (run.box != news::Box::News) {
		run.over = run.decided;
		return;
	}
	const bool mainMenuFree = native::TopMenu() == kMenuIdMain && native::MenuRoot(kMenuIdMessage) == nullptr &&
	                          native::GenericRoot() == nullptr && !StartGuideShowing() && !NativeSettingsOpen();
	if (run.opening.Step(mainMenuFree)) {
		run.over = true;
		Open(run);
	}
}

}  // namespace

void InstallNewsNotice(const obse::Interface* api) {
	if (!GetConfig().checkForUpdates) {
		return;
	}
	const auto tasks = api->obseVersion >= 22 && api->QueryInterface ? static_cast<obse::TasksApi*>(api->QueryInterface(8)) : nullptr;
	if (tasks == nullptr || !tasks->EnqueueTask || !tasks->EnqueueTask(&Tick)) {
		OBVR_LOG("News: xOBSE's tasks unavailable - no news in the main menu");
	}
}

bool UpdateNoticeMayOpen() {
	NewsRun& run = Run();
	Decide(run);
	return run.box == news::Box::Update;
}

void NoteUpdateNoticeShown() {
	const NewsRun& run = Run();
	if (run.news.number > run.seen.closed) {
		OBVR_LOG("News: number %u waits for the next start%s", static_cast<unsigned>(run.news.number),
		         WriteSeen({run.seen.closed, run.news.number}) ? "" : " - COULD NOT WRITE OBVR_News.ini, the update stays ahead of it");
	}
}

}  // namespace obvr::game
