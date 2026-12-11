#include "render/EmptyWorldWatch.h"

#include <cstdio>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameCamera.h"
#include "game/GameTypes.h"
#include "game/MenuPause.h"
#include "render/EmptyWorldLogic.h"

namespace obvr::render {
namespace {

EmptyWorldWatch& Watch() {
	static EmptyWorldWatch s_watch;
	return s_watch;
}

bool Readable(const void* p) { return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(p)); }

const char* NameOf(const NiAVObject* node) {
	return node != nullptr && Readable(node->name) ? node->name : "(no name)";
}

void SayNode(const char* label, const NiAVObject* node) {
	if (!Readable(node)) {
		OBVR_LOG("Empty world: %s - none (%08X)", label, reinterpret_cast<UInt32>(node));
		return;
	}
	const NiBound& b = node->worldBound;
	const NiPoint3& p = node->worldTransform.pos;
	OBVR_LOG("Empty world: %s %08X \"%s\" (%s) - flags %04X, its bound %.1f %.1f %.1f radius %.1f, at %.1f %.1f %.1f",
	         label, reinterpret_cast<UInt32>(node), NameOf(node), game::NiClassNameOf(node), node->flags,
	         static_cast<double>(b.center.x), static_cast<double>(b.center.y), static_cast<double>(b.center.z),
	         static_cast<double>(b.radius), static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
}

// The scene graph's root and its first level: a culled flag (bit 0) or a
// bound gone wrong (NaN, huge, nothing) on one of them would take the world
// with it.
void SaySceneGraph() {
	const UInt32 root = *reinterpret_cast<const UInt32*>(addr::kWorldSceneGraphPointer);
	const auto* const node = reinterpret_cast<const NiAVObject*>(root);
	SayNode("the scene graph", node);
	if (!Readable(node)) {
		return;
	}
	UInt32 count = 0;
	NiAVObject* const* children = game::NodeChildren(node, count);
	for (UInt32 i = 0; children != nullptr && i < count && i < 12; ++i) {
		char label[32];
		std::snprintf(label, sizeof(label), "  its child %u", i);
		SayNode(label, children[i]);
	}
	const UInt32 camera = *reinterpret_cast<const UInt32*>(root + addr::kSceneGraphCameraOffset);
	SayNode("the scene graph's camera", reinterpret_cast<const NiAVObject*>(camera));
}

void SayFrame(UInt32 draws, UInt32 sceneCall, const char* how) {
	const EmptyWorldWatch& w = Watch();
	UInt32 menus[game::kMenuStackEntries] = {};
	const UInt32 menuCount = game::MenuStackEntries(menus, game::kMenuStackEntries);
	OBVR_LOG("Empty world: the world drew %u draw call(s) for %u frames, the usual %.0f - no menu up (%u on the "
	         "stack, the top visible %u), scene call %u, %s; report %u of at most %u",
	         draws, w.emptyFrames, static_cast<double>(w.usual), menuCount, game::TopVisibleMenu(), sceneCall, how,
	         w.reports, kEmptyReportsMost);
	game::NiFrustum f{};
	if (game::ReadGameCameraFrustum(f)) {
		OBVR_LOG("Empty world: the game camera's frustum l %.4f r %.4f t %.4f b %.4f near %.2f far %.1f", static_cast<double>(f.l),
		         static_cast<double>(f.r), static_cast<double>(f.t), static_cast<double>(f.b), static_cast<double>(f.n),
		         static_cast<double>(f.f));
	}
	SayNode("the main camera", game::MainCamera());
	SaySceneGraph();
}

}  // namespace

void WatchWorldDraws(UInt32 draws, UInt32 sceneCall, const char* how) {
	UInt32 menus[game::kMenuStackEntries];
	const bool menuUp = game::MenuStackEntries(menus, game::kMenuStackEntries) > 0;
	if (StepEmptyWorld(Watch(), draws, menuUp)) {
		SayFrame(draws, sceneCall, how);
	}
}

}  // namespace obvr::render
