// The menu shade's entry points and its cheap case, the darkening pass: a
// shade with a black tone (MenuShade.h, ShadeOnlyDarkens) is a black quad
// blended over each eye, no copy aside and no shader. Kept out of
// EyeMirror.cpp, which is over the file limit (tests/function-sizes.txt).
#include "render/EyeMirror.h"

#include "core/Log.h"
#include "render/D3D11Types.h"
#include "render/D3D9Types.h"
#include "render/MenuShade.h"

namespace obvr::render {

namespace {

d3d9::SetRenderStateFn StateSetter(void* d) { return d3d9::Method<d3d9::SetRenderStateFn>(d, d3d9::kDeviceSetRenderState); }
d3d9::SetTextureStageStateFn StageSetter(void* d) {
	return d3d9::Method<d3d9::SetTextureStageStateFn>(d, d3d9::kDeviceSetTextureStageState);
}

bool DarkenPipelineReachable(void* d) {
	return StateSetter(d) != nullptr && StageSetter(d) != nullptr &&
	       d3d9::Method<d3d9::SetTextureFn>(d, d3d9::kDeviceSetTexture) != nullptr &&
	       d3d9::Method<d3d9::SetFVFFn>(d, d3d9::kDeviceSetFVF) != nullptr &&
	       d3d9::Method<d3d9::SetVertexShaderFn>(d, d3d9::kDeviceSetVertexShader) != nullptr &&
	       d3d9::Method<d3d9::SetPixelShaderFn>(d, d3d9::kDeviceSetPixelShader) != nullptr;
}

// Fixed function, the vertex colour straight through, blended ZERO /
// INVSRCALPHA onto colour channels only, every test that could reject the
// draw off. Only after DarkenPipelineReachable.
void SetDarkenPipeline(void* gameDevice) {
	auto setState = StateSetter(gameDevice);
	auto setStage = StageSetter(gameDevice);
	auto setTexture = d3d9::Method<d3d9::SetTextureFn>(gameDevice, d3d9::kDeviceSetTexture);
	auto setFvf = d3d9::Method<d3d9::SetFVFFn>(gameDevice, d3d9::kDeviceSetFVF);
	auto setVertexShader = d3d9::Method<d3d9::SetVertexShaderFn>(gameDevice, d3d9::kDeviceSetVertexShader);
	auto setPixelShader = d3d9::Method<d3d9::SetPixelShaderFn>(gameDevice, d3d9::kDeviceSetPixelShader);
	setVertexShader(gameDevice, nullptr);
	setPixelShader(gameDevice, nullptr);
	setTexture(gameDevice, 0, nullptr);
	setStage(gameDevice, 0, d3d9::kTssColorOp, d3d9::kTopSelectArg1);
	setStage(gameDevice, 0, d3d9::kTssColorArg1, d3d9::kTaDiffuse);
	setStage(gameDevice, 0, d3d9::kTssAlphaOp, d3d9::kTopSelectArg1);
	setStage(gameDevice, 0, d3d9::kTssAlphaArg1, d3d9::kTaDiffuse);
	setStage(gameDevice, 1, d3d9::kTssColorOp, d3d9::kTopDisable);
	setStage(gameDevice, 1, d3d9::kTssAlphaOp, d3d9::kTopDisable);
	setState(gameDevice, d3d9::kRenderStateZEnable, 0);
	setState(gameDevice, d3d9::kRenderStateZWriteEnable, 0);
	setState(gameDevice, d3d9::kRenderStateAlphaTestEnable, 0);
	setState(gameDevice, d3d9::kRenderStateAlphaBlendEnable, 1);
	setState(gameDevice, d3d9::kRenderStateSeparateAlphaBlendEnable, 0);
	setState(gameDevice, d3d9::kRenderStateBlendOp, d3d9::kBlendOpAdd);
	setState(gameDevice, d3d9::kRenderStateSrcBlend, d3d9::kBlendZero);
	setState(gameDevice, d3d9::kRenderStateDestBlend, d3d9::kBlendInvSrcAlpha);
	setState(gameDevice, d3d9::kRenderStateFogEnable, 0);
	setState(gameDevice, d3d9::kRenderStateLighting, 0);
	setState(gameDevice, d3d9::kRenderStateCullMode, d3d9::kCullNone);
	setState(gameDevice, d3d9::kRenderStateStencilEnable, 0);
	setState(gameDevice, d3d9::kRenderStateScissorTestEnable, 0);
	setState(gameDevice, d3d9::kRenderStateClipping, 0);
	setState(gameDevice, d3d9::kRenderStateClipPlaneEnable, 0);
	setState(gameDevice, d3d9::kRenderStateColorWriteEnable, d3d9::kColorWriteAll & ~d3d9::kColorWriteAlpha);
	setFvf(gameDevice, d3d9::kFvfXyzRhwDiffuse);
}

}  // namespace

bool EyeMirror::PrepareHeldShade(void* gameDevice, UInt32 shadeColorArgb, bool trimToSharedWindow) {
	if (ShadeOnlyDarkens(shadeColorArgb) && !m_heldShaded) {
		// The strips (and the episode's flag) as ever, then the darkening.
		PrepareShade(gameDevice, 0, trimToSharedWindow, false);
		return DarkenEyes(gameDevice, shadeColorArgb, trimToSharedWindow, false);
	}
	return PrepareShade(gameDevice, shadeColorArgb, trimToSharedWindow, false);
}

bool EyeMirror::PrepareFlatShade(void* gameDevice, UInt32 shadeColorArgb) {
	if (ShadeOnlyDarkens(shadeColorArgb) && !m_heldShaded) {
		PrepareShade(gameDevice, 0, false, true);
		return DarkenEyes(gameDevice, shadeColorArgb, false, true);
	}
	return PrepareShade(gameDevice, shadeColorArgb, false, true);
}

// Per eye one quad over the shaded rectangle, its colour black at the shade's
// alpha, blended ZERO / INVSRCALPHA: the picture times 1 - alpha, as the
// sepia shader's lrp towards a black tone gives it. Colour channels only, so
// the picture's alpha stays as the shader left it. The device's states are a
// guest's: captured in a state block and put back, the render target and the
// depth surface by hand.
bool EyeMirror::DarkenEyes(void* gameDevice, UInt32 shadeColorArgb, bool trimToSharedWindow, bool flatPicture) {
	if (!IsReady() || gameDevice == nullptr) {
		return false;
	}
	auto getTarget = d3d9::Method<d3d9::GetRenderTargetFn>(gameDevice, d3d9::kDeviceGetRenderTarget);
	auto setTarget = d3d9::Method<d3d9::SetRenderTargetFn>(gameDevice, d3d9::kDeviceSetRenderTarget);
	auto getDepth = d3d9::Method<d3d9::GetDepthStencilSurfaceFn>(gameDevice, d3d9::kDeviceGetDepthStencilSurface);
	auto setDepth = d3d9::Method<d3d9::SetDepthStencilSurfaceFn>(gameDevice, d3d9::kDeviceSetDepthStencilSurface);
	auto createBlock = d3d9::Method<d3d9::CreateStateBlockFn>(gameDevice, d3d9::kDeviceCreateStateBlock);
	auto beginScene = d3d9::Method<d3d9::SceneBracketFn>(gameDevice, d3d9::kDeviceBeginScene);
	auto endScene = d3d9::Method<d3d9::SceneBracketFn>(gameDevice, d3d9::kDeviceEndScene);
	auto draw = d3d9::Method<d3d9::DrawPrimitiveUPFn>(gameDevice, d3d9::kDeviceDrawPrimitiveUP);
	void* block = nullptr;
	if (getTarget == nullptr || setTarget == nullptr || getDepth == nullptr || setDepth == nullptr ||
	    createBlock == nullptr || !DarkenPipelineReachable(gameDevice) || beginScene == nullptr ||
	    endScene == nullptr || draw == nullptr ||
	    d3d11::Failed(createBlock(gameDevice, d3d9::kStateBlockTypeAll, &block)) || block == nullptr) {
		m_darkenUnavailable = true;
		if (!m_shadeFailureLogged) {
			m_shadeFailureLogged = true;
			OBVR_LOG("Mirror: the darkening pass could not reach the device, so the pictures keep their light");
		}
		return false;
	}
	void* previousTarget = nullptr;
	void* previousDepth = nullptr;
	getTarget(gameDevice, 0, &previousTarget);
	getDepth(gameDevice, &previousDepth);

	SetDarkenPipeline(gameDevice);

	struct DarkVertex {
		float x, y, z, rhw;
		UInt32 colour;
	};
	static_assert(sizeof(DarkVertex) == 20, "XYZRHW|DIFFUSE is a 20-byte vertex");
	const UInt32 colour = shadeColorArgb & 0xFF000000u;  // black at the shade's alpha
	// Run from the Present hook with the game's bracket closed; see PrepareShade.
	const bool openedScene = !d3d11::Failed(beginScene(gameDevice));
	bool drewBoth = true;
	for (Eye& eye : m_eye) {
		setTarget(gameDevice, 0, eye.surface);
		setDepth(gameDevice, nullptr);
		const d3d9::Rect& r = ShadeRectangleForPicture(eye.destination, eye.commonDestination, eye.flatDestination,
		                                               trimToSharedWindow, flatPicture);
		const float left = static_cast<float>(r.left) - 0.5f;
		const float top = static_cast<float>(r.top) - 0.5f;
		const float right = static_cast<float>(r.right) - 0.5f;
		const float bottom = static_cast<float>(r.bottom) - 0.5f;
		const DarkVertex quad[4] = {
			{left, top, 0.5f, 1.0f, colour},
			{right, top, 0.5f, 1.0f, colour},
			{left, bottom, 0.5f, 1.0f, colour},
			{right, bottom, 0.5f, 1.0f, colour},
		};
		if (d3d11::Failed(draw(gameDevice, d3d9::kPrimitiveTriangleStrip, 2, quad, sizeof(DarkVertex)))) {
			drewBoth = false;
		}
	}
	if (openedScene) {
		endScene(gameDevice);
	}
	// The target first: SetRenderTarget resets the viewport, the block puts it back.
	setTarget(gameDevice, 0, previousTarget);
	setDepth(gameDevice, previousDepth);
	auto apply = d3d9::Method<d3d9::StateBlockMethodFn>(block, d3d9::kStateBlockApply);
	if (apply != nullptr) {
		apply(block);
	}
	d3d11::Release(block);
	d3d11::Release(previousTarget);
	d3d11::Release(previousDepth);
	if (!drewBoth) {
		m_darkenUnavailable = true;
		if (!m_shadeFailureLogged) {
			m_shadeFailureLogged = true;
			OBVR_LOG("Mirror: the darkening pass was refused mid-way, so the pictures may keep their light");
		}
	}
	return drewBoth;
}

}  // namespace obvr::render
