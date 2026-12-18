#include "render/HandBodyShapes.h"

#include <cmath>
#include <new>

#include "core/Config.h"
#include "core/Log.h"
#include "core/Rotation.h"
#include "game/HandBodies.h"
#include "render/ControllerProjection.h"
#include "render/D3D11Types.h"
#include "render/D3D9Types.h"
#include "render/InterfaceRenderHook.h"
#include "game/FirstPersonHide.h"
#include "test/HandScriptRuntime.h"

namespace obvr::render {
namespace {

struct ShapeVertex {
	float x, y, z, rhw;
	UInt32 colour;
};
static_assert(sizeof(ShapeVertex) == 20, "XYZRHW|DIFFUSE is a 20-byte vertex");

constexpr UInt32 kBlendSrcAlpha = 5;  // D3DBLEND_SRCALPHA
// IDirect3DDevice9::SetScissorRect (after GetCurrentTexturePalette, 74): the
// eye's half of a single-pass frame, so a capsule near its edge does not
// spill into the other eye (pre-transformed vertices are not clipped).
constexpr UInt32 kDeviceSetScissorRect = 75;
struct ScissorRect {
	long left, top, right, bottom;
};
using SetScissorRectFn = long(__stdcall*)(void* device, const ScissorRect* rect);
constexpr UInt32 kDeviceGetScissorRect = 76;
using GetScissorRectFn = long(__stdcall*)(void* device, ScissorRect* rect);

// A capsule as rings of points: kRingsPerEnd rings over each half sphere
// (the pole to the equator), kSides points a ring.
constexpr int kSides = 10;
constexpr int kRingsPerEnd = 4;
constexpr int kRings = 2 * kRingsPerEnd;
constexpr int kCapsuleVertices = kRings * kSides;
constexpr int kCapsuleIndices = (kRings - 1) * kSides * 6;
constexpr UInt32 kMostShapes = game::kHandBodyShapesMost;

UInt32 ColourOf(game::HandBodyShape::Kind kind) {
	switch (kind) {
	case game::HandBodyShape::Kind::Finger:
		return 0x5830E0FFu;
	case game::HandBodyShape::Kind::Blade:
		return 0x58FF40C0u;
	default:
		return 0x58FFD040u;
	}
}

// Two unit vectors across the axis.
void Across(const NiPoint3& axis, NiPoint3& u, NiPoint3& v) {
	const NiPoint3 ref = (axis.z > 0.9f || axis.z < -0.9f) ? NiPoint3{1.0f, 0.0f, 0.0f} : NiPoint3{0.0f, 0.0f, 1.0f};
	u = NiPoint3{axis.y * ref.z - axis.z * ref.y, axis.z * ref.x - axis.x * ref.z, axis.x * ref.y - axis.y * ref.x};
	u = u * (1.0f / std::sqrt(u.LengthSquared()));
	v = NiPoint3{axis.y * u.z - axis.z * u.y, axis.z * u.x - axis.x * u.z, axis.x * u.y - axis.y * u.x};
}

// The capsule's points in the world: ring r from the pole at a (r 0) over
// the equator at a, the equator at b, to the pole at b (r kRings - 1).
void CapsulePoints(const game::HandBodyShape& s, NiPoint3 (&out)[kCapsuleVertices]) {
	NiPoint3 axis = s.b - s.a;
	const float length = std::sqrt(axis.LengthSquared());
	axis = length > 1e-4f ? axis * (1.0f / length) : NiPoint3{0.0f, 0.0f, 1.0f};
	NiPoint3 u;
	NiPoint3 v;
	Across(axis, u, v);
	const float halfPi = 1.5707963f;
	for (int r = 0; r < kRings; ++r) {
		const bool endA = r < kRingsPerEnd;
		// From -90 degrees (a's pole) to 0 at a's equator, then 0 to 90 at b.
		const float t = endA ? -halfPi + halfPi * static_cast<float>(r) / (kRingsPerEnd - 1)
		                     : halfPi * static_cast<float>(r - kRingsPerEnd) / (kRingsPerEnd - 1);
		const NiPoint3 centre = endA ? s.a : s.b;
		const float along = std::sin(t) * s.radius;
		const float round = std::cos(t) * s.radius;
		for (int k = 0; k < kSides; ++k) {
			const float angle = 6.2831853f * static_cast<float>(k) / kSides;
			out[r * kSides + k] = centre + axis * along + (u * std::cos(angle) + v * std::sin(angle)) * round;
		}
	}
}

// An eye's projection, viewport and camera: a world point to its pixel.
struct EyeView {
	d3d9::Matrix4 projection{};
	d3d9::Viewport viewport{};
	NiMatrix33 toEye = NiMatrix33::Identity();
	NiPoint3 eyePos{0.0f, 0.0f, 0.0f};

