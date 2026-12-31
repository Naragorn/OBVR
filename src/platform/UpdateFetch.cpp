#include "platform/UpdateFetch.h"

#include "core/AtomicFlag.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/UpdateNotice.h"
#include "platform/PluginPath.h"
#include "platform/Win32Min.h"

namespace obvr::platform {
namespace {

// winhttp.h (Windows SDK 10.0.26100.0), spelled out because the SDK-free
// build has no header for it and the DLL is loaded at run time anyway.
using HInternet = void*;
using WinHttpOpenFn = HInternet(__stdcall*)(const wchar_t* agent, DWORD accessType,
                                                const wchar_t* proxy, const wchar_t* bypass,
                                                DWORD flags);
using WinHttpConnectFn = HInternet(__stdcall*)(HInternet session, const wchar_t* server,
                                                   UInt16 port, DWORD reserved);
using WinHttpOpenRequestFn = HInternet(__stdcall*)(HInternet connect, const wchar_t* verb,
                                                       const wchar_t* object,
                                                       const wchar_t* version,
                                                       const wchar_t* referrer,
                                                       const wchar_t** acceptTypes, DWORD flags);
using WinHttpSendRequestFn = BOOL(__stdcall*)(HInternet request, const wchar_t* headers,
                                                  DWORD headersLength, void* optional,
                                                  DWORD optionalLength, DWORD totalLength,
                                                  UInt32 context);
using WinHttpReceiveResponseFn = BOOL(__stdcall*)(HInternet request, void* reserved);
using WinHttpQueryHeadersFn = BOOL(__stdcall*)(HInternet request, DWORD infoLevel,
                                                   const wchar_t* name, void* buffer,
                                                   DWORD* bufferLength, DWORD* index);
using WinHttpReadDataFn = BOOL(__stdcall*)(HInternet request, void* buffer, DWORD toRead,
                                               DWORD* read);
using WinHttpSetTimeoutsFn = BOOL(__stdcall*)(HInternet handle, int resolve, int connect,
                                                  int send, int receive);
using WinHttpCloseHandleFn = BOOL(__stdcall*)(HInternet handle);

constexpr DWORD kAccessTypeDefaultProxy = 0;
constexpr DWORD kAccessTypeAutomaticProxy = 4;  // Windows 8.1 and later
constexpr UInt16 kHttpsPort = 443;
constexpr DWORD kFlagSecure = 0x00800000;
constexpr DWORD kQueryStatusCode = 19;
constexpr DWORD kQueryFlagNumber = 0x20000000;

AtomicFlag g_started;
AtomicFlag g_done;
char g_tag[32] = {};
// The answer carries the release notes and the asset list after the tag;
// the tag sits near the top, so a cut-off answer still has it. The news come
// into it after the tag has been taken out, and are far shorter.
char g_body[32768];
// Written before g_done, read after it.
news::News& FetchedNews() {
	static news::News s_news;
	return s_news;
}

struct WinHttp {
	WinHttpOpenFn open = nullptr;
	WinHttpConnectFn connect = nullptr;
	WinHttpOpenRequestFn openRequest = nullptr;
	WinHttpSendRequestFn send = nullptr;
	WinHttpReceiveResponseFn receive = nullptr;
	WinHttpQueryHeadersFn query = nullptr;
	WinHttpReadDataFn read = nullptr;
	WinHttpSetTimeoutsFn timeouts = nullptr;
	WinHttpCloseHandleFn close = nullptr;

