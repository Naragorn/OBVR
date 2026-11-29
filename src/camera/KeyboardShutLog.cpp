#include "camera/KeyboardShutLog.h"

#include "core/Log.h"
#include "game/MenuType.h"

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

}  // namespace obvr::camera
