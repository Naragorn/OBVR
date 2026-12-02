// The multisampled stand-in for the water's reflection map on a real
// Direct3D 9 device: the calls the engine makes around its reflection render,
// sent through render/WaterReflectionStandIn.cpp as the SetRenderTarget hook
// sends them, and the map read back afterwards. A slanted white triangle on
// black has texels of two colours with one sample a texel and texels in
// between with several - that is the whole point of the unit, counted here.
//
// Runs against whatever d3d9.dll the loader finds: Windows' own, or DXVK's
// when its d3d9.dll lies beside the test (what the game runs on).

#include <windows.h>

#include <d3d9.h>

#include <cstdio>

#include "render/WaterReflectionStandIn.h"

using namespace obvr::render;

namespace {

unsigned g_failures = 0;
unsigned g_checks = 0;

void Check(bool condition, const char* message) {
	++g_checks;
	if (!condition) {
		++g_failures;
		std::printf("FAIL: %s\n", message);
	}
}

constexpr UINT kSize = 64;
constexpr UINT kCreateRenderTarget = 28;
constexpr UINT kStretchRect = 34;
constexpr UINT kSetRenderTarget = 37;

IDirect3DDevice9* g_device = nullptr;
IDirect3DSurface9* g_back = nullptr;
IDirect3DSurface9* g_backDepth = nullptr;
IDirect3DTexture9* g_mapTexture = nullptr;
IDirect3DSurface9* g_map = nullptr;
IDirect3DSurface9* g_mapDepth = nullptr;
IDirect3DSurface9* g_readback = nullptr;
IDirect3DTexture9* g_otherTexture = nullptr;
IDirect3DSurface9* g_other = nullptr;
WaterStandInSetTargetFn g_realSetTarget = nullptr;
bool g_refuseOtherTargets = false;

// One entry of the device's table replaced; the old entry returned.
void* Patch(UINT index, void* value) {
	void** table = *reinterpret_cast<void***>(g_device);
	DWORD old = 0;
	VirtualProtect(&table[index], sizeof(void*), PAGE_READWRITE, &old);
	void* before = table[index];
	table[index] = value;
	VirtualProtect(&table[index], sizeof(void*), old, &old);
	return before;
}

HRESULT __stdcall RefusedCreateRenderTarget(void*, UINT, UINT, D3DFORMAT, D3DMULTISAMPLE_TYPE, DWORD, BOOL,
                                            IDirect3DSurface9**, HANDLE*) {
	return D3DERR_INVALIDCALL;
}

HRESULT __stdcall RefusedStretchRect(void*, IDirect3DSurface9*, const RECT*, IDirect3DSurface9*, const RECT*,
                                     D3DTEXTUREFILTERTYPE) {
	return D3DERR_INVALIDCALL;
}

// The device's own SetRenderTarget, as the hook's "original"; on demand it
// takes nothing but the engine's own surfaces.
SInt32 __stdcall OriginalSetTarget(void* self, UInt32 index, void* surface) {
	if (g_refuseOtherTargets && surface != g_map && surface != g_back && surface != g_other) return D3DERR_INVALIDCALL;
	return g_realSetTarget(self, index, surface);
}

// The engine's SetRenderTarget(0, surface) as the hook sends it on.
HRESULT EngineSetTarget(IDirect3DSurface9* surface) {
	return SetRenderTargetThroughWaterStandIn(OriginalSetTarget, g_device, 0, surface, surface == g_back, false);
}

struct Vertex {
	float x, y, z, rhw;
	DWORD color;
};

void DrawTriangle(float shift) {
	const Vertex triangle[3] = {{4.3f + shift, 4.2f, 0.5f, 1.0f, 0xFFFFFFFF},
	                            {60.1f + shift, 20.7f, 0.5f, 1.0f, 0xFFFFFFFF},
	                            {10.6f + shift, 58.4f, 0.5f, 1.0f, 0xFFFFFFFF}};
	g_device->SetFVF(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);
	g_device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	g_device->SetRenderState(D3DRS_LIGHTING, FALSE);
	g_device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	g_device->SetTexture(0, nullptr);
	g_device->BeginScene();
	g_device->DrawPrimitiveUP(D3DPT_TRIANGLELIST, 1, triangle, sizeof(Vertex));
	g_device->EndScene();
}

// The map bound with its depth buffer, cleared, one triangle drawn - the
// engine's reflection render in small.
void EngineRendersIntoMap() {
	EngineSetTarget(g_map);
	g_device->SetDepthStencilSurface(g_mapDepth);
	g_device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF000000, 1.0f, 0);
	DrawTriangle(0.0f);
}

void EngineLeavesMap() {
	EngineSetTarget(g_back);
	g_device->SetDepthStencilSurface(g_backDepth);
}

struct MapCount {
	unsigned white = 0;
	unsigned between = 0;
	bool read = false;
};

