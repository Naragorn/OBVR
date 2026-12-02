#include "render/MirrorPhoto.h"

#include <atomic>
#include <cstdio>
#include <ctime>
#include <vector>

#include "core/Log.h"
#include "platform/Win32Min.h"
#include "render/D3D11Types.h"
#include "render/D3D9Types.h"
#include "stage/PngStream.h"

namespace obvr::render {
namespace {

// D3DFMT_X8R8G8B8 (d3d9types.h): the back buffer's usual format, and the
// mirror's texture takes the back buffer's (render/MirrorGlassPass.cpp).
constexpr UInt32 kFormatX8R8G8B8 = 22;
// zlib's level for the photo: 6, the default - a 1024 picture in well under
// a second on the writer's thread.
constexpr int kPngLevel = 6;

struct PhotoState {
	void* surface = nullptr;  // the system-memory copy, frame N to N + lag
	vr::MirrorPhotoCrop crop;
	char lens[16] = "";
	bool mirrored = false;  // flipped left to right at the read (the selfie, as its glass shows it)
	long long copiedTicks = 0;
	double copyMs = 0.0;
	// The writer's side: the rows, the size and the lens, filled by the read and
	// owned by the thread until it clears `writing`.
	std::atomic<bool> writing{false};
	std::vector<UInt8> rgb;
	UInt32 width = 0;
	UInt32 height = 0;
	unsigned sameSecond = 0;
	long long lastSecond = 0;
};

PhotoState& State() {
	static PhotoState s;
	return s;
}

double MsSince(long long start) {
	static const long long perSecond = ReadPerformanceFrequency();
	return perSecond > 0 ? 1000.0 * static_cast<double>(ReadPerformanceCounter() - start) / static_cast<double>(perSecond)
	                     : 0.0;
}

// "Documents\My Games\Oblivion\OBVR Photos" when the game's folder there
// exists, else "OBVR Photos" beside Oblivion.exe; made when missing.
bool PhotoFolder(char* out, DWORD size) {
	char profile[260] = {};
	if (GetEnvironmentVariableA("USERPROFILE", profile, sizeof(profile)) != 0) {
		char games[300];
		std::snprintf(games, sizeof(games), "%s\\Documents\\My Games\\Oblivion", profile);
		if (GetFileAttributesA(games) != 0xFFFFFFFFu) {
			std::snprintf(out, size, "%s\\OBVR Photos", games);
			CreateDirectoryA(out, nullptr);  // there already, or made; a failure shows when the file is written
			return true;
		}
	}
	char exe[260] = {};
	const DWORD length = GetModuleFileNameA(nullptr, exe, sizeof(exe));
	if (length == 0 || length >= sizeof(exe)) {
		return false;
	}
	for (DWORD i = length; i > 0; --i) {
		if (exe[i - 1] == '\\' || exe[i - 1] == '/') {
			exe[i - 1] = 0;
			break;
		}
	}
	std::snprintf(out, size, "%s\\OBVR Photos", exe);
	CreateDirectoryA(out, nullptr);
	return true;
}

bool WritePng(const char* path, const PhotoState& s) {
	std::FILE* file = nullptr;
	if (fopen_s(&file, path, "wb") != 0 || file == nullptr) {
		return false;
	}
	stage::PngStream png;
	bool ok = png.Open([file](const void* bytes, std::size_t count) { return std::fwrite(bytes, 1, count, file) == count; },
	                   static_cast<int>(s.width), static_cast<int>(s.height), kPngLevel);
	for (UInt32 y = 0; ok && y < s.height; ++y) {
		ok = png.WriteRow(s.rgb.data() + static_cast<std::size_t>(y) * s.width * 3);
	}
	ok = ok && png.Close();
	ok = std::fclose(file) == 0 && ok;
	return ok;
}

// The writer's thread, one a photo: the name from the local time, the file,
// one line.
DWORD __stdcall WriterMain(void*) {
	PhotoState& s = State();
	const long long start = ReadPerformanceCounter();
	const std::time_t now = std::time(nullptr);
	std::tm local{};
	localtime_s(&local, &now);
	s.sameSecond = static_cast<long long>(now) == s.lastSecond ? s.sameSecond + 1 : 1;
	s.lastSecond = static_cast<long long>(now);
	char folder[300];
	char name[64];
	char path[400];
	const bool named = PhotoFolder(folder, sizeof(folder)) &&
	                   vr::MirrorPhotoName(name, sizeof(name), local.tm_year + 1900, local.tm_mon + 1, local.tm_mday,
	                                       local.tm_hour, local.tm_min, local.tm_sec, s.sameSecond);
	if (named) {
		std::snprintf(path, sizeof(path), "%s\\%s", folder, name);
	}
	const bool written = named && WritePng(path, s);
	if (written) {
		OBVR_LOG("Mirror: photo saved, %ux%u, %s - %s (written in %.0f ms on its own thread)", s.width, s.height,
		         s.lens, path, MsSince(start));
	} else {
		OBVR_LOG("Mirror: the photo could not be written (%s)", named ? path : "no folder for it");
	}
	s.writing.store(false);
	return 0;
}

}  // namespace

bool CopyMirrorPhoto(void* device, void* textureSurface, UInt32 side, UInt32 format, const vr::MirrorPhotoCrop& crop,
                     const char* lens, bool mirrored) {
	PhotoState& s = State();
	DropMirrorPhoto();
	if (format != kFormatX8R8G8B8 && format != d3d9::kFormatA8R8G8B8) {
		OBVR_LOG("Mirror: no photo - the picture's format (%u) is not one a photo is made from", format);
		return false;
	}
	if (!crop.valid || crop.left + crop.width > side || crop.top + crop.height > side || textureSurface == nullptr) {
		return false;
	}
	const long long start = ReadPerformanceCounter();
	auto createPlain = d3d9::Method<d3d9::CreateOffscreenPlainSurfaceFn>(device, d3d9::kDeviceCreateOffscreenPlainSurface);
	auto getData = d3d9::Method<d3d9::GetRenderTargetDataFn>(device, d3d9::kDeviceGetRenderTargetData);
	if (createPlain == nullptr || getData == nullptr ||
	    d3d11::Failed(createPlain(device, side, side, format, d3d9::kPoolSystemMem, &s.surface, nullptr)) ||
	    s.surface == nullptr) {
		s.surface = nullptr;
		OBVR_LOG("Mirror: no photo - no memory for its copy (%ux%u)", side, side);
		return false;
	}
	if (d3d11::Failed(getData(device, textureSurface, s.surface))) {
		DropMirrorPhoto();
		OBVR_LOG("Mirror: no photo - the picture's copy was refused");
		return false;
	}
	s.crop = crop;
	s.mirrored = mirrored;
	std::snprintf(s.lens, sizeof(s.lens), "%s", lens != nullptr ? lens : "");
	s.copyMs = MsSince(start);
	s.copiedTicks = ReadPerformanceCounter();
	return true;
}

void ReadMirrorPhoto() {
	PhotoState& s = State();
	if (s.surface == nullptr) {
		return;
	}
	if (s.writing.load()) {
		DropMirrorPhoto();
		OBVR_LOG("Mirror: no photo - the last one is still being written");
		return;
	}
	const long long start = ReadPerformanceCounter();
	auto lockRect = d3d9::Method<d3d9::LockRectFn>(s.surface, d3d9::kSurfaceLockRect);
	auto unlockRect = d3d9::Method<d3d9::UnlockRectFn>(s.surface, d3d9::kSurfaceUnlockRect);
	d3d9::LockedRect locked{};
	if (lockRect == nullptr || unlockRect == nullptr ||
	    d3d11::Failed(lockRect(s.surface, &locked, nullptr, d3d9::kLockReadOnly)) || locked.bits == nullptr) {
		DropMirrorPhoto();
		OBVR_LOG("Mirror: no photo - its copy could not be read");
		return;
	}
	s.width = s.crop.width;
	s.height = s.crop.height;
	s.rgb.resize(static_cast<std::size_t>(s.width) * s.height * 3);
	for (UInt32 y = 0; y < s.height; ++y) {
		const auto* row = reinterpret_cast<const UInt32*>(static_cast<const UInt8*>(locked.bits) +
		                                                 static_cast<SInt32>(s.crop.top + y) * locked.pitch) +
		                  s.crop.left;
		vr::MirrorPhotoRowToRgb(row, s.width, s.rgb.data() + static_cast<std::size_t>(y) * s.width * 3, s.mirrored);
	}
	unlockRect(s.surface);
	const double readMs = MsSince(start);
	const double waitedMs = MsSince(s.copiedTicks);
	DropMirrorPhoto();
	s.writing.store(true);
	HANDLE thread = CreateThread(nullptr, 0, &WriterMain, nullptr, 0, nullptr);
	if (thread == nullptr) {
		s.writing.store(false);
		OBVR_LOG("Mirror: no photo - no thread to write it on");
		return;
	}
	CloseHandle(thread);
	OBVR_LOG("Mirror: photo taken (%s), %ux%u - the copy %.2f ms, read %.2f ms %.0f ms later, on the render thread",
	         s.lens, s.width, s.height, s.copyMs, readMs, waitedMs);
}

void DropMirrorPhoto() {
	d3d11::Release(State().surface);
	State().surface = nullptr;
}

bool MirrorPhotoBusy() { return State().surface != nullptr || State().writing.load(); }

}  // namespace obvr::render
