#pragma once

#include "core/NewsNotice.h"
#include "core/Types.h"

// Asks GitHub once, on a thread of its own, which OBVR release is the latest
// (GET https://api.github.com/repos/Naragorn/OBVR/releases/latest), so the
// main menu can say when a newer one is out, and then for the news
// (GET https://raw.githubusercontent.com/Naragorn/OBVR/main/news.txt,
// docs/news.md). Nothing is sent but the requests themselves: no identifiers,
// no settings, no telemetry. Switched off with [Updates] CheckForUpdates=0.
//
// winhttp.dll is loaded at run time, so a system without it - or without a
// network - only costs one log line.
namespace obvr::platform {

// Starts the two requests. Returns at once; further calls do nothing.
void StartUpdateCheck();

// Both answers are in, or have failed.
bool UpdateCheckDone();

// Then: the news, false when there are none.
bool LatestNews(news::News& out);

// Once both are done and the release had a readable tag: copies it (e.g. "v0.2.3")
// and returns true. False while it is still running, or when it failed.
bool LatestReleaseTag(char* out, UInt32 capacity);

}  // namespace obvr::platform