MapCount ReadMap() {
	MapCount out;
	if (FAILED(g_device->GetRenderTargetData(g_map, g_readback))) return out;
	D3DLOCKED_RECT lock{};
	if (FAILED(g_readback->LockRect(&lock, nullptr, D3DLOCK_READONLY))) return out;
	for (UINT y = 0; y < kSize; ++y) {
		const DWORD* row = reinterpret_cast<const DWORD*>(static_cast<const BYTE*>(lock.pBits) + y * lock.Pitch);
		for (UINT x = 0; x < kSize; ++x) {
			const unsigned red = (row[x] >> 16) & 0xFF;
			if (red == 255) ++out.white;
			else if (red != 0) ++out.between;
		}
	}
	g_readback->UnlockRect();
	out.read = true;
	return out;
}

void BlackenMap() {
	g_device->ColorFill(g_map, nullptr, 0xFF000000);
}

IDirect3DSurface9* BoundTarget() {
	IDirect3DSurface9* surface = nullptr;
	g_device->GetRenderTarget(0, &surface);
	if (surface != nullptr) surface->Release();
	return surface;
}

IDirect3DSurface9* BoundDepth() {
	IDirect3DSurface9* surface = nullptr;
	g_device->GetDepthStencilSurface(&surface);
	if (surface != nullptr) surface->Release();
	return surface;
}

bool MakeDevice() {
	WNDCLASSA windowClass{};
	windowClass.lpfnWndProc = DefWindowProcA;
	windowClass.hInstance = GetModuleHandleA(nullptr);
	windowClass.lpszClassName = "ObvrWaterStandInTest";
	RegisterClassA(&windowClass);
	HWND window = CreateWindowA(windowClass.lpszClassName, "", WS_OVERLAPPEDWINDOW, 0, 0, 128, 128, nullptr,
	                            nullptr, windowClass.hInstance, nullptr);
	IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
	if (window == nullptr || d3d == nullptr) return false;
	D3DPRESENT_PARAMETERS present{};
	present.Windowed = TRUE;
	present.SwapEffect = D3DSWAPEFFECT_DISCARD;
	present.BackBufferFormat = D3DFMT_X8R8G8B8;
	present.BackBufferWidth = 128;
	present.BackBufferHeight = 128;
	present.EnableAutoDepthStencil = TRUE;
	present.AutoDepthStencilFormat = D3DFMT_D24S8;
	present.hDeviceWindow = window;
	if (FAILED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, window, D3DCREATE_HARDWARE_VERTEXPROCESSING,
	                             &present, &g_device))) {
		return false;
	}
	D3DADAPTER_IDENTIFIER9 adapter{};
	d3d->GetAdapterIdentifier(D3DADAPTER_DEFAULT, 0, &adapter);
	std::printf("device: %s (%s)\n", adapter.Description, adapter.Driver);
	return SUCCEEDED(g_device->GetRenderTarget(0, &g_back)) &&
	       SUCCEEDED(g_device->GetDepthStencilSurface(&g_backDepth)) &&
	       SUCCEEDED(g_device->CreateTexture(kSize, kSize, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
	                                         D3DPOOL_DEFAULT, &g_mapTexture, nullptr)) &&
	       SUCCEEDED(g_mapTexture->GetSurfaceLevel(0, &g_map)) &&
	       SUCCEEDED(g_device->CreateTexture(kSize / 2, kSize / 2, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8,
	                                         D3DPOOL_DEFAULT, &g_otherTexture, nullptr)) &&
	       SUCCEEDED(g_otherTexture->GetSurfaceLevel(0, &g_other)) &&
	       SUCCEEDED(g_device->CreateDepthStencilSurface(kSize, kSize, D3DFMT_D24S8, D3DMULTISAMPLE_NONE, 0, FALSE,
	                                                     &g_mapDepth, nullptr)) &&
	       SUCCEEDED(g_device->CreateOffscreenPlainSurface(kSize, kSize, D3DFMT_A8R8G8B8, D3DPOOL_SYSTEMMEM,
	                                                       &g_readback, nullptr));
}

// One sample a texel, as the engine renders: the red state.
unsigned TestEngineAlone() {
	ReleaseWaterStandIn();
	BlackenMap();
	{
		const WaterReflectionCaptureScope capture(0);
		EngineRendersIntoMap();
		Check(!WaterStandInStanding() && BoundTarget() == g_map, "setting 0: the map itself is bound");
		EngineLeavesMap();
	}
	const MapCount count = ReadMap();
	std::printf("one sample a texel:    %u white texels, %u in between\n", count.white, count.between);
	Check(count.read && count.white > 500, "the triangle is in the map");
	Check(count.between == 0, "one sample a texel: no texel between black and white");
	Check(WaterStandInResolves() == 0, "nothing was resolved");
	return count.white;
}

