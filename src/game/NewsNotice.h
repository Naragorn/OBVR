#pragma once

#include "obse/PluginInterface.h"

// The news in the main menu (docs/news.md): the text platform/UpdateFetch
// brought, once, in the game's own message box - it grows with its text and
// needs neither MenuQue nor a file of OBVR's. What is decided: core/NewsNotice.h.
namespace obvr::game {

// A task of xOBSE's, once a frame; after the native menus' own.
void InstallNewsNotice(const obse::Interface* api);

// Whether the update notice may open at this start: both answers are in and
// no news goes ahead of it.
bool UpdateNoticeMayOpen();
// The update notice is up: news that wait go first at the next start.
void NoteUpdateNoticeShown();

}  // namespace obvr::game