	bool Pixel(const NiPoint3& world, EyePixel& pixel) const {
		return ProjectThroughD3D(toEye * (world - eyePos), projection.m, static_cast<float>(viewport.x),
		                         static_cast<float>(viewport.y), static_cast<float>(viewport.width),
		                         static_cast<float>(viewport.height), viewport.minZ, viewport.maxZ, pixel);
	}
};

// The scratch the mesh is built in, one for the drawer (HandBodyShapes owns it).
struct Mesh {
	ShapeVertex vertices[kMostShapes * kCapsuleVertices];
	UInt16 indices[kMostShapes * kCapsuleIndices];
};

// Every capsule's points projected and its quads kept where all four corners
// are in front of the eye; how many indices.
UInt32 BuildMesh(const game::HandBodyShape* shapes, UInt32 count, const EyeView& eye, Mesh& mesh) {
	ShapeVertex* const vertices = mesh.vertices;
	UInt16* const indices = mesh.indices;
	UInt32 kept = 0;
	for (UInt32 c = 0; c < count; ++c) {
		NiPoint3 points[kCapsuleVertices];
		CapsulePoints(shapes[c], points);
		const UInt32 base = c * kCapsuleVertices;
		const UInt32 colour = ColourOf(shapes[c].kind);
		for (int i = 0; i < kCapsuleVertices; ++i) {
			EyePixel pixel;
			vertices[base + i] = eye.Pixel(points[i], pixel)
			                           ? ShapeVertex{pixel.x, pixel.y, pixel.depth, pixel.rhw, colour}
			                           : ShapeVertex{0.0f, 0.0f, 0.0f, 0.0f, 0};
		}
		for (int r = 0; r + 1 < kRings; ++r) {
			for (int k = 0; k < kSides; ++k) {
				const UInt32 a = base + r * kSides + k;
				const UInt32 b = base + r * kSides + (k + 1) % kSides;
				const UInt32 d = a + kSides;
				const UInt32 e = b + kSides;
				if (vertices[a].rhw == 0.0f || vertices[b].rhw == 0.0f || vertices[d].rhw == 0.0f ||
				    vertices[e].rhw == 0.0f) {
					continue;
				}
				const UInt32 quad[6] = {a, b, e, a, e, d};
				for (UInt32 q : quad) {
					indices[kept++] = static_cast<UInt16>(q);
				}
			}
		}
	}
	return kept;
}

// At a hand script's mark: where the shapes and four drawn bones land on this
// eye's picture through the same projection - the check that the capsules lie
// on the drawn hand.
void LogAtMark(const game::HandBodyShape* shapes, UInt32 count, const EyeView& eye, bool leftEye) {
	const char* const side = leftEye ? "left" : "right";
	const char* const bones[] = {"Bip01 R Hand", "Bip01 R Finger12", "Bip01 L Hand", "Bip01 L Finger12"};
	for (const char* name : bones) {
		const NiAVObject* const node = game::FindFirstPersonNode(name);
		EyePixel pixel;
		if (node != nullptr && eye.Pixel(node->worldTransform.pos, pixel)) {
			OBVR_LOG("Hands: shapes at the mark, %s eye - the drawn %s at pixel %.0f %.0f", side, name,
			         static_cast<double>(pixel.x), static_cast<double>(pixel.y));
		}
	}
	for (UInt32 c = 0; c < count; ++c) {
		EyePixel pa;
		EyePixel pb;
		const bool ia = eye.Pixel(shapes[c].a, pa);
		const bool ib = eye.Pixel(shapes[c].b, pb);
		OBVR_LOG("Hands: shapes at the mark, %s eye - shape %u (kind %u, %.1f round) from %.1f %.1f %.1f to %.1f "
		         "%.1f %.1f, pixels %.0f %.0f%s to %.0f %.0f%s",
		         side, c, static_cast<UInt32>(shapes[c].kind), static_cast<double>(shapes[c].radius),
		         static_cast<double>(shapes[c].a.x), static_cast<double>(shapes[c].a.y),
		         static_cast<double>(shapes[c].a.z), static_cast<double>(shapes[c].b.x),
		         static_cast<double>(shapes[c].b.y), static_cast<double>(shapes[c].b.z), static_cast<double>(pa.x),
		         static_cast<double>(pa.y), ia ? "" : " (behind)", static_cast<double>(pb.x),
		         static_cast<double>(pb.y), ib ? "" : " (behind)");
	}
}

// The triangles drawn see-through over the eye's half, the device's state
// put back after. False when the device could not be asked.
bool DrawTriangles(void* device, const d3d9::Viewport& viewport, const Mesh& mesh, UInt32 vertexCount,
                   UInt32 indexCount) {
	auto createBlock = d3d9::Method<d3d9::CreateStateBlockFn>(device, d3d9::kDeviceCreateStateBlock);
	auto setState = d3d9::Method<d3d9::SetRenderStateFn>(device, d3d9::kDeviceSetRenderState);
	auto setStage = d3d9::Method<d3d9::SetTextureStageStateFn>(device, d3d9::kDeviceSetTextureStageState);
	auto setTexture = d3d9::Method<d3d9::SetTextureFn>(device, d3d9::kDeviceSetTexture);
	auto setFvf = d3d9::Method<d3d9::SetFVFFn>(device, d3d9::kDeviceSetFVF);
	auto setVertexShader = d3d9::Method<d3d9::SetVertexShaderFn>(device, d3d9::kDeviceSetVertexShader);
	auto setPixelShader = d3d9::Method<d3d9::SetPixelShaderFn>(device, d3d9::kDeviceSetPixelShader);
	auto beginScene = d3d9::Method<d3d9::SceneBracketFn>(device, d3d9::kDeviceBeginScene);
	auto endScene = d3d9::Method<d3d9::SceneBracketFn>(device, d3d9::kDeviceEndScene);
	auto draw = d3d9::Method<d3d9::DrawIndexedPrimitiveUPFn>(device, d3d9::kDeviceDrawIndexedPrimitiveUP);
	auto setScissor = d3d9::Method<SetScissorRectFn>(device, kDeviceSetScissorRect);
	auto getScissor = d3d9::Method<GetScissorRectFn>(device, kDeviceGetScissorRect);
	void* block = nullptr;
	if (createBlock == nullptr || setState == nullptr || setStage == nullptr || setTexture == nullptr ||
	    setFvf == nullptr || setVertexShader == nullptr || setPixelShader == nullptr || beginScene == nullptr ||
	    endScene == nullptr || draw == nullptr ||
	    d3d11::Failed(createBlock(device, d3d9::kStateBlockTypeAll, &block)) || block == nullptr) {
		return false;
	}
	setVertexShader(device, nullptr);
	setPixelShader(device, nullptr);
	setTexture(device, 0, nullptr);
	setStage(device, 0, d3d9::kTssColorOp, d3d9::kTopSelectArg1);
	setStage(device, 0, d3d9::kTssColorArg1, d3d9::kTaDiffuse);
	setStage(device, 0, d3d9::kTssAlphaOp, d3d9::kTopSelectArg1);
	setStage(device, 0, d3d9::kTssAlphaArg1, d3d9::kTaDiffuse);
	setStage(device, 1, d3d9::kTssColorOp, d3d9::kTopDisable);
	setStage(device, 1, d3d9::kTssAlphaOp, d3d9::kTopDisable);
	// Over everything, see-through: the drawn hand shows through its capsules.
	const UInt32 states[][2] = {{d3d9::kRenderStateZEnable, 0},
	                            {d3d9::kRenderStateZWriteEnable, 0},
	                            {d3d9::kRenderStateAlphaTestEnable, 0},
	                            {d3d9::kRenderStateAlphaBlendEnable, 1},
	                            {d3d9::kRenderStateSrcBlend, kBlendSrcAlpha},
	                            {d3d9::kRenderStateDestBlend, d3d9::kBlendInvSrcAlpha},
	                            {d3d9::kRenderStateFogEnable, 0},
	                            {d3d9::kRenderStateLighting, 0},
	                            {d3d9::kRenderStateCullMode, d3d9::kCullNone},
	                            {d3d9::kRenderStateStencilEnable, 0},
	                            {d3d9::kRenderStateClipping, 0},
	                            {d3d9::kRenderStateClipPlaneEnable, 0},
	                            {d3d9::kRenderStateColorWriteEnable, d3d9::kColorWriteAll}};
	for (const auto& state : states) {
		setState(device, state[0], state[1]);
	}
	// The eye's half only: pre-transformed vertices are not clipped, and a
	// single-pass frame holds both eyes side by side.
	const ScissorRect eyeHalf{static_cast<long>(viewport.x), static_cast<long>(viewport.y),
	                          static_cast<long>(viewport.x + viewport.width),
	                          static_cast<long>(viewport.y + viewport.height)};
	ScissorRect before{};
	const bool hadScissor = getScissor != nullptr && !d3d11::Failed(getScissor(device, &before));
	const bool scissored = setScissor != nullptr && !d3d11::Failed(setScissor(device, &eyeHalf));
	setState(device, d3d9::kRenderStateScissorTestEnable, scissored ? 1 : 0);
	setFvf(device, d3d9::kFvfXyzRhwDiffuse);
	const bool openedScene = !d3d11::Failed(beginScene(device));
	const bool drawn = !d3d11::Failed(draw(device, d3d9::kPrimitiveTriangleList, 0, vertexCount, indexCount / 3,
	                                       mesh.indices, d3d9::kFormatIndex16, mesh.vertices, sizeof(ShapeVertex)));
	if (openedScene) {
		endScene(device);
	}
	if (scissored && hadScissor) {
		setScissor(device, &before);  // put back by hand: not sure a state block holds it
	}
	auto apply = d3d9::Method<d3d9::StateBlockMethodFn>(block, d3d9::kStateBlockApply);
	if (apply != nullptr) {
		apply(block);
	}
	d3d11::Release(block);
	return drawn;
}

}  // namespace

HandBodyShapes::~HandBodyShapes() { delete static_cast<Mesh*>(m_mesh); }

bool HandBodyShapes::DrawIntoWorld(void* device, const ControllerModels::WorldView& view, bool leftEye) {
	if (!GetConfig().showHandBodies || device == nullptr || !view.eyeValid) {
		return false;
	}
	game::HandBodyShape shapes[kMostShapes];
	const UInt32 count = game::HandBodyShapesNow(shapes, kMostShapes);
	if (count == 0) {
		return false;
	}
	// The projection the eye was drawn with - or, when the last perspective
	// one set is no longer the world camera's, the last one that was (as the
	// tablet does: a single pass draws both eyes through one projection, and
	// the 2D pass between the captures may set one of its own).
	EyeView eye;
	if (LastPerspectiveProjection(eye.projection.m) && PerspectiveMatchesCamera(eye.projection.m, view.tanHalfWidth)) {
		m_projection = eye.projection;
		m_haveProjection = true;
	} else if (m_haveProjection) {
		eye.projection = m_projection;
	}
	auto getViewport = d3d9::Method<d3d9::GetViewportFn>(device, d3d9::kDeviceGetViewport);
	if (getViewport == nullptr || !m_haveProjection || d3d11::Failed(getViewport(device, &eye.viewport))) {
		if (!m_refusedReported) {
			m_refusedReported = true;
			OBVR_LOG("Hands: the bodies' shapes not drawn - no world camera's projection seen yet");
		}
		return false;
	}
	if (view.hasEyeRect) {
		eye.viewport.x = view.eyeRectX;
		eye.viewport.y = view.eyeRectY;
		eye.viewport.width = view.eyeRectWidth;
		eye.viewport.height = view.eyeRectHeight;
	}
	if (eye.viewport.width == 0 || eye.viewport.height == 0) {
		return false;
	}
	eye.toEye = InverseRotation(view.eyeRot);
	eye.eyePos = view.eyePos;
	if (m_mesh == nullptr) {
		m_mesh = new (std::nothrow) Mesh;
		if (m_mesh == nullptr) {
			return false;
		}
	}
	Mesh& mesh = *static_cast<Mesh*>(m_mesh);
	const UInt32 kept = BuildMesh(shapes, count, eye, mesh);
	if (test::HandScriptMarkedThisFrame()) {
		LogAtMark(shapes, count, eye, leftEye);
	}
	if (kept == 0) {
		return false;
	}
	const bool drawn = DrawTriangles(device, eye.viewport, mesh, count * kCapsuleVertices, kept);
	if (!m_reported) {
		m_reported = true;
		OBVR_LOG("Hands: the bodies' shapes drawn into the %s eye - %u capsules, %u triangles%s",
		         leftEye ? "left" : "right", count, kept / 3, drawn ? "" : " (the draw FAILED)");
	}
	return drawn;
}

}  // namespace obvr::render
