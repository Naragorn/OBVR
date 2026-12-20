#include "render/TabletQuad.h"

#include <vector>

#include "core/Log.h"
#include "game/ItemIcons.h"
#include "core/Rotation.h"
#include "platform/Win32Min.h"
#include "render/ControllerProjection.h"
#include "render/D3D11Types.h"
#include "render/D3D9Types.h"
#include "render/DdsImage.h"
#include "render/InterfaceRenderHook.h"
#include "render/NearClip.h"
#include "test/HandScriptRuntime.h"
#include "vr/MirrorCameraIcons.h"
#include "vr/MirrorDust.h"
#include "vr/MirrorPage.h"
#include "vr/TabletPaper.h"

namespace obvr::render {
namespace {

// The texture coordinate has three parts: u and v, and q for the mirror's
// glass laid through its picture's camera (vr/MirrorGlassMap.h); 1 for every
// other piece, where the device ignores it.
struct TabletVertex {
	float x, y, z, rhw;
	UInt32 colour;
	float u, v, q;
};
static_assert(sizeof(TabletVertex) == 32, "XYZRHW|DIFFUSE|TEX1|TEXCOORDSIZE3(0) is a 32-byte vertex");
// D3DFVF_XYZRHW | D3DFVF_DIFFUSE | D3DFVF_TEX1 | D3DFVF_TEXCOORDSIZE3(0).
constexpr UInt32 kFvfXyzRhwDiffuseTex1 = 0x004 | 0x040 | 0x100 | 0x10000;

// D3DTA_TEXTURE: the stage's texture as its argument (d3d9types.h).
constexpr UInt32 kTaTexture = 2;
// The laid glass's states (d3d9types.h): D3DTSS_TEXTURETRANSFORMFLAGS with
// D3DTTFF_COUNT3 | D3DTTFF_PROJECTED (u and v divided by q per pixel), and
// D3DTADDRESS_BORDER with D3DSAMP_BORDERCOLOR black past the texture's edge.
constexpr UInt32 kTssTextureTransformFlags = 24;
constexpr UInt32 kTtffDisable = 0;
constexpr UInt32 kTtffCount3Projected = 3 | 256;
constexpr UInt32 kTextureAddressBorder = 4;
constexpr UInt32 kSamplerBorderColor = 4;

// The eye's viewport: the device's, or the eye's half on a single-pass frame.
bool EyeViewport(void* device, const ControllerModels::WorldView& view, d3d9::Viewport& viewport) {
	auto getViewport = d3d9::Method<d3d9::GetViewportFn>(device, d3d9::kDeviceGetViewport);
	if (getViewport == nullptr || d3d11::Failed(getViewport(device, &viewport))) {
		return false;
	}
	if (view.hasEyeRect) {
		viewport.x = view.eyeRectX;
		viewport.y = view.eyeRectY;
		viewport.width = view.eyeRectWidth;
		viewport.height = view.eyeRectHeight;
	}
	return viewport.width != 0 && viewport.height != 0;
}

// A piece in one eye: its corners (in the strip's order, or around for a fan
// when the near plane cut it), how many, and whether it is drawn as a fan.
struct EyePiece {
	TabletVertex at[kNearClipMaxVertices];
	UInt32 count = 0;
	bool fan = false;
};

// A piece's corners into the eye's pixels, cut at the near plane
// (render/NearClip.h, docs/flicker-inventory.md TAB-5). `corners` carries the
// colour, u, v and q of each corner. Behind: nothing of it in front of this
// eye - not drawn, and no refusal. False only for a corner that will not
// project after the cut (no use of w left), which refuses the eye as before.
bool ProjectPiece(const TabletQuadPiece& piece, const TabletVertex (&corners)[4], const ControllerModels::WorldView& view,
                  const d3d9::Matrix4& projection, const d3d9::Viewport& viewport, EyePiece& out, PieceInEye& verdict) {
	const ControllerModels::WorldController& hand = view.hands[1];
	const NiMatrix33 toEye = InverseRotation(view.eyeRot);
	ClipVertex quad[4];
	for (int i = 0; i < 4; ++i) {
		// ControllerVertexToGame's axes, the formula the mirror's camera shares.
		const NiPoint3 world = vr::GlassCornerInWorld(hand.pos, hand.rot, view.unitsPerMetre, piece.corners[i]);
		const ClipCoords c = ClipThroughD3D(toEye * (world - view.eyePos), projection.m);
		quad[i] = ClipVertex{c.x, c.y, c.z, c.w, corners[i].u, corners[i].v, corners[i].q};
	}
	const NearClipResult cut = ClipQuadNear(quad);
	verdict = cut.verdict;
	out.count = cut.count;
	out.fan = cut.verdict == PieceInEye::Cut;
	for (UInt32 i = 0; i < cut.count; ++i) {
		const ClipVertex& v = cut.out[i];
		EyePixel pixel;
		if (!PixelOfClip(ClipCoords{v.x, v.y, v.z, v.w}, static_cast<float>(viewport.x), static_cast<float>(viewport.y),
		                 static_cast<float>(viewport.width), static_cast<float>(viewport.height), viewport.minZ,
		                 viewport.maxZ, pixel)) {
			return false;
		}
		out.at[i] = TabletVertex{pixel.x, pixel.y, pixel.depth, pixel.rhw, corners[0].colour, v.u, v.v, v.q};
	}
	return true;
}

// The game's page paper as a texture on the device (vr/TabletPaper.h): the
// file through the engine's opener, decoded on the CPU, its colour weighed
// by its alpha (the pieces go over the eye premultiplied, as the layer does),
// into a managed texture in A8R8G8B8's order. Null when any step fails.
void* MakePaperTexture(void* device) {
	if (device == nullptr) {
		return nullptr;
	}
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	const long long before = ReadPerformanceCounter();
	std::vector<UInt8> bytes;
	std::vector<Pixel> pixels;
	UInt32 width = 0;
	UInt32 height = 0;
	if (!game::ReadGameFile(vr::kTabletPaperFile, bytes) ||
	    !DecodeDds(bytes.data(), static_cast<UInt32>(bytes.size()), pixels, width, height) ||
	    width != static_cast<UInt32>(vr::kTabletPaperSide) || height != static_cast<UInt32>(vr::kTabletPaperSide)) {
		OBVR_LOG("Tablet: the paper %s %s - the tablet's own pieces keep their plain colour", vr::kTabletPaperFile,
		         bytes.empty() ? "did not open" : "is not a 1024 by 1024 DDS this reads");
		return nullptr;
	}
	auto create = d3d9::Method<d3d9::CreateTextureFn>(device, d3d9::kDeviceCreateTexture);
	void* texture = nullptr;
	if (create == nullptr || d3d11::Failed(create(device, width, height, 1, 0, d3d9::kFormatA8R8G8B8,
	                                              d3d9::kPoolManaged, &texture, nullptr)) ||
	    texture == nullptr) {
		OBVR_LOG("Tablet: no texture for the paper - the tablet's own pieces keep their plain colour");
		return nullptr;
	}
	auto lock = d3d9::Method<d3d9::TextureLockRectFn>(texture, d3d9::kTextureLevelLockRect);
	auto unlock = d3d9::Method<d3d9::TextureUnlockRectFn>(texture, d3d9::kTextureLevelUnlockRect);
	d3d9::LockedRect locked{};
	if (lock == nullptr || unlock == nullptr || d3d11::Failed(lock(texture, 0, &locked, nullptr, 0)) ||
	    locked.bits == nullptr) {
		d3d11::Release(texture);
		OBVR_LOG("Tablet: the paper's texture did not lock - the tablet's own pieces keep their plain colour");
		return nullptr;
	}
	for (UInt32 y = 0; y < height; ++y) {
		UInt8* row = static_cast<UInt8*>(locked.bits) + y * static_cast<UInt32>(locked.pitch);
		for (UInt32 x = 0; x < width; ++x) {
			const Pixel& p = pixels[y * width + x];
			row[4 * x + 0] = static_cast<UInt8>(p.b * p.a / 255);
			row[4 * x + 1] = static_cast<UInt8>(p.g * p.a / 255);
			row[4 * x + 2] = static_cast<UInt8>(p.r * p.a / 255);
			row[4 * x + 3] = p.a;
		}
	}
	unlock(texture, 0);
	const double ms = ticksPerSecond > 0 ? 1000.0 * static_cast<double>(ReadPerformanceCounter() - before) /
	                                           static_cast<double>(ticksPerSecond)
	                                     : 0.0;
	OBVR_LOG("Tablet: the game's paper %s on the tablet's own pieces (%u bytes, %ux%u), made in %.1f ms",
	         vr::kTabletPaperFile, static_cast<UInt32>(bytes.size()), width, height, ms);
	return texture;
}

// Texels made on the CPU (premultiplied, A8R8G8B8's order in a word) into a
// managed texture on the device. Null when a step fails; `what` names it in
// the log, `without` says what the tablet does then.
void* MakeCpuTexture(void* device, UInt32 width, UInt32 height, const UInt32* texels, const char* what,
                     const char* without) {
	auto create = d3d9::Method<d3d9::CreateTextureFn>(device, d3d9::kDeviceCreateTexture);
	void* texture = nullptr;
	if (create == nullptr || d3d11::Failed(create(device, width, height, 1, 0, d3d9::kFormatA8R8G8B8, d3d9::kPoolManaged,
	                                              &texture, nullptr)) ||
	    texture == nullptr) {
		OBVR_LOG("Tablet: no texture for %s - %s", what, without);
		return nullptr;
	}
	auto lock = d3d9::Method<d3d9::TextureLockRectFn>(texture, d3d9::kTextureLevelLockRect);
	auto unlock = d3d9::Method<d3d9::TextureUnlockRectFn>(texture, d3d9::kTextureLevelUnlockRect);
	d3d9::LockedRect locked{};
	if (lock == nullptr || unlock == nullptr || d3d11::Failed(lock(texture, 0, &locked, nullptr, 0)) ||
	    locked.bits == nullptr) {
		d3d11::Release(texture);
		OBVR_LOG("Tablet: the texture for %s did not lock - %s", what, without);
		return nullptr;
	}
	for (UInt32 y = 0; y < height; ++y) {
		UInt8* row = static_cast<UInt8*>(locked.bits) + y * static_cast<UInt32>(locked.pitch);
		for (UInt32 x = 0; x < width; ++x) {
			const UInt32 t = texels[y * width + x];
			row[4 * x + 0] = static_cast<UInt8>(t & 0xFFu);
			row[4 * x + 1] = static_cast<UInt8>((t >> 8) & 0xFFu);
			row[4 * x + 2] = static_cast<UInt8>((t >> 16) & 0xFFu);
			row[4 * x + 3] = static_cast<UInt8>(t >> 24);
		}
	}
	unlock(texture, 0);
	return texture;
}

double MillisecondsSince(long long before) {
	static const long long ticksPerSecond = ReadPerformanceFrequency();
	return ticksPerSecond > 0 ? 1000.0 * static_cast<double>(ReadPerformanceCounter() - before) /
	                                static_cast<double>(ticksPerSecond)
	                          : 0.0;
}

// The mirror's dust as a texture on the device (vr/MirrorDust.h): made once on
// the CPU. Null when any step fails (the glass then has no dust).
void* MakeDustTexture(void* device) {
	if (device == nullptr) {
		return nullptr;
	}
	const long long before = ReadPerformanceCounter();
	constexpr UInt32 side = vr::kMirrorDustSide;
	std::vector<UInt32> texels(side * side);
	vr::FillMirrorDust(texels.data(), side);
	void* texture = MakeCpuTexture(device, side, side, texels.data(), "the mirror's dust", "the glass stays clean");
	if (texture != nullptr) {
		OBVR_LOG("Tablet: the mirror's dust made on the CPU (%ux%u), in %.2f ms", side, side, MillisecondsSince(before));
	}
	return texture;
}

// The camera's icons as a texture on the device (vr/MirrorCameraIcons.h),
// made the same way. Null when any step fails (the glass then shows no
// buttons; its gestures and the A button still work).
void* MakeCameraIconsTexture(void* device) {
	if (device == nullptr) {
		return nullptr;
	}
	const long long before = ReadPerformanceCounter();
	std::vector<UInt32> texels(vr::kMirrorIconsWidth * vr::kMirrorIconsHeight);
	vr::FillMirrorCameraIcons(texels.data());
	void* texture = MakeCpuTexture(device, vr::kMirrorIconsWidth, vr::kMirrorIconsHeight, texels.data(),
	                               "the camera's buttons", "the mirror shows none; tap or swipe the glass, or press A");
	if (texture != nullptr) {
		OBVR_LOG("Tablet: the camera's buttons made on the CPU (%ux%u), in %.2f ms", vr::kMirrorIconsWidth,
		         vr::kMirrorIconsHeight, MillisecondsSince(before));
	}
	return texture;
}

// The first eye the tablet went into, said once: its pieces and the first's corners.
void SayFirstDrawn(bool leftEye, UInt32 count, const EyePiece& first, const d3d9::Viewport& viewport) {
	const TabletVertex* const v = first.at;
	OBVR_LOG("Tablet: drawn into the %s eye with the game's projection - %u piece(s), the first's corners at %.0f,%.0f %.0f,%.0f "
	         "%.0f,%.0f %.0f,%.0f, viewport %ux%u",
	         leftEye ? "left" : "right", count, static_cast<double>(v[0].x), static_cast<double>(v[0].y),
	         static_cast<double>(v[1].x), static_cast<double>(v[1].y), static_cast<double>(v[2].x),
	         static_cast<double>(v[2].y), static_cast<double>(v[3].x), static_cast<double>(v[3].y), viewport.width,
	         viewport.height);
}

// What a piece is drawn with. Camera: the icons' texture times the piece's
// colour (vr/MirrorCameraUi.h). GlassLaid: the reflection laid through its
// picture's camera, with projective coordinates.
enum class PieceKind : UInt8 { Plain, Layer, Paper, Dust, Glass, GlassLaid, Camera };

// The textures a piece may be drawn from this eye (null: not made, or no
// reflection): the dust, the camera's icons, the reflection, the game's paper,
// the layer.
struct PieceTextures {
	void* dust;
	void* icons;
	void* glass;
	void* paper;
	void* layer;
};

// A piece's kind and texture. False for the dust or the camera's icons while
// their texture is not made: the piece is not drawn.
bool PieceLookOf(const TabletQuadPiece& piece, const PieceTextures& t, PieceKind& kind, void*& texture) {
	if ((piece.dust && t.dust == nullptr) || (piece.camera && t.icons == nullptr)) {
		return false;
	}
	const bool onPaper = piece.paper && t.paper != nullptr;
	const bool reflects = piece.glass && t.glass != nullptr;
	kind = piece.dust     ? PieceKind::Dust
	       : piece.camera ? PieceKind::Camera
	       : reflects     ? PieceKind::Glass
	       : onPaper      ? PieceKind::Paper
	       : piece.textured && !piece.paper ? PieceKind::Layer
	                                        : PieceKind::Plain;
	texture = piece.dust ? t.dust : piece.camera ? t.icons : reflects ? t.glass : onPaper ? t.paper : t.layer;
	return true;
}

// Where a piece's projected corners lie in the eye's pixels, and the eye's
// viewport and place: what the mirror's pass reads of this eye (MirrorPage).
vr::GlassOnScreen GlassSeenIn(const EyePiece& piece, const d3d9::Viewport& viewport, const NiPoint3& eye) {
	vr::GlassOnScreen s;
	s.drawn = true;
	s.minX = s.maxX = piece.at[0].x;
	s.minY = s.maxY = piece.at[0].y;
	for (UInt32 i = 0; i < piece.count; ++i) {
		const TabletVertex& c = piece.at[i];
		s.minX = c.x < s.minX ? c.x : s.minX;
		s.maxX = c.x > s.maxX ? c.x : s.maxX;
		s.minY = c.y < s.minY ? c.y : s.minY;
		s.maxY = c.y > s.maxY ? c.y : s.maxY;
	}
	s.viewportX = static_cast<float>(viewport.x);
	s.viewportY = static_cast<float>(viewport.y);
	s.viewportWidth = static_cast<float>(viewport.width);
	s.viewportHeight = static_cast<float>(viewport.height);
	s.eye = eye;
	return s;
}

// The room the view's hands stand in (vr/MirrorRoomLogic.h).
vr::MirrorRoom RoomOf(const ControllerModels::WorldView& view) {
	vr::MirrorRoom room;
	room.valid = view.roomValid;
	if (room.valid) {
		room.rot = view.roomRot;
		room.pos = view.roomPos;
	}
	return room;
}

// The glass piece with the reflection. Without a picture's camera (MirrorSteady
// 0) the picture is stuck to its corners, flipped as a mirror shows it
// (vr::GlassTexCoords). With one, each corner as the glass stands now is
// projected through that camera - a camera in the room placed through the
// room as it stands now (vr::PictureViewForDraw), so the run carries the
// picture with the glass - (vr::MapGlassCorners) and the piece drawn
// projectively; a glass that cannot be mapped is drawn plain dark instead,
// never with a picture wrapped round. `laid` counts the draws with a camera:
// all, with a corner past the picture, not mapped.
void LayGlass(const TabletQuadPiece& piece, const MirrorGlassUv& uv, const ControllerModels::WorldView& view,
              TabletVertex (&v)[4], PieceKind& kind, void*& texture, UInt32 (&laid)[3]) {
	if (!uv.view.valid) {
		float u[4];
		float w[4];
		vr::GlassTexCoords(uv.rect, u, w, !uv.unflipped);
		for (int corner = 0; corner < 4; ++corner) {
			v[corner].u = u[corner];
			v[corner].v = w[corner];
		}
		return;
	}
	const ControllerModels::WorldController& hand = view.hands[1];
	NiPoint3 world[4];
	for (int i = 0; i < 4; ++i) {
		world[i] = vr::GlassCornerInWorld(hand.pos, hand.rot, view.unitsPerMetre, piece.corners[i]);
	}
	float s[4];
	float t[4];
	float q[4];
	const vr::GlassMap map = vr::MapGlassCorners(vr::PictureViewForDraw(uv.view, RoomOf(view)), world, s, t, q);
	++laid[0];
	if (map != vr::GlassMap::Inside && map != vr::GlassMap::Outside) {
		++laid[2];
		kind = PieceKind::Plain;
		texture = nullptr;
		for (TabletVertex& corner : v) {
			corner.colour = piece.colour;
		}
		return;
	}
	laid[1] += map == vr::GlassMap::Outside ? 1u : 0u;
	kind = PieceKind::GlassLaid;
	for (int corner = 0; corner < 4; ++corner) {
		v[corner].u = s[corner];
		v[corner].v = t[corner];
		v[corner].q = q[corner];
	}
}

// The pieces over the eye's picture, the device's states captured before and
// put back after: a layer's piece takes the layer's colour and alpha, a
// paper's the paper's times its vertices', a plain one its vertices'; the
// dust and the glass's reflection their own texture's, as the layer's does.
// `textures[i]` is the texture of piece i (none for a plain one).
bool DrawPieces(void* device, void* const* textures, const PieceKind* kinds, const EyePiece* pieces, UInt32 count) {
	auto createBlock = d3d9::Method<d3d9::CreateStateBlockFn>(device, d3d9::kDeviceCreateStateBlock);
	auto setState = d3d9::Method<d3d9::SetRenderStateFn>(device, d3d9::kDeviceSetRenderState);
	auto setStage = d3d9::Method<d3d9::SetTextureStageStateFn>(device, d3d9::kDeviceSetTextureStageState);
	auto setSampler = d3d9::Method<d3d9::SetSamplerStateFn>(device, d3d9::kDeviceSetSamplerState);
	auto setTexture = d3d9::Method<d3d9::SetTextureFn>(device, d3d9::kDeviceSetTexture);
	auto setFvf = d3d9::Method<d3d9::SetFVFFn>(device, d3d9::kDeviceSetFVF);
	auto setVertexShader = d3d9::Method<d3d9::SetVertexShaderFn>(device, d3d9::kDeviceSetVertexShader);
	auto setPixelShader = d3d9::Method<d3d9::SetPixelShaderFn>(device, d3d9::kDeviceSetPixelShader);
	auto beginScene = d3d9::Method<d3d9::SceneBracketFn>(device, d3d9::kDeviceBeginScene);
	auto endScene = d3d9::Method<d3d9::SceneBracketFn>(device, d3d9::kDeviceEndScene);
	auto draw = d3d9::Method<d3d9::DrawPrimitiveUPFn>(device, d3d9::kDeviceDrawPrimitiveUP);
	void* block = nullptr;
	if (createBlock == nullptr || setState == nullptr || setStage == nullptr || setSampler == nullptr ||
	    setTexture == nullptr || setFvf == nullptr || setVertexShader == nullptr || setPixelShader == nullptr ||
	    beginScene == nullptr || endScene == nullptr || draw == nullptr ||
	    d3d11::Failed(createBlock(device, d3d9::kStateBlockTypeAll, &block)) || block == nullptr) {
		return false;
	}

	// The layer's colour is already weighed by its alpha (HudLayer's capture:
	// one, then what remains), so it goes over the eye as premultiplied:
	// one, inverse source alpha. Tested against the world's depth, so what
	// stands in front - the tapping hand - hides it; never written into it.
	setVertexShader(device, nullptr);
	setPixelShader(device, nullptr);
	setTexture(device, 0, nullptr);
	setStage(device, 0, d3d9::kTssColorOp, d3d9::kTopSelectArg1);
	setStage(device, 0, d3d9::kTssColorArg1, kTaTexture);
	setStage(device, 0, d3d9::kTssAlphaOp, d3d9::kTopSelectArg1);
	setStage(device, 0, d3d9::kTssAlphaArg1, kTaTexture);
	setStage(device, 1, d3d9::kTssColorOp, d3d9::kTopDisable);
	setStage(device, 1, d3d9::kTssAlphaOp, d3d9::kTopDisable);
	setSampler(device, 0, d3d9::kSamplerAddressU, d3d9::kTextureAddressClamp);
	setSampler(device, 0, d3d9::kSamplerAddressV, d3d9::kTextureAddressClamp);
	setSampler(device, 0, kSamplerBorderColor, 0xFF000000u);
	setSampler(device, 0, d3d9::kSamplerMagFilter, d3d9::kTexFilterLinear);
	setSampler(device, 0, d3d9::kSamplerMinFilter, d3d9::kTexFilterLinear);
	setState(device, d3d9::kRenderStateZEnable, 1);
	setState(device, d3d9::kRenderStateZWriteEnable, 0);
	setState(device, d3d9::kRenderStateZFunc, d3d9::kCmpLessEqual);
	setState(device, d3d9::kRenderStateAlphaTestEnable, 0);
	setState(device, d3d9::kRenderStateAlphaBlendEnable, 1);
	setState(device, d3d9::kRenderStateSeparateAlphaBlendEnable, 0);
	setState(device, d3d9::kRenderStateSrcBlend, d3d9::kBlendOne);
	setState(device, d3d9::kRenderStateDestBlend, d3d9::kBlendInvSrcAlpha);
	setState(device, d3d9::kRenderStateFogEnable, 0);
	setState(device, d3d9::kRenderStateLighting, 0);
	setState(device, d3d9::kRenderStateCullMode, d3d9::kCullNone);
	setState(device, d3d9::kRenderStateStencilEnable, 0);
	setState(device, d3d9::kRenderStateScissorTestEnable, 0);
	setState(device, d3d9::kRenderStateClipping, 0);
	setState(device, d3d9::kRenderStateClipPlaneEnable, 0);
	setState(device, d3d9::kRenderStateColorWriteEnable, d3d9::kColorWriteAll);
	setFvf(device, kFvfXyzRhwDiffuseTex1);
	const bool openedScene = !d3d11::Failed(beginScene(device));
	bool drawn = count > 0;
	setStage(device, 0, d3d9::kTssColorArg2, d3d9::kTaDiffuse);
	setStage(device, 0, d3d9::kTssAlphaArg2, d3d9::kTaDiffuse);
	for (UInt32 i = 0; i < count; ++i) {
		const bool onPaper = kinds[i] == PieceKind::Paper;
		const bool laid = kinds[i] == PieceKind::GlassLaid;
		const bool glass = kinds[i] == PieceKind::Glass || laid;
		const bool tinted = onPaper || glass || kinds[i] == PieceKind::Camera;
		const UInt32 argument = kinds[i] == PieceKind::Plain ? d3d9::kTaDiffuse : kTaTexture;
		const UInt32 op = tinted ? d3d9::kTopModulate : d3d9::kTopSelectArg1;
		// The laid glass divides u and v by q per pixel, and reads black past
		// the texture's edge (the texture is black outside its picture too).
		setStage(device, 0, kTssTextureTransformFlags, laid ? kTtffCount3Projected : kTtffDisable);
		setSampler(device, 0, d3d9::kSamplerAddressU, laid ? kTextureAddressBorder : d3d9::kTextureAddressClamp);
		setSampler(device, 0, d3d9::kSamplerAddressV, laid ? kTextureAddressBorder : d3d9::kTextureAddressClamp);
		setTexture(device, 0, textures[i]);
		setStage(device, 0, d3d9::kTssColorOp, op);
		// The reflection: its colour under the glass's tint, opaque whatever
		// alpha the frame it was copied from held (the vertices' alpha).
		setStage(device, 0, d3d9::kTssAlphaOp, glass ? d3d9::kTopSelectArg2 : op);
		setStage(device, 0, d3d9::kTssColorArg1, argument);
		setStage(device, 0, d3d9::kTssAlphaArg1, argument);
		// Whole: the two triangles of the strip, as always; cut at the near
		// plane: a fan around its 3 to 5 corners.
		const EyePiece& piece = pieces[i];
		drawn = !d3d11::Failed(draw(device, piece.fan ? d3d9::kPrimitiveTriangleFan : d3d9::kPrimitiveTriangleStrip,
		                            piece.fan ? piece.count - 2 : 2, piece.at, sizeof(TabletVertex))) &&
		        drawn;
	}
	if (openedScene) {
		endScene(device);
	}
	setTexture(device, 0, nullptr);
	auto apply = d3d9::Method<d3d9::StateBlockMethodFn>(block, d3d9::kStateBlockApply);
	if (apply != nullptr) {
		apply(block);
	}
	d3d11::Release(block);
	return drawn;
}

}  // namespace

void* TabletQuad::Paper(void* device) {
	if (!m_paperTried) {
		m_paperTried = true;
		m_paper = MakePaperTexture(device);
	}
	return m_paper;
}

void* TabletQuad::Dust(void* device) {
	if (!m_dustTried) {
		m_dustTried = true;
		m_dust = MakeDustTexture(device);
	}
	return m_dust;
}

void* TabletQuad::CameraIcons(void* device) {
	if (!m_cameraIconsTried) {
		m_cameraIconsTried = true;
		m_cameraIcons = MakeCameraIconsTexture(device);
	}
	return m_cameraIcons;
}

bool TabletQuad::DrawIntoWorld(void* device, const ControllerModels::WorldView& view, bool leftEye) {
	const long long before = ReadPerformanceCounter();
	const bool drawn = DrawEye(device, view, leftEye);
	if (drawn && m_frame.mirrorUp) {
		const long long ticks = ReadPerformanceCounter() - before;
		m_mirrorDrawTicks += ticks;
		m_mirrorDrawWorst = ticks > m_mirrorDrawWorst ? ticks : m_mirrorDrawWorst;
		++m_mirrorDraws;
	}
	return drawn;
}

bool TabletQuad::DrawEye(void* device, const ControllerModels::WorldView& view, bool leftEye) {
	if (!m_frame.valid || m_frame.texture == nullptr || device == nullptr || !view.eyeValid ||
	    !view.hands[1].valid) {
		return false;
	}
	// Intentional omission counts as handled so the fallback overlay stays off.
	if (m_frame.hidden) {
		m_eyes |= leftEye ? 1u : 2u;
		return true;
	}
	// The projection the eye's picture was drawn with, as the controllers
	// take it - or, when the last perspective one set is no longer the world
	// camera's, the one this frame's first eye was drawn with. In menus the
	// 2D pass between the eyes' captures draws the player's figure through a
	// perspective of its own (seen 2026-11-17, single pass: the right eye
	// refused); a single pass draws both eyes through the one projection.
	d3d9::Matrix4 projection{};
	d3d9::Viewport viewport{};
	EyePiece pieces[kTabletPieces];
	PieceKind kinds[kTabletPieces] = {};
	void* textures[kTabletPieces] = {};
	void* const paper = Paper(device);
	void* const dust = Dust(device);
	const int picture = vr::GlassPictureFor(leftEye, m_glassTexture[1] != nullptr);
	void* const glass = m_glassTexture[picture];
	UInt32 count = 0;
	const bool fresh = LastPerspectiveProjection(projection.m) && PerspectiveMatchesCamera(projection.m, view.tanHalfWidth);
	if (fresh) {
		m_projection = projection;
		m_projectionSerial = m_serial;
	} else if (m_projectionSerial == m_serial) {
		projection = m_projection;
	}
	const bool haveProjection = fresh || m_projectionSerial == m_serial;
	const bool haveViewport = haveProjection && EyeViewport(device, view, viewport);
	bool projected = haveViewport;
	vr::GlassOnScreen glassSeen;
	UInt32 cutPieces = 0;
	UInt32 behindPieces = 0;
	for (UInt32 i = 0; projected && i < kTabletPieces; ++i) {
		const TabletQuadPiece& piece = m_frame.pieces[i];
		if (!piece.valid) {
			continue;
		}
		// The icons made the first time a piece asks for them (Prepare makes them
		// at the main menu when the mirror is on).
		const PieceTextures own{dust, piece.camera ? CameraIcons(device) : nullptr, glass, paper, m_frame.texture};
		if (!PieceLookOf(piece, own, kinds[count], textures[count])) {
			continue;  // no dust texture: the glass stays clean; no icons: no buttons
		}
		const bool reflects = kinds[count] == PieceKind::Glass;
		const UInt32 colour = reflects ? m_glassShade : kinds[count] == PieceKind::Paper ? piece.tint : piece.colour;
		// Each corner's colour, u, v and q first (the laid glass's from its
		// world corners), then the corners projected and cut at the near plane.
		TabletVertex corners[4];
		for (int c = 0; c < 4; ++c) {
			corners[c] = TabletVertex{0.0f, 0.0f, 0.0f, 0.0f, colour, piece.u[c], piece.v[c], 1.0f};
		}
		if (reflects) {
			LayGlass(piece, m_glassUv[picture], view, corners, kinds[count], textures[count], m_glassLaid);
		}
		PieceInEye verdict = PieceInEye::Behind;
		projected = ProjectPiece(piece, corners, view, projection, viewport, pieces[count], verdict);
		if (!projected || verdict == PieceInEye::Behind) {
			behindPieces += projected ? 1u : 0u;
			continue;  // nothing of it in front of this eye: not drawn here, and no refusal
		}
		cutPieces += verdict == PieceInEye::Cut ? 1u : 0u;
		if (piece.glass) {
			glassSeen = GlassSeenIn(pieces[count], viewport, view.eyePos);
		}
		++count;
	}
	if (!projected || (count == 0 && behindPieces == 0)) {
		NoteRefused(leftEye, !haveProjection ? "no world projection on the device this frame"
		                     : !haveViewport ? "no viewport"
		                     : !projected    ? "a corner past the near plane would not project"
		                                     : "no piece to draw");
		return false;
	}
	NoteNearCut(leftEye, cutPieces, behindPieces);
	if (count > 0 && !DrawPieces(device, textures, kinds, pieces, count)) {
		return false;
	}
	m_eyes |= leftEye ? 1u : 2u;
	if (glassSeen.drawn) {
		m_glassSeen[leftEye ? 0 : 1] = glassSeen;
		m_glassHandPos = view.hands[1].pos;
		m_glassHandRot = view.hands[1].rot;
		m_glassUnitsPerMetre = view.unitsPerMetre;
		m_glassRoom = RoomOf(view);
	}
	if (!m_reported && count > 0 && pieces[0].count >= 4) {
		m_reported = true;
		SayFirstDrawn(leftEye, count, pieces[0], viewport);
	}
	return true;
}

// The eyes' draws with the mirror page up since the last mark, said at a
// hand-script mark (the camera's buttons' cost, docs/mirror-spec.md 20.6):
// how many, the mean and the worst on the CPU, and the pieces drawn.
void TabletQuad::SayDrawCost() {
	if (!test::HandScriptMarkedThisFrame() || m_mirrorDraws == 0) {
		return;
	}
	static const long long perSecond = ReadPerformanceFrequency();
	const double perMs = perSecond > 0 ? static_cast<double>(perSecond) / 1000.0 : 1.0;
	UInt32 pieces = 0;
	for (const TabletQuadPiece& piece : m_frame.pieces) {
		pieces += piece.valid ? 1u : 0u;
	}
	OBVR_LOG("Tablet: drawn into %u eye(s) with the mirror page up since the last mark - %.4f ms mean, %.4f worst "
	         "(CPU); %u piece(s) this frame",
	         m_mirrorDraws, static_cast<double>(m_mirrorDrawTicks) / perMs / static_cast<double>(m_mirrorDraws),
	         static_cast<double>(m_mirrorDrawWorst) / perMs, pieces);
	m_mirrorDrawTicks = 0;
	m_mirrorDrawWorst = 0;
	m_mirrorDraws = 0;
}

// An eye that got nothing of the tablet this frame, and why: the overlay
// stands in (vr::TabletOnOverlay). Said with the tablet's frame, the first
// several times - one line a session could not tell the reasons apart.
void TabletQuad::NoteRefused(bool leftEye, const char* why) {
	if (m_refusedLines == 0) {
		return;
	}
	--m_refusedLines;
	OBVR_LOG("Tablet: not drawn into the %s eye at the tablet's frame %u (%s) - the overlay shows it",
	         leftEye ? "left" : "right", m_serial, why);
}

// The near plane cutting the tablet in an eye (render/NearClip.h): said as it
// begins and as it ends, with the tablet's frame and how long, the first
// several times - what a headset run reads to see that the eye kept the
// tablet where it once went without it (docs/flicker-inventory.md TAB-5).
void TabletQuad::NoteNearCut(bool leftEye, UInt32 cutPieces, UInt32 behindPieces) {
	UInt32& from = m_cutFrom[leftEye ? 0 : 1];
	const bool cut = cutPieces > 0 || behindPieces > 0;
	if (cut == (from != 0)) {
		return;
	}
	if (m_cutLines > 0) {
		--m_cutLines;
		if (cut) {
			OBVR_LOG("Tablet: the %s eye's near plane cuts it from the tablet's frame %u - %u piece(s) cut, %u wholly "
			         "nearer, the rest drawn as it stands",
			         leftEye ? "left" : "right", m_serial, cutPieces, behindPieces);
		} else {
			OBVR_LOG("Tablet: the %s eye's near plane no longer cuts it at the tablet's frame %u (cut for %u frame(s))",
			         leftEye ? "left" : "right", m_serial, m_serial - from);
		}
	}
	from = cut ? m_serial : 0;
}

}  // namespace obvr::render