// Four samples a texel, the engine leaving the map inside its render.
void TestStandInResolvedOnLeave(unsigned whiteAlone) {
	ReleaseWaterStandIn();
	BlackenMap();
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(WaterStandInStanding(), "the stand-in stands for the map");
		Check(BoundTarget() != g_map && BoundTarget() != nullptr, "another surface than the map is bound");
		Check(BoundDepth() != g_mapDepth, "the engine's depth buffer is held back");
		EngineLeavesMap();
		Check(!WaterStandInStanding(), "the engine's next target ends the stand-in");
		Check(BoundTarget() == g_back, "the engine's next target is bound");
		Check(BoundDepth() == g_backDepth, "the engine's own depth buffer is bound again");
	}
	const MapCount count = ReadMap();
	std::printf("four samples a texel:  %u white texels, %u in between\n", count.white, count.between);
	Check(count.read && count.between > 40, "four samples a texel: the edges' texels lie between black and white");
	Check(count.white > whiteAlone * 8 / 10 && count.white <= whiteAlone, "the triangle's inside is as it was");
	Check(WaterStandInResolves() == 1, "resolved once");
}

// The engine leaves its render with the map still bound: resolved at the end.
void TestStandInResolvedAtEnd() {
	ReleaseWaterStandIn();
	BlackenMap();
	const D3DVIEWPORT9 engineViewport{2, 3, 60, 59, 0.0f, 1.0f};
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		g_device->SetViewport(&engineViewport);
	}
	Check(!WaterStandInStanding(), "the end of the render ends the stand-in");
	Check(BoundTarget() == g_map, "the map takes the stand-in's place");
	Check(BoundDepth() == g_mapDepth, "with the depth buffer the engine asked for");
	D3DVIEWPORT9 viewport{};
	g_device->GetViewport(&viewport);
	Check(viewport.X == 2 && viewport.Y == 3 && viewport.Width == 60 && viewport.Height == 59,
	      "and the engine's viewport");
	const MapCount count = ReadMap();
	Check(count.read && count.between > 40 && count.white > 500, "the map holds the resolved picture");
	Check(WaterStandInResolves() == 1, "resolved once");
	EngineLeavesMap();
	Check(BoundTarget() == g_back && WaterStandInResolves() == 1, "leaving afterwards resolves nothing more");
}

// The map bound a second time while the stand-in stands: both draws are in it.
void TestMapBoundAgain(unsigned whiteAlone) {
	ReleaseWaterStandIn();
	BlackenMap();
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		IDirect3DSurface9* first = BoundTarget();
		EngineSetTarget(g_map);
		Check(BoundTarget() == first && WaterStandInStanding(), "the map bound again keeps the stand-in");
		g_device->Clear(0, nullptr, D3DCLEAR_ZBUFFER, 0, 1.0f, 0);
		DrawTriangle(3.0f);
		EngineLeavesMap();
	}
	const MapCount count = ReadMap();
	Check(count.read && count.white > whiteAlone, "the first and the second draw are both in the map");
	Check(WaterStandInResolves() == 1, "resolved once");
}

// Another target in the middle of the render and the map again: the stand-in
// goes on with the picture and the depth it held.
void TestMapAfterAnotherTarget(unsigned whiteAlone) {
	ReleaseWaterStandIn();
	BlackenMap();
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		EngineSetTarget(g_other);
		g_device->SetDepthStencilSurface(g_mapDepth);
		Check(!WaterStandInStanding() && BoundTarget() == g_other, "another target of the render is bound as it is");
		EngineSetTarget(g_map);
		g_device->SetDepthStencilSurface(g_mapDepth);
		Check(WaterStandInStanding(), "the map bound after it has its stand-in again");
		DrawTriangle(3.0f);
		EngineLeavesMap();
	}
	const MapCount count = ReadMap();
	Check(count.read && count.white > whiteAlone && count.between > 40, "both draws are in the map, with their samples");
	Check(WaterStandInResolves() == 2, "resolved at each leaving");
}

// Another target first: it has the render's one stand-in, the map is the engine's own.
void TestAnotherTargetFirst(unsigned whiteAlone) {
	ReleaseWaterStandIn();
	BlackenMap();
	{
		const WaterReflectionCaptureScope capture(4);
		EngineSetTarget(g_other);
		Check(WaterStandInStanding(), "the render's first target has the stand-in");
		EngineRendersIntoMap();
		Check(!WaterStandInStanding() && BoundTarget() == g_map, "a second surface in the same render has none");
		EngineLeavesMap();
	}
	const MapCount count = ReadMap();
	Check(count.read && count.white == whiteAlone && count.between == 0, "and holds the engine's own picture");
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(WaterStandInStanding(), "the next render starts anew");
		EngineLeavesMap();
	}
}

