#include "game/NativeMenuNotices.h"

#include "core/Config.h"
#include "core/Log.h"
#include "core/UpdateNotice.h"
#include "game/MenuType.h"
#include "game/NativeMenuHost.h"
#include "game/NewsNotice.h"
#include "game/SelfCheck.h"
#include "platform/UpdateFetch.h"
#include "ui/NativeSettings.h"

namespace obvr::game {
namespace {

// The self-check's problems; true while its window waits or has just opened.
bool StepSelfCheckPanel(UInt32 top, void* root, bool busy) {
	static ui::UpdateWindowState s_check;
	static bool s_assetChecked = false, s_assetMissing = false;
	char lines[selfcheck::kPanelLines][selfcheck::kPanelLineChars] = {};
	UInt32 count = 0;
	const bool wanted = SelfCheckPanel(lines, count) && !s_assetMissing;
	if (wanted && !s_assetChecked) {
		s_assetChecked = true;
		s_assetMissing = !native::AssetExists("Data\\Menus\\Generic\\OBVR_SelfCheck.xml");
		if (s_assetMissing) {
			OBVR_LOG("Native menus: OBVR_SelfCheck.xml missing - the self-check's problems stay in OBVR.log");
		}
	}
	const auto step = ui::StepUpdateWindow(s_check, wanted && !s_assetMissing, top == kMenuIdMain, root != nullptr, busy);
	if (step == ui::UpdateWindowStep::Wait) {
		return true;
	}
	if (step != ui::UpdateWindowStep::Open) {
		return false;
	}
	int stale = -1;
	native::Poll(&stale);
	const bool executed = native::Run("ShowGenericMenu \"OBVR_SelfCheck.xml\" 9402");
	bool texted = executed && native::GenericRoot() != nullptr;
	static const char* const kTraits[selfcheck::kPanelLines] = {"user0", "user1", "user2", "user3", "user4"};
	for (UInt32 i = 0; i < selfcheck::kPanelLines && texted; ++i) {
		texted = native::Text(kTraits[i], lines[i][0] != '\0' ? lines[i] : " ");
	}
	OBVR_LOG("Native menus: self-check panel, %u line(s) - open executed=%d text=%d", count, executed, texted);
	return true;
}

// The update notice; true while its window waits or has just opened.
bool StepUpdateNotice(UInt32 top, void* root, bool busy) {
	static ui::UpdateWindowState s_update;
	static bool s_assetChecked = false, s_assetMissing = false;
	char tag[32] = {};
	const bool newer = platform::LatestReleaseTag(tag, sizeof(tag)) && update::IsNewerVersion(tag, OBVR_VERSION_STRING);
	const bool known = (newer || GetConfig().forceUpdateNotice) && !s_assetMissing &&
	                   (!GetConfig().checkForUpdates || UpdateNoticeMayOpen());
	if (known && !s_assetChecked) {
		s_assetChecked = true;
		s_assetMissing = !native::AssetExists("Data\\Menus\\Generic\\OBVR_Update.xml");
		if (s_assetMissing) {
			OBVR_LOG("Native menus: OBVR_Update.xml missing - no update notice");
		}
	}
	const auto step = ui::StepUpdateWindow(s_update, known && !s_assetMissing, top == kMenuIdMain, root != nullptr, busy);
	if (step == ui::UpdateWindowStep::Wait) {
		return true;
	}
	if (step != ui::UpdateWindowStep::Open) {
		return false;
	}
	char line[96] = {};
	update::FormatNotice(newer ? tag : OBVR_VERSION_STRING, line, sizeof(line));
	int stale = -1;
	native::Poll(&stale);
	const bool executed = native::Run("ShowGenericMenu \"OBVR_Update.xml\" 9401");
	const bool texted = executed && native::GenericRoot() != nullptr && native::Text("user0", line);
	OBVR_LOG("Native menus: update notice \"%s\" - open executed=%d text=%d", line, executed, texted);
	if (executed) {
		NoteUpdateNoticeShown();
	}
	return true;
}

}  // namespace

bool StepMainMenuNotices(UInt32 top, void* root, bool busy) {
	return StepSelfCheckPanel(top, root, busy) || StepUpdateNotice(top, root, busy);
}

}  // namespace obvr::game
