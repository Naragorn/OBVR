#include "camera/KeyboardShutLog.h"

#include "core/Log.h"
#include "game/MenuPause.h"
#include "game/MenuType.h"
#include "vr/OpenVRBackend.h"

namespace obvr::camera {

void SayKeyboardShut(vr::KeyboardSession& session, UInt32 topMenuId) {
	if (!session.justShut || session.shutLines == 0) {
		return;
	}
	--session.shutLines;
	OBVR_LOG("Keyboard: SteamVR closed it over the %s menu - not opened again by itself there, only by a click in "
	         "it or another menu",
	         game::MenuIdName(topMenuId));
}

bool KeyboardMenuInStack(UInt32 menuId) {
	if (menuId == 0) {
		return false;
	}
	UInt32 stack[game::kMenuStackEntries] = {};
	const UInt32 count = game::MenuStackEntries(stack, game::kMenuStackEntries);
	for (UInt32 i = 0; i < count; ++i) {
		if (stack[i] == menuId) {
			return true;
		}
	}
	return false;
}

void CarryKeyboardCover(vr::KeyboardStep step, vr::OpenVRBackend& backend, vr::KeyTapQueue& taps, UInt32 menuId,
                        UInt32 topMenuId) {
	static UInt32 s_lines = 12;
	if (step == vr::KeyboardStep::Cover) {
		backend.HideKeyboard();
	} else if (step == vr::KeyboardStep::Drop) {
		taps.DropPending();
	} else {
		return;
	}
	if (s_lines > 0) {
		--s_lines;
		if (step == vr::KeyboardStep::Cover) {
			OBVR_LOG("Keyboard: the %s menu came over the %s menu - SteamVR's keyboard hidden, %u key tap(s) kept "
			         "for when it is on top again",
			         game::MenuIdName(topMenuId), game::MenuIdName(menuId), taps.count);
		} else {
			OBVR_LOG("Keyboard: the %s menu went while covered - its kept key taps dropped", game::MenuIdName(menuId));
		}
	}
}

}  // namespace obvr::camera