	bool Load() {
		const HMODULE module = LoadLibraryA("winhttp.dll");
		if (module == nullptr) {
			OBVR_LOG("Update check: winhttp.dll could not be loaded - no update notice");
			return false;
		}
		const bool all = Take(module, "WinHttpOpen", open) && Take(module, "WinHttpConnect", connect) &&
		                 Take(module, "WinHttpOpenRequest", openRequest) && Take(module, "WinHttpSendRequest", send) &&
		                 Take(module, "WinHttpReceiveResponse", receive) && Take(module, "WinHttpQueryHeaders", query) &&
		                 Take(module, "WinHttpReadData", read) && Take(module, "WinHttpSetTimeouts", timeouts) &&
		                 Take(module, "WinHttpCloseHandle", close);
		if (!all) {
			OBVR_LOG("Update check: winhttp.dll lacks an export - no update notice");
		}
		return all;
	}

private:
	template <typename Fn>
	static bool Take(HMODULE module, const char* name, Fn& out) {
		out = reinterpret_cast<Fn>(GetProcAddress(module, name));
		return out != nullptr;
	}
};

// One GET over HTTPS; the answer's body into g_body, ended with a null. The
// HTTP status, 0 without an answer.
DWORD Get(const WinHttp& http, HInternet session, const wchar_t* host, const wchar_t* object, const wchar_t* headers,
          UInt32& length) {
	DWORD status = 0;
	length = 0;
	HInternet connection = http.connect(session, host, kHttpsPort, 0);
	HInternet request = connection == nullptr
	                        ? nullptr
	                        : http.openRequest(connection, L"GET", object, nullptr, nullptr, nullptr, kFlagSecure);
	if (request != nullptr && http.send(request, headers, static_cast<DWORD>(-1), nullptr, 0, 0, 0) &&
	    http.receive(request, nullptr)) {
		DWORD size = sizeof(status);
		http.query(request, kQueryStatusCode | kQueryFlagNumber, nullptr, &status, &size, nullptr);
		if (status == 200) {
			DWORD got = 0;
			while (length + 1 < sizeof(g_body) &&
			       http.read(request, g_body + length, sizeof(g_body) - 1 - length, &got) && got > 0) {
				length += got;
			}
		}
	}
	g_body[length] = '\0';
	if (request != nullptr) {
		http.close(request);
	}
	if (connection != nullptr) {
		http.close(connection);
	}
	return status;
}

void FetchRelease(const WinHttp& http, HInternet session) {
	UInt32 length = 0;
	const DWORD status = Get(http, session, L"api.github.com", L"/repos/Naragorn/OBVR/releases/latest",
	                         L"Accept: application/vnd.github+json\r\n", length);
	char tag[sizeof(g_tag)];
	if (status != 200) {
		OBVR_LOG("Update check: no answer from GitHub (HTTP status %u) - no update notice",
		         static_cast<unsigned>(status));
	} else if (!update::ExtractTagName(g_body, length, tag, sizeof(tag))) {
		OBVR_LOG("Update check: the answer (%u bytes) carried no readable tag_name", length);
	} else {
		for (UInt32 i = 0; i < sizeof(tag); ++i) {
			g_tag[i] = tag[i];
		}
		OBVR_LOG("Update check: latest release %s, running %s - %s", g_tag, OBVR_VERSION_STRING,
		         update::IsNewerVersion(g_tag, OBVR_VERSION_STRING) ? "an update is available"
		                                                            : "up to date");
	}
}

void TakeNews(UInt32 length) {
	switch (news::Read(g_body, length, FetchedNews())) {
		case news::Reading::None:
			OBVR_LOG("News: none");
			break;
		case news::Reading::Unreadable:
			OBVR_LOG("News: %u bytes that are no news (docs/news.md)", length);
			break;
		case news::Reading::News:
			break;  // game/NewsNotice.cpp says what becomes of it
	}
}

void FetchNews(const WinHttp& http, HInternet session) {
	UInt32 length = 0;
	const DWORD status = Get(http, session, L"raw.githubusercontent.com", L"/Naragorn/OBVR/main/news.txt",
	                         L"Accept: text/plain\r\n", length);
	if (status == 200 || status == 404) {  // 404, the ordinary case: nobody has written any
		TakeNews(length);
	} else {
		OBVR_LOG("News: no answer from GitHub (HTTP status %u)", static_cast<unsigned>(status));
	}
}

void AskGitHub(bool forNews) {
	WinHttp http;
	if (!http.Load()) {
		return;
	}
	// GitHub rejects a request without a User-Agent; it asks for the
	// application's name there.
	const wchar_t* const agent = L"OBVR-update-check";
	HInternet session = http.open(agent, kAccessTypeAutomaticProxy, nullptr, nullptr, 0);
	if (session == nullptr) {
		session = http.open(agent, kAccessTypeDefaultProxy, nullptr, nullptr, 0);
	}
	if (session == nullptr) {
		OBVR_LOG("Update check: WinHttpOpen failed - no update notice");
		return;
	}
	http.timeouts(session, 5000, 5000, 5000, 5000);
	FetchRelease(http, session);
	if (forNews) {
		FetchNews(http, session);
	}
	http.close(session);
}

// [Debug] PretendNews: a file beside OBVR.dll in place of GitHub's.
void ReadPretendedNews(const char* name) {
	char path[512];
	DWORD length = 0;
	HANDLE file = BuildPluginPath(name, path, sizeof(path))
	                  ? CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr)
	                  : InvalidHandle();
	if (file != InvalidHandle()) {
		if (!ReadFile(file, g_body, sizeof(g_body) - 1, &length, nullptr)) {
			length = 0;
		}
		CloseHandle(file);
	}
	OBVR_LOG("Update check: [Debug] PretendNews=%s - nobody is asked", name);
	TakeNews(length);
}

DWORD __stdcall Fetch(void*) {
	const Config& config = GetConfig();
	if (config.pretendNews[0] != '\0') {
		ReadPretendedNews(config.pretendNews);
	} else {
		// A harness run hears no real news: the box would stand in front of
		// every scenario that starts in the main menu.
		AskGitHub(!HarnessRunActive());
	}
	g_done.Set(true);
	return 0;
}

}  // namespace

void StartUpdateCheck() {
	if (g_started.Get()) {
		return;
	}
	g_started.Set(true);
	HANDLE thread = CreateThread(nullptr, 0, &Fetch, nullptr, 0, nullptr);
	if (thread == nullptr) {
		OBVR_LOG("Update check: the thread could not be started - no update notice");
		return;
	}
	CloseHandle(thread);
}

bool UpdateCheckDone() { return g_done.Get(); }

bool LatestNews(news::News& out) {
	if (!g_done.Get() || FetchedNews().number == 0) {
		return false;
	}
	out = FetchedNews();
	return true;
}

bool LatestReleaseTag(char* out, UInt32 capacity) {
	if (!g_done.Get() || g_tag[0] == '\0' || out == nullptr || capacity == 0) {
		return false;
	}
	UInt32 i = 0;
	for (; g_tag[i] != '\0' && i + 1 < capacity; ++i) {
		out[i] = g_tag[i];
	}
	out[i] = '\0';
	return g_tag[i] == '\0';
}

}  // namespace obvr::platform
