#include "game/NearbyItems.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/BoneMirror.h"
#include "game/FirstPersonHide.h"
#include "game/GameTypes.h"
#include "game/HandBodies.h"
#include "game/HandBodyLogic.h"
#include "game/StuckArrow.h"
#include "game/TorchGrab.h"

namespace obvr::game {
namespace {

bool LooksLikeObject(UInt32 address) { return mem::LooksLikeObjectAddress(address); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

constexpr UInt32 kRefParentCellOffset = 0x40;
constexpr UInt32 kCellObjectListOffset = 0x48;
constexpr UInt32 kFormFlagsOffset = 0x08;
constexpr UInt32 kFormDeletedOrDisabled = 0x20 | 0x800;
constexpr UInt32 kNiHiddenFlag = 0x1;
// A cell with more references than this is not walked further in a frame.
constexpr UInt32 kMaxRefsPerFrame = 8192;

// NiGeometry's data at +0xB4 (xOBSE NiObjects.h: NiGeometry { propertyState
// 0AC, effectState 0B0, geomData 0B4, skinData 0B8, shader 0BC }). The data's
// own fields are not in xOBSE; Gamebryo's NiGeometryData keeps the vertex
// count (UInt16) at +0x08, its model bound (centre, radius) at +0x0C and the
// vertex array at +0x1C (the normals at +0x20). Measured 2026-09-29 on a
// placed cup: +0x0C..+0x18 read 0.02 0.02 5.28, radius 6.27; the array at
// +0x20 held vectors of length 1. Before, the bound was read at +0x10, the
// normals as the vertices and the array's end checked unaligned, so no
// geometry was ever accepted and NearestVertexOf always fell back to the
// middle. That is checked, not trusted: every vertex read
// has to lie in that bound (VertexInBound), else the geometry is refused and
// the log says so once.
constexpr UInt32 kGeometryDataOffset = 0xB4;
constexpr UInt32 kGeometryVertexCountOffset = 0x08;
constexpr UInt32 kGeometryBoundOffset = 0x0C;
constexpr UInt32 kGeometryVerticesOffset = 0x1C;
constexpr UInt32 kMaxVerticesPerGeometry = 8192;
constexpr UInt32 kMaxGeometries = 16;
constexpr UInt32 kMaxDepth = 6;

bool ContainsText(const char* text, const char* part) {
	for (const char* at = text; *at != '\0'; ++at) {
		const char* a = at;
		const char* b = part;
		while (*a != '\0' && *b != '\0' && *a == *b) {
			++a;
			++b;
		}
		if (*b == '\0') {
			return true;
		}
	}
	return false;
}

struct NearestSearch {
	NiPoint3 hand;
	NiPoint3 best{0.0f, 0.0f, 0.0f};
	float bestSquared = -1.0f;
	UInt32 geometries = 0;
	bool refused = false;
};

UInt32 g_vertexLinesLeft = 4;

void SearchGeometry(const NiAVObject* geometry, NearestSearch& s) {
	const UInt32 data = Read(reinterpret_cast<UInt32>(geometry) + kGeometryDataOffset);
	if (!LooksLikeObject(data)) {
		return;
	}
	const UInt32 count = *reinterpret_cast<const UInt16*>(data + kGeometryVertexCountOffset);
	const NiPoint3 boundCentre = *reinterpret_cast<const NiPoint3*>(data + kGeometryBoundOffset);
	const float boundRadius = *reinterpret_cast<const float*>(data + kGeometryBoundOffset + 12);
	const UInt32 vertices = Read(data + kGeometryVerticesOffset);
	if (count == 0 || count > kMaxVerticesPerGeometry || !LooksLikeObject(vertices) ||
	    !LooksLikeObject(vertices + (count - 1) * sizeof(NiPoint3))) {
		return;
	}
	const auto* v = reinterpret_cast<const NiPoint3*>(vertices);
	const NiTransform& world = geometry->worldTransform;
	const float scale = world.scale > 0.0f ? world.scale : 1.0f;
	NiPoint3 best{0.0f, 0.0f, 0.0f};
	float bestSquared = -1.0f;
	for (UInt32 i = 0; i < count; ++i) {
		if (!VertexInBound(v[i], boundCentre, boundRadius)) {
			s.refused = true;
			if (g_vertexLinesLeft > 0) {
				--g_vertexLinesLeft;
				OBVR_LOG("Hands: the geometry %s of an item did not read as expected (vertex %u of "
				         "%u outside its bound) - its middle is aimed at instead",
				         NiClassNameOf(geometry), i, count);
			}
			return;
		}
		const NiPoint3 w = world.pos + world.rot * (v[i] * scale);
		const float d = (w - s.hand).LengthSquared();
		if (bestSquared < 0.0f || d < bestSquared) {
			bestSquared = d;
			best = w;
		}
	}
	++s.geometries;
	if (bestSquared >= 0.0f && (s.bestSquared < 0.0f || bestSquared < s.bestSquared)) {
		s.bestSquared = bestSquared;
		s.best = best;
	}
}

void SearchTree(const NiAVObject* object, UInt32 depth, NearestSearch& s) {
	if (depth > kMaxDepth || s.refused || s.geometries >= kMaxGeometries ||
	    (object->flags & kNiHiddenFlag) != 0) {
		return;
	}
	const char* const name = NiClassNameOf(object);
	if (NiClassIsNode(name)) {
		const UInt32 address = reinterpret_cast<UInt32>(object);
		const UInt32 children = Read(address + addr::kNiChildrenOffset);
		const UInt16 count = *reinterpret_cast<const UInt16*>(address + addr::kNiChildCountOffset);
		if (!LooksLikeObject(children) || count > 512) {
			return;
		}
		for (UInt16 i = 0; i < count; ++i) {
			const UInt32 child = Read(children + i * 4u);
			if (LooksLikeObject(child)) {
				SearchTree(reinterpret_cast<const NiAVObject*>(child), depth + 1, s);
			}
		}
		return;
	}
	// Triangle geometry only: NiTriShape, NiTriStrips and their kin.
	if (ContainsText(name, "Tri")) {
		SearchGeometry(object, s);
	}
}

// The world box round a model's vertices (MeasureNearbyShapes).
struct MeshBox {
	NiPoint3 low{0.0f, 0.0f, 0.0f};
	NiPoint3 high{0.0f, 0.0f, 0.0f};
	UInt32 vertices = 0;
	bool refused = false;
	UInt32 nodes = 0;
	UInt32 geometries = 0;
	UInt32 unreadable = 0;
	const char* lastLeaf = "";
};

void BoxGeometry(const NiAVObject* geometry, MeshBox& box) {
	++box.geometries;
	const UInt32 data = Read(reinterpret_cast<UInt32>(geometry) + kGeometryDataOffset);
	if (!LooksLikeObject(data)) {
		++box.unreadable;
		return;
	}
	const UInt32 count = *reinterpret_cast<const UInt16*>(data + kGeometryVertexCountOffset);
	const NiPoint3 boundCentre = *reinterpret_cast<const NiPoint3*>(data + kGeometryBoundOffset);
	const float boundRadius = *reinterpret_cast<const float*>(data + kGeometryBoundOffset + 12);
	const UInt32 vertices = Read(data + kGeometryVerticesOffset);
	if (count == 0 || count > kMaxVerticesPerGeometry || !LooksLikeObject(vertices) ||
	    !LooksLikeObject(vertices + (count - 1) * sizeof(NiPoint3))) {
		++box.unreadable;
		return;
	}
	const auto* v = reinterpret_cast<const NiPoint3*>(vertices);
	const NiTransform& world = geometry->worldTransform;
	const float scale = world.scale > 0.0f ? world.scale : 1.0f;
	for (UInt32 i = 0; i < count; ++i) {
		if (!VertexInBound(v[i], boundCentre, boundRadius)) {
			box.refused = true;
			return;
		}
		const NiPoint3 w = world.pos + world.rot * (v[i] * scale);
		if (box.vertices == 0) {
			box.low = w;
			box.high = w;
		}
		box.low = NiPoint3{w.x < box.low.x ? w.x : box.low.x, w.y < box.low.y ? w.y : box.low.y,
		                   w.z < box.low.z ? w.z : box.low.z};
		box.high = NiPoint3{w.x > box.high.x ? w.x : box.high.x, w.y > box.high.y ? w.y : box.high.y,
		                    w.z > box.high.z ? w.z : box.high.z};
		++box.vertices;
	}
}

void BoxTree(const NiAVObject* object, UInt32 depth, MeshBox& box) {
	if (depth > kMaxDepth || box.refused || (object->flags & kNiHiddenFlag) != 0) {
		return;
	}
	const char* const name = NiClassNameOf(object);
	if (NiClassIsNode(name)) {
		++box.nodes;
		const UInt32 address = reinterpret_cast<UInt32>(object);
		const UInt32 children = Read(address + addr::kNiChildrenOffset);
		const UInt16 count = *reinterpret_cast<const UInt16*>(address + addr::kNiChildCountOffset);
		if (!LooksLikeObject(children) || count > 512) {
			return;
		}
		for (UInt16 i = 0; i < count; ++i) {
			const UInt32 child = Read(children + i * 4u);
			if (LooksLikeObject(child)) {
				BoxTree(reinterpret_cast<const NiAVObject*>(child), depth + 1, box);
			}
		}
		return;
	}
	box.lastLeaf = name;
	if (ContainsText(name, "Tri")) {
		BoxGeometry(object, box);
	}
}

// How far a model's vertices reach along a line (AxialExtentOf).
struct AxialSpan {
	NiPoint3 origin{0.0f, 0.0f, 0.0f};
	NiPoint3 dir{0.0f, 1.0f, 0.0f};
	float low = 0.0f;
	float high = 0.0f;
	UInt32 vertices = 0;
	bool refused = false;
	bool band = false;
	float bandFrom = 0.0f;
	float bandTo = 0.0f;
	NiPoint3 bandSum{0.0f, 0.0f, 0.0f};
	UInt32 bandVertices = 0;
};

void SpanGeometry(const NiAVObject* geometry, AxialSpan& span) {
	const UInt32 data = Read(reinterpret_cast<UInt32>(geometry) + kGeometryDataOffset);
	if (!LooksLikeObject(data)) {
		return;
	}
	const UInt32 count = *reinterpret_cast<const UInt16*>(data + kGeometryVertexCountOffset);
	const NiPoint3 boundCentre = *reinterpret_cast<const NiPoint3*>(data + kGeometryBoundOffset);
	const float boundRadius = *reinterpret_cast<const float*>(data + kGeometryBoundOffset + 12);
	const UInt32 vertices = Read(data + kGeometryVerticesOffset);
	if (count == 0 || count > kMaxVerticesPerGeometry || !LooksLikeObject(vertices) ||
	    !LooksLikeObject(vertices + (count - 1) * sizeof(NiPoint3))) {
		return;
	}
	const auto* v = reinterpret_cast<const NiPoint3*>(vertices);
	const NiTransform& world = geometry->worldTransform;
	const float scale = world.scale > 0.0f ? world.scale : 1.0f;
	for (UInt32 i = 0; i < count; ++i) {
		if (!VertexInBound(v[i], boundCentre, boundRadius)) {
			span.refused = true;
			return;
		}
		const NiPoint3 w = world.pos + world.rot * (v[i] * scale) - span.origin;
		const float a = w.x * span.dir.x + w.y * span.dir.y + w.z * span.dir.z;
		if (span.vertices == 0 || a < span.low) {
			span.low = a;
		}
		if (span.vertices == 0 || a > span.high) {
			span.high = a;
		}
		++span.vertices;
		if (span.band && a >= span.bandFrom && a <= span.bandTo) {
			span.bandSum = span.bandSum + w;
			++span.bandVertices;
		}
	}
}

void SpanTree(const NiAVObject* object, UInt32 depth, AxialSpan& span) {
	if (depth > kMaxDepth || span.refused || (object->flags & kNiHiddenFlag) != 0) {
		return;
	}
	const char* const name = NiClassNameOf(object);
	if (NiClassIsNode(name)) {
		const UInt32 address = reinterpret_cast<UInt32>(object);
		const UInt32 children = Read(address + addr::kNiChildrenOffset);
		const UInt16 count = *reinterpret_cast<const UInt16*>(address + addr::kNiChildCountOffset);
		if (!LooksLikeObject(children) || count > 512) {
			return;
		}
		for (UInt16 i = 0; i < count; ++i) {
			const UInt32 child = Read(children + i * 4u);
			if (LooksLikeObject(child)) {
				SpanTree(reinterpret_cast<const NiAVObject*>(child), depth + 1, span);
			}
		}
		return;
	}
	if (ContainsText(name, "Tri")) {
		SpanGeometry(object, span);
	}
}

// Every vertex of a model, in the world (ForEachWorldVertex) or in its root's
// own space (ForEachVertexUnder).
struct VertexWalk {
	VertexTaker take = nullptr;
	void* context = nullptr;
	UInt32 vertices = 0;
	bool refused = false;
};

// `place`: where the geometry's own vertices go - its world transform, or its
// place under the walk's root.
void WalkGeometry(const NiAVObject* geometry, VertexWalk& walk, const NiTransform& place) {
	const UInt32 data = Read(reinterpret_cast<UInt32>(geometry) + kGeometryDataOffset);
	if (!LooksLikeObject(data)) {
		return;
	}
	const UInt32 count = *reinterpret_cast<const UInt16*>(data + kGeometryVertexCountOffset);
	const NiPoint3 boundCentre = *reinterpret_cast<const NiPoint3*>(data + kGeometryBoundOffset);
	const float boundRadius = *reinterpret_cast<const float*>(data + kGeometryBoundOffset + 12);
	const UInt32 vertices = Read(data + kGeometryVerticesOffset);
	if (count == 0 || count > kMaxVerticesPerGeometry || !LooksLikeObject(vertices) ||
	    !LooksLikeObject(vertices + (count - 1) * sizeof(NiPoint3))) {
		return;
	}
	const auto* v = reinterpret_cast<const NiPoint3*>(vertices);
	const float scale = place.scale > 0.0f ? place.scale : 1.0f;
	for (UInt32 i = 0; i < count; ++i) {
		if (!VertexInBound(v[i], boundCentre, boundRadius)) {
			walk.refused = true;
			return;
		}
		walk.take(walk.context, place.pos + place.rot * (v[i] * scale));
		++walk.vertices;
	}
}

// `underRoot`: null for the world - each geometry by its own world transform;
// otherwise where `object` stands in the root's space, built from the local
// transforms on the way down, which a model has from the moment it is attached
// (its world data only after the scene graph's next update).
void WalkTree(const NiAVObject* object, UInt32 depth, VertexWalk& walk, const NiTransform* underRoot) {
	if (depth > kMaxDepth || walk.refused || (object->flags & kNiHiddenFlag) != 0) {
		return;
	}
	const char* const name = NiClassNameOf(object);
	if (NiClassIsNode(name)) {
		const UInt32 address = reinterpret_cast<UInt32>(object);
		const UInt32 children = Read(address + addr::kNiChildrenOffset);
		const UInt16 count = *reinterpret_cast<const UInt16*>(address + addr::kNiChildCountOffset);
		if (!LooksLikeObject(children) || count > 512) {
			return;
		}
		for (UInt16 i = 0; i < count; ++i) {
			const UInt32 child = Read(children + i * 4u);
			if (!LooksLikeObject(child)) {
				continue;
			}
			const auto* const below = reinterpret_cast<const NiAVObject*>(child);
			if (underRoot == nullptr) {
				WalkTree(below, depth + 1, walk, nullptr);
			} else {
				const NiTransform place = ComposeTransforms(*underRoot, below->localTransform);
				WalkTree(below, depth + 1, walk, &place);
			}
		}
		return;
	}
	if (ContainsText(name, "Tri")) {
		WalkGeometry(object, walk, underRoot != nullptr ? *underRoot : object->worldTransform);
	}
}

}  // namespace

bool ForEachWorldVertex(const NiAVObject* root, VertexTaker take, void* context) {
	if (root == nullptr || take == nullptr || !LooksLikeObject(reinterpret_cast<UInt32>(root))) {
		return false;
	}
	VertexWalk walk;
	walk.take = take;
	walk.context = context;
	WalkTree(root, 0, walk, nullptr);
	return !walk.refused && walk.vertices > 0;
}

bool ForEachVertexUnder(const NiAVObject* root, VertexTaker take, void* context) {
	if (root == nullptr || take == nullptr || !LooksLikeObject(reinterpret_cast<UInt32>(root))) {
		return false;
	}
	VertexWalk walk;
	walk.take = take;
	walk.context = context;
	NiTransform own;  // the root's own space: its transform is left out
	own.rot = NiMatrix33::Identity();
	own.pos = NiPoint3{0.0f, 0.0f, 0.0f};
	own.scale = 1.0f;
	WalkTree(root, 0, walk, &own);
	return !walk.refused && walk.vertices > 0;
}

bool AxialExtentOf(const NiAVObject* root, const NiPoint3& origin, const NiPoint3& dir, float& low, float& high,
                   const float* band, NiPoint3* bandCentre, UInt32* bandVertices) {
	if (root == nullptr || !LooksLikeObject(reinterpret_cast<UInt32>(root))) {
		return false;
	}
	AxialSpan span;
	span.origin = origin;
	span.dir = dir;
	if (band != nullptr) {
		span.band = true;
		span.bandFrom = band[0];
		span.bandTo = band[1];
	}
	SpanTree(root, 0, span);
	if (span.refused || span.vertices == 0) {
		return false;
	}
	low = span.low;
	high = span.high;
	if (bandVertices != nullptr) {
		*bandVertices = span.bandVertices;
	}
	if (bandCentre != nullptr && span.bandVertices > 0) {
		*bandCentre = origin + span.bandSum * (1.0f / static_cast<float>(span.bandVertices));
	}
	return true;
}

void MeasureNearbyShapes(const NiPoint3& around, float radiusUnits, UInt32 maxObjects) {
	const UInt32 player = Read(addr::kPlayerPointer);
	const UInt32 cell = LooksLikeObject(player) ? Read(player + kRefParentCellOffset) : 0;
	if (!LooksLikeObject(cell)) {
		return;
	}
	UInt32 measured = 0;
	UInt32 small = 0;
	UInt32 noHavok = 0;
	UInt32 entry = cell + kCellObjectListOffset;
	for (UInt32 walked = 0; entry != 0 && walked < kMaxRefsPerFrame && measured < maxObjects; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = LooksLikeObject(next) ? next : 0;
		if (!LooksLikeObject(ref) || ref == player || (Read(ref + kFormFlagsOffset) & kFormDeletedOrDisabled) != 0) {
			continue;
		}
		const UInt32 nodeAddress = Read(ref + addr::kRefNiNodeOffset);
		if (!LooksLikeObject(nodeAddress)) {
			continue;
		}
		const auto* node = reinterpret_cast<const NiAVObject*>(nodeAddress);
		// Small things only (a cup, a plate, a sword), near the player.
		if (!(node->worldBound.radius > 0.5f && node->worldBound.radius < 40.0f) ||
		    (node->worldBound.center - around).LengthSquared() > radiusUnits * radiusUnits) {
			continue;
		}
		++small;
		NiPoint3 havokLow{0.0f, 0.0f, 0.0f};
		NiPoint3 havokHigh{0.0f, 0.0f, 0.0f};
		if (!HavokWorldBoxOf(nodeAddress, havokLow, havokHigh)) {
			++noHavok;
			continue;
		}
		MeshBox mesh;
		BoxTree(node, 0, mesh);
		if (mesh.refused || mesh.vertices == 0) {
			OBVR_LOG("Measure: object %08X - its mesh could not be read (%s, %u vertices; root %s, %u nodes, %u "
			         "geometries, %u unreadable, a leaf %s)",
			         *reinterpret_cast<const UInt32*>(ref + 0x0C), mesh.refused ? "a vertex outside its bound" : "none found",
			         mesh.vertices, NiClassNameOf(node), mesh.nodes, mesh.geometries, mesh.unreadable, mesh.lastLeaf);
			continue;
		}
		++measured;
		const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
		const BoxGaps gaps = HavokBeyondMesh(mesh.low, mesh.high, havokLow, havokHigh);
		const NiPoint3 meshSize = mesh.high - mesh.low;
		const NiPoint3 havokSize = havokHigh - havokLow;
		const NiPoint3 fromAround = node->worldBound.center - around;
		OBVR_LOG("Measure: object %08X (base %08X, type %02X) at %.1f %.1f %.1f, %.1f units from the feet - mesh %.1f x "
		         "%.1f x %.1f, Havok %.1f x %.1f x %.1f; Havok beyond the mesh by %.1f at most, %.1f at least (units)",
		         *reinterpret_cast<const UInt32*>(ref + 0x0C), LooksLikeObject(base) ? Read(base + 0x0C) : 0,
		         static_cast<UInt32>(RefBaseFormType(ref)), static_cast<double>(node->worldBound.center.x),
		         static_cast<double>(node->worldBound.center.y), static_cast<double>(node->worldBound.center.z),
		         static_cast<double>(math::Sqrt(fromAround.LengthSquared())), static_cast<double>(meshSize.x),
		         static_cast<double>(meshSize.y), static_cast<double>(meshSize.z), static_cast<double>(havokSize.x),
		         static_cast<double>(havokSize.y), static_cast<double>(havokSize.z), static_cast<double>(gaps.most),
		         static_cast<double>(gaps.least));
	}
	OBVR_LOG("Measure: %u small objects within %.0f units, %u measured, %u without a Havok body read", small,
	         static_cast<double>(radiusUnits), measured, noHavok);
}

bool NearestVertexOf(UInt32 ref, const NiPoint3& hand, NiPoint3& out, float& distanceOut) {
	if (!LooksLikeObject(ref)) {
		return false;
	}
	const UInt32 node = Read(ref + addr::kRefNiNodeOffset);
	if (!LooksLikeObject(node)) {
		return false;
	}
	NearestSearch s;
	s.hand = hand;
	SearchTree(reinterpret_cast<const NiAVObject*>(node), 0, s);
	if (s.refused || s.bestSquared < 0.0f) {
		return false;
	}
	out = s.best;
	distanceOut = math::Sqrt(s.bestSquared);
	return true;
}

namespace {
UInt32 g_world = 1;
UInt32 g_worldLines = 20;
}  // namespace

UInt32 CurrentWorld() { return g_world; }

void StepWorld(bool loading) {
	// Said once per load, at its first loading frame.
	static bool s_loading = false;
	if (loading && !s_loading && g_worldLines > 0) {
		--g_worldLines;
		OBVR_LOG("Refs: a load runs - every reference remembered from the world before is gone from now on "
		         "(world %u)",
		         NextWorld(g_world, true));
	}
	s_loading = loading;
	g_world = NextWorld(g_world, loading);
}

RefFingerprint TakeRefFingerprint(UInt32 ref) {
	RefFingerprint fp;
	if (!LooksLikeObject(ref)) {
		return fp;
	}
	const UInt32 vtable = Read(ref);
	if (!LooksLikeGameVtable(vtable)) {
		return fp;
	}
	fp.ref = ref;
	fp.vtable = vtable;
	fp.formId = Read(ref + addr::kFormIdOffset);
	fp.world = g_world;
	return fp;
}

bool RefStillThere(const RefFingerprint& fp) {
	if (fp.ref == 0 || !LooksLikeObject(fp.ref) || !RefFromWorld(fp, g_world)) {
		return false;
	}
	// The vtable, the form id and the flags: twelve bytes from the start.
	if (!RefBytesReadable(fp.ref, kFormFlagsOffset + 4)) {
		return false;
	}
	return RefFingerprintMatches(fp, Read(fp.ref), Read(fp.ref + addr::kFormIdOffset),
	                             Read(fp.ref + kFormFlagsOffset));
}

bool RefWorldBound(UInt32 ref, NiPoint3& centre, float& radius) {
	if (!LooksLikeObject(ref)) {
		return false;
	}
	// Only through a live reference (RefBoundMayBeRead): a remembered one that
	// was taken is deleted, and a float stood where its node had been.
	const bool readable = RefBytesReadable(ref, addr::kRefNiNodeOffset + 4);
	if (!RefBoundMayBeRead(readable, readable ? Read(ref) : 0, readable ? Read(ref + kFormFlagsOffset) : 0)) {
		static UInt32 lines = 12;
		if (lines > 0) {
			--lines;
			OBVR_LOG("Bound: %08X is no live reference any more (readable %d, its first word %08X, flags %08X) - "
			         "its bound is not read",
			         ref, readable ? 1 : 0, readable ? Read(ref) : 0, readable ? Read(ref + kFormFlagsOffset) : 0);
		}
		return false;
	}
	const UInt32 nodeAddress = Read(ref + addr::kRefNiNodeOffset);
	if (!LooksLikeObject(nodeAddress)) {
		return false;
	}
	const auto* node = reinterpret_cast<const NiAVObject*>(nodeAddress);
	centre = node->worldBound.center;
	radius = node->worldBound.radius;
	return radius == radius && radius >= 0.0f;
}

UInt32 RefBaseForm(UInt32 ref) {
	if (!LooksLikeObject(ref)) {
		return 0;
	}
	const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
	return LooksLikeObject(base) ? base : 0;
}

SInt32 RefWeaponType(UInt32 ref) {
	const UInt32 base = RefBaseForm(ref);
	if (base == 0 || *reinterpret_cast<const UInt8*>(base + addr::kFormTypeOffset) != addr::kFormTypeWeapon) {
		return -1;
	}
	return *reinterpret_cast<const UInt8*>(base + addr::kWeaponTypeOffset);
}

bool RefIsTorch(UInt32 ref) {
	const UInt32 base = RefBaseForm(ref);
	if (base == 0) {
		return false;
	}
	constexpr UInt32 kLightFlagsOffset = 0x7C;
	const UInt8 type = *reinterpret_cast<const UInt8*>(base + addr::kFormTypeOffset);
	return type == kFormTypeLightCode && IsTorchLight(type, Read(base + kLightFlagsOffset));
}

bool RefWorldTransform(UInt32 ref, NiMatrix33& rot, NiPoint3& pos) {
	if (!LooksLikeObject(ref)) {
		return false;
	}
	const UInt32 nodeAddress = Read(ref + addr::kRefNiNodeOffset);
	if (!LooksLikeObject(nodeAddress)) {
		return false;
	}
	const auto* node = reinterpret_cast<const NiAVObject*>(nodeAddress);
	rot = node->worldTransform.rot;
	pos = node->worldTransform.pos;
	return pos.x == pos.x && pos.y == pos.y && pos.z == pos.z;
}

UInt8 RefBaseFormType(UInt32 ref) {
	if (!LooksLikeObject(ref)) {
		return 0;
	}
	const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
	return LooksLikeObject(base) ? *reinterpret_cast<const UInt8*>(base + addr::kFormTypeOffset)
	                             : 0;
}

UInt32 ArrowsOfPlayerCell(ArrowSeen* out, UInt32 max) {
	const UInt32 player = Read(addr::kPlayerPointer);
	const UInt32 cell = LooksLikeObject(player) ? Read(player + kRefParentCellOffset) : 0;
	if (!LooksLikeObject(cell)) {
		return 0;
	}
	UInt32 found = 0;
	UInt32 entry = cell + kCellObjectListOffset;
	for (UInt32 walked = 0; entry != 0 && walked < kMaxRefsPerFrame && found < max; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = LooksLikeObject(next) ? next : 0;
		if (!LooksLikeObject(ref) || (Read(ref + kFormFlagsOffset) & kFormDeletedOrDisabled) != 0 ||
		    !ReadArrow(ref).isArrow) {
			continue;
		}
		out[found].ref = ref;
		out[found].formId = Read(ref + addr::kFormIdOffset);
		out[found].position = *reinterpret_cast<const NiPoint3*>(ref + addr::kRefPositionOffset);
		++found;
	}
	return found;
}

NearItem FindNearestItem(const SearchHand& right, const SearchHand& left, float reachUnits,
                         float alwaysUnits, UInt32 except, UInt32 keep, NearItem* keptByHand, bool* keepAlive) {
	NearItem best;
	if (keptByHand != nullptr) {
		keptByHand[0] = NearItem{};
		keptByHand[1] = NearItem{};
	}
	// No evidence either way until the cell has been walked to its end.
	if (keepAlive != nullptr) {
		*keepAlive = true;
	}
	const UInt32 player = Read(addr::kPlayerPointer);
	if (!LooksLikeObject(player) || !(right.valid || left.valid)) {
		return best;
	}
	const UInt32 cell = Read(player + kRefParentCellOffset);
	if (!LooksLikeObject(cell)) {
		return best;
	}
	bool keepSeen = false;
	// The first entry is inline in the cell; the rest are linked.
	UInt32 entry = cell + kCellObjectListOffset;
	for (UInt32 walked = 0; entry != 0 && walked < kMaxRefsPerFrame; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = LooksLikeObject(next) ? next : 0;
		if (!LooksLikeObject(ref) || ref == player || ref == except) {
			continue;
		}
		if ((Read(ref + kFormFlagsOffset) & kFormDeletedOrDisabled) != 0) {
			continue;
		}
		const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
		// An arrow lodged in an actor is no item for a hand (game/StuckArrow.h).
		if (!LooksLikeObject(base) ||
		    !IsHandItemType(*reinterpret_cast<const UInt8*>(base + addr::kFormTypeOffset)) ||
		    IsArrowInActor(ReadArrow(ref))) {
			continue;
		}
		const UInt32 nodeAddress = Read(ref + addr::kRefNiNodeOffset);
		if (!LooksLikeObject(nodeAddress)) {
			continue;
		}
		const auto* node = reinterpret_cast<const NiAVObject*>(nodeAddress);
		if ((node->flags & kNiHiddenFlag) != 0) {
			continue;
		}
		// Within the grab's reach of the bound sphere the distance is taken
		// to the mesh itself: a sword's sphere is a metre across, and two
		// swords lying together put a hand inside both at once (2026-10-06,
		// pick-hold: the pick could not tell them apart) - the blade a hand
		// is on is the one touched.
		float distances[2] = {-1.0f, -1.0f};
		for (int side = 0; side < 2; ++side) {
			const SearchHand& hand = side == 1 ? left : right;
			if (!hand.valid ||
			    SurfaceDistance(hand.position, node->worldBound.center, node->worldBound.radius) > alwaysUnits) {
				continue;
			}
			NiPoint3 nearest;
			float toMesh = 0.0f;
			if (NearestVertexOf(ref, hand.position, nearest, toMesh)) {
				distances[side] = toMesh;
			}
		}
		ConsiderNearItem(best, ref, node->worldBound.center, node->worldBound.radius, right, left,
		                 reachUnits, alwaysUnits, distances);
		if (ref == keep) {
			keepSeen = true;
			if (keptByHand != nullptr) {
				keptByHand[0] = RankItemForHand(right, false, ref, node->worldBound.center, node->worldBound.radius,
				                                reachUnits, alwaysUnits, distances[0]);
				keptByHand[1] = RankItemForHand(left, true, ref, node->worldBound.center, node->worldBound.radius,
				                                reachUnits, alwaysUnits, distances[1]);
			}
		}
	}
	// The walk ended with the list, not with the frame's budget.
	if (keepAlive != nullptr) {
		*keepAlive = KeepAliveVerdict(keep != 0, entry == 0, keepSeen);
	}
	// Each item found with the reference as it is now, for whoever reads
	// through it on a later frame.
	if (best.valid) {
		best.print = TakeRefFingerprint(best.ref);
	}
	for (UInt32 side = 0; keptByHand != nullptr && side < 2; ++side) {
		if (keptByHand[side].valid) {
			keptByHand[side].print = TakeRefFingerprint(keptByHand[side].ref);
		}
	}
	return best;
}

}  // namespace obvr::game

namespace obvr::game {

// A door, a container, an activator or a piece of furniture under a ray
// (the tester, 2026-10-07: "der pointer bleibt manchmal an objekten hängen
// obwohl ich direkt vor einer tür stehe und diese nicht aktivieren kann"):
// the cell's references of those kinds, their bound within `coneCos` of
// the ray and within `maxUnits`, the nearest of them. Walked the way
// FindNearestItem walks the cell; the cone the way ActorUnderRay reads it.
UInt32 ActivatorUnderRay(const NiPoint3& origin, const NiPoint3& direction, float maxUnits, float coneCos) {
	const float dirLength = math::Sqrt(direction.LengthSquared());
	const UInt32 player = Read(addr::kPlayerPointer);
	if (!LooksLikeObject(player) || !(dirLength > 1.0e-6f)) {
		return 0;
	}
	const UInt32 cell = Read(player + kRefParentCellOffset);
	if (!LooksLikeObject(cell)) {
		return 0;
	}
	UInt32 best = 0;
	float bestSquared = 0.0f;
	UInt32 entry = cell + kCellObjectListOffset;
	for (UInt32 walked = 0; entry != 0 && walked < kMaxRefsPerFrame; ++walked) {
		const UInt32 ref = Read(entry);
		const UInt32 next = Read(entry + 4);
		entry = LooksLikeObject(next) ? next : 0;
		if (!LooksLikeObject(ref) || ref == player) {
			continue;
		}
		if ((Read(ref + kFormFlagsOffset) & kFormDeletedOrDisabled) != 0) {
			continue;
		}
		const UInt32 base = Read(ref + addr::kRefBaseFormOffset);
		if (!LooksLikeObject(base) ||
		    !IsActivatorType(*reinterpret_cast<const UInt8*>(base + addr::kFormTypeOffset))) {
			continue;
		}
		const UInt32 nodeAddress = Read(ref + addr::kRefNiNodeOffset);
		if (!LooksLikeObject(nodeAddress)) {
			continue;
		}
		const auto* node = reinterpret_cast<const NiAVObject*>(nodeAddress);
		if ((node->flags & kNiHiddenFlag) != 0) {
			continue;
		}
		const NiPoint3 to = node->worldBound.center - origin;
		const float dSquared = to.LengthSquared();
		const float toLength = math::Sqrt(dSquared);
		if (!(toLength > 1.0e-3f) || toLength > maxUnits || (best != 0 && dSquared >= bestSquared)) {
			continue;
		}
		if (!RayWithinBoundCone(to, toLength, direction, dirLength, node->worldBound.radius, coneCos)) {
			continue;
		}
		best = ref;
		bestSquared = dSquared;
	}
	return best;
}

}  // namespace obvr::game