// The device's multisample antialiasing off, as an engine without antialiasing leaves it.
void TestAntialiasStateOff() {
	ReleaseWaterStandIn();
	BlackenMap();
	g_device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, FALSE);
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		EngineLeavesMap();
	}
	DWORD state = 1;
	g_device->GetRenderState(D3DRS_MULTISAMPLEANTIALIAS, &state);
	Check(state == FALSE, "the render state is as the engine left it");
	g_device->SetRenderState(D3DRS_MULTISAMPLEANTIALIAS, TRUE);
	const MapCount count = ReadMap();
	Check(count.read && count.between > 40, "the samples are used although the state was off");
}

// Outside the reflection render the map is bound as it is.
void TestOutsideCapture() {
	ReleaseWaterStandIn();
	BeginWaterReflectionCapture(4);
	EndWaterReflectionCapture();
	EngineSetTarget(g_map);
	Check(BoundTarget() == g_map && !WaterStandInStanding(), "outside the render the map itself is bound");
	EngineLeavesMap();
	const WaterReflectionCaptureScope capture(4);
	EngineSetTarget(g_back);
	Check(BoundTarget() == g_back && !WaterStandInStanding(), "the back buffer is no map");
}

// The refusals: every one leaves the engine's own render standing.
void TestRefusals(unsigned whiteAlone) {
	ReleaseWaterStandIn();
	BlackenMap();
	void* create = Patch(kCreateRenderTarget, reinterpret_cast<void*>(&RefusedCreateRenderTarget));
	for (int round = 0; round < 2; ++round) {
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(!WaterStandInStanding() && BoundTarget() == g_map, "a stand-in the device will not make: the map itself");
		EngineLeavesMap();
	}
	Patch(kCreateRenderTarget, create);
	MapCount count = ReadMap();
	Check(count.read && count.white == whiteAlone && count.between == 0, "and the engine's picture is in it");
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(!WaterStandInStanding(), "a refused stand-in is not asked for again");
		EngineLeavesMap();
	}

	ReleaseWaterStandIn();
	BlackenMap();
	g_refuseOtherTargets = true;
	{
		const WaterReflectionCaptureScope capture(4);
		const HRESULT result = EngineSetTarget(g_map);
		Check(SUCCEEDED(result) && !WaterStandInStanding() && BoundTarget() == g_map,
		      "a stand-in the device will not bind: the map itself, the call still good");
		g_device->SetDepthStencilSurface(g_mapDepth);
		Check(BoundDepth() == g_mapDepth, "with the engine's depth buffer");
		g_device->Clear(0, nullptr, D3DCLEAR_TARGET | D3DCLEAR_ZBUFFER, 0xFF000000, 1.0f, 0);
		DrawTriangle(0.0f);
		EngineLeavesMap();
	}
	g_refuseOtherTargets = false;
	count = ReadMap();
	Check(count.read && count.white == whiteAlone && count.between == 0, "and the engine's picture is in it");

	ReleaseWaterStandIn();
	BlackenMap();
	void* stretch = Patch(kStretchRect, reinterpret_cast<void*>(&RefusedStretchRect));
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(WaterStandInStanding(), "the stand-in stands");
		EngineLeavesMap();
		Check(!WaterStandInStanding() && BoundTarget() == g_back && BoundDepth() == g_backDepth,
		      "a resolve the device refuses still ends the stand-in cleanly");
	}
	Patch(kStretchRect, stretch);
	Check(WaterStandInResolves() == 0, "nothing counted as resolved");
	{
		const WaterReflectionCaptureScope capture(4);
		EngineRendersIntoMap();
		Check(!WaterStandInStanding() && BoundTarget() == g_map, "and that stand-in is not used again");
		EngineLeavesMap();
	}
	count = ReadMap();
	Check(count.read && count.white == whiteAlone && count.between == 0, "the next render is the engine's own");
}

}  // namespace

int main() {
	if (!MakeDevice()) {
		// Not a pass: a machine without a Direct3D 9 device cannot run this.
		std::printf("NOT RUN: no Direct3D 9 device could be made here\n");
		return 77;
	}
	g_realSetTarget = reinterpret_cast<WaterStandInSetTargetFn>((*reinterpret_cast<void***>(g_device))[kSetRenderTarget]);
	const unsigned whiteAlone = TestEngineAlone();
	TestStandInResolvedOnLeave(whiteAlone);
	TestStandInResolvedAtEnd();
	TestMapBoundAgain(whiteAlone);
	TestMapAfterAnotherTarget(whiteAlone);
	TestAnotherTargetFirst(whiteAlone);
	TestAntialiasStateOff();
	TestOutsideCapture();
	TestRefusals(whiteAlone);
	ReleaseWaterStandIn();
	std::printf("%u checks, %u failures\n", g_checks, g_failures);
	return g_failures == 0 ? 0 : 1;
}
