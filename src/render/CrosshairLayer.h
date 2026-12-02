#pragma once

#include "core/Types.h"
#include "game/NiMath.h"
#include "render/D3D9Types.h"
#include "render/GameDevice.h"
#include "render/InteropBracket.h"
#include "render/OverlayWarmup.h"
#include "vr/OpenVRTypes.h"
#include "vr/OverlayAlpha.h"

namespace obvr::vr {
class OpenVRBackend;
}

namespace obvr::render {

// The crosshair, as a quad of its own at the depth it is aiming at.
//
// This exists because of a fact about eyes rather than about rendering. The
// whole 2D interface reaches the headset as one flat overlay hung at a fixed
// distance (HudLayer), and the crosshair rides along in it. Anything that is
// not in the plane the eyes are converged on is seen twice - so a crosshair
// two metres away, laid over a target ten metres away, is physiologically
// doubled. Nothing is drawn wrong; there is simply one crosshair at the wrong
// depth, and the fix is to put it at the right one rather than to draw it
// differently.
//
// So the crosshair gets its own overlay, placed straight ahead at a distance
// this class is told.
//
// What hangs there is Oblivion's own crosshair, lifted out of the captured 2D
// layer and erased where it came from - not a copy drawn here. An earlier
// version did draw one, out of coloured rectangles, and it looked fine and was
// still wrong: the crosshair Oblivion draws is the context-sensitive one, so
// the hand, the lock and the speech icons come with it and change as the
// player looks around, and nothing here has to know what any of them mean.
//
// There is no drawn fallback left. It is the game's crosshair or none, which
// is also the honest failure: a hand-drawn near-miss reads as the game getting
// it wrong rather than as the mod being off.
class CrosshairLayer {
public:
	~CrosshairLayer() { Destroy(); }

	CrosshairLayer() = default;
	CrosshairLayer(const CrosshairLayer&) = delete;
	CrosshairLayer& operator=(const CrosshairLayer&) = delete;

	// Once per frame, after the eyes have been submitted.
	//
	// visible false hides the overlay - a menu is up, the world is not being
	// drawn, or the feature is off - so a crosshair does not hang in front of
	// an inventory the player is reading.
	//
	// distanceMetres and widthMetres arrive already decided - see
	// PlaceCrosshair, which clamps them and works the width out from the
	// distance so the crosshair keeps its apparent size. Nothing here
	// recomputes either: one place decides, and it is the one with tests.
	//
	// fadeScale is the share of the light the view's fade leaves
	// (vr::HudFadeScale): the overlay's opacity, given before it is shown.
	void Submit(vr::OpenVRBackend& backend, void* gameDevice, bool visible, float fadeScale,
	            float distanceMetres, float widthMetres);

	// Whether the overlay is up and the opacity it was last given (for the
	// per-frame fade trace, camera/HudFadeTrace.h).
	bool OverlayUp() const { return m_overlayVisible; }
	float OverlayAlpha() const { return m_alpha.sent; }

	// Hangs the quad ahead of a tracked controller instead of ahead of the
	// head - the hand-tracked mode, where the aim is the hand's and the
	// crosshair, with the tooltip it carries, belongs where the hand points.
	// Set before Submit; off puts it back on the head.
	void SetHandPlacement(bool onHand, UInt32 deviceIndex, float pitchDegrees = 0.0f,
	                      float yawDegrees = 0.0f, float originMetres = 0.0f,
	                      const NiPoint3& offset = NiPoint3{0.0f, 0.0f, 0.0f});

	// Hangs the quad at a place in the room instead, at its own width - the
	// middle of the reach marker's ring, so the icon of what a closed grip
	// would take stands on that object, large (render::ReachIconPose). Wins
	// over the hand and the head while on. Set before Submit.
	// Hangs the quad along `direction` from the head (the headset's frame: x
	// right, y up, -z forward) instead of straight ahead - the headset turning
	// the view only, the crosshair where the mouse aims (camera/FreeAimLogic.h).
	// Under the hand and the room placements. Set before Submit.
	void SetAimPlacement(bool onAim, const NiPoint3& direction);

	void SetRoomPlacement(bool inRoom, const vr::openvr::HmdMatrix34& trackingToQuad,
	                      float widthMetres);

	// Takes Oblivion's own crosshair out of the captured 2D layer and into
	// this one - copies the middle of the layer here, then clears it there.
	//
	// Both halves are one operation, which is why they are one call: what is
	// lifted out has to be erased where it came from, or the flat crosshair
	// stays in the HUD quad at its wrong depth and there are two again.
	//
	// Worth the trouble over the drawn cross for a reason beyond looking
	// right: the crosshair Oblivion draws is the context-sensitive one, so the
	// hand, the lock and the speech icons come along for free, and they change
	// as the player looks around. Nothing here knows what any of them mean.
	//
	// sizePixels is how big a square, centred on the layout the game believes
	// it drew in, gets taken. It is a setting rather than a constant because
	// the icons are larger than the plain cross and neither size is written
	// down anywhere this code can read.
	//
	// False when the layer has nothing to give - no capture, no HUD overlay,
	// or the copy failed.
	bool TakeFromHud(void* gameDevice, void* hudSurface, UInt32 hudWidth, UInt32 hudHeight,
	                 UInt32 believedWidth, UInt32 believedHeight, UInt32 sizePixels);

	// Copies the just-lifted action icon back into the HUD at the configured
	// lower-right home. The centre remains erased, so there cannot be a second
	// flat copy at the old position.
	bool PutTakenAboveName(void* gameDevice, void* hudSurface, UInt32 hudWidth,
	                      UInt32 hudHeight, UInt32 believedWidth,
	                      UInt32 believedHeight, UInt32 sizePixels);

	// Keeps a copy of the crosshair currently in the texture, so third person
	// can show the GAME'S crosshair rather than one drawn here.
	//
	// The picture exists - Oblivion draws it every frame in first person - it
	// simply is not drawn in third person, where the engine leaves the middle
	// of the layer empty. So it is kept from the view that has one and used in
	// the view that does not. What third person shows is then the real
	// crosshair, the player's own replacement texture included, rather than an
	// approximation of it.
	//
	// The caller decides when this is worth doing, and should only call it
	// while NOTHING is under the crosshair: with a target the lifted square
	// holds a context icon - a hand, a lock, a speech bubble - and keeping one
	// of those would freeze the wrong picture into every later frame.
	//
	// Refreshed rather than taken once, so a changed genuine reticle replaces
	// the old one. The caller excludes the sneak eye as well as context icons:
	// both are live state, not a plain crosshair safe to persist.
	bool RememberCrosshair(void* gameDevice, bool persistentCache);

	// Puts the kept copy back into the texture and marks it as something to
	// show. With persistence on, the first call may restore a previous clean
	// first-person capture. False when neither disk nor this session has one;
	// the caller deliberately shows nothing then, since an OBVR-drawn
	// substitute would not be the player's Oblivion crosshair.
	bool UseRememberedCrosshair(void* gameDevice, bool persistentCache);

	// Makes the texture and the overlay and hands the texture to the
	// compositor once with the overlay hidden, so SteamVR's import of it
	// (render/OverlayWarmup.h) is not paid where the crosshair first shows.
	// What the texture holds then does not matter: hidden, and a Submit
	// shows it only after the game's crosshair was lifted into it.
	OverlayWarmResult Warm(vr::OpenVRBackend& backend, void* gameDevice);

	void Destroy();

private:
	bool EnsureTexture(void* gameDevice);
	bool VulkanUsable(void* gameDevice);
	bool HandOver(vr::OpenVRBackend& backend, void* gameDevice);
	bool m_handed = false;  // the texture went to SetOverlayTexture once
	bool EnsureKeptTexture(void* gameDevice);
	bool LoadPersistentCrosshair(void* gameDevice);
	void SavePersistentCrosshair(void* gameDevice);
	bool EnsureOverlay(vr::OpenVRBackend& backend);
	void Place(vr::OpenVRBackend& backend, float distanceMetres, float widthMetres);

	void* m_texture = nullptr;  // IDirect3DTexture9
	void* m_surface = nullptr;  // IDirect3DSurface9, level 0
	void* m_interop = nullptr;  // ID3D9VkInteropTexture
	BackBufferImage m_image;

	bool m_textureTried = false;

	// Whether the game's own crosshair reached this texture this frame. With
	// no drawn fallback left, a frame that lifted nothing shows nothing.
	bool m_takenFromHud = false;
	bool m_takeReported = false;

	// The game's own crosshair, kept from first person for third person to use.
	// No interop and no overlay of its own: it is never handed to the
	// compositor, only copied back into the texture that is.
	void* m_kept = nullptr;         // IDirect3DTexture9
	void* m_keptSurface = nullptr;  // IDirect3DSurface9, level 0
	bool m_keptTried = false;
	bool m_haveKept = false;
	bool m_keptReported = false;
	bool m_cacheLoadTried = false;
	bool m_cacheSaveTried = false;

	vr::openvr::VROverlayHandle m_overlay = vr::openvr::kOverlayHandleInvalid;
	bool m_overlayTried = false;
	bool m_overlayVisible = false;
	vr::OverlayAlphaState m_alpha;

	// What the quad was last placed at, so a frame that changes nothing does
	// not talk to the compositor. Once the distance follows what the aim ray
	// hits, this will change most frames - but it will also change by
	// millimetres, and the comparison is what keeps those from becoming calls.
	float m_placedDistance = 0.0f;
	float m_placedWidth = 0.0f;
	bool m_placed = false;
	bool m_onHand = false;
	UInt32 m_handDevice = 0;
	bool m_placedOnHand = false;
	UInt32 m_placedHandDevice = 0;
	// The laser's angles and start, the crosshair on the hand stands on its ray.
	float m_handPitch = 0.0f;
	float m_handYaw = 0.0f;
	float m_handOrigin = 0.0f;
	NiPoint3 m_handOffset{0.0f, 0.0f, 0.0f};
	float m_placedPitch = 0.0f;
	float m_placedYaw = 0.0f;
	float m_placedOrigin = 0.0f;
	bool m_inRoom = false;
	vr::openvr::HmdMatrix34 m_roomPose{};
	float m_roomWidth = 0.0f;
	bool m_placedInRoom = false;
	// The headset turning the view only: hung along the aim from the head.
	bool m_onAim = false;
	NiPoint3 m_aimDir{0.0f, 0.0f, -1.0f};
	bool m_placedOnAim = false;
	NiPoint3 m_placedAimDir{0.0f, 0.0f, -1.0f};

	VulkanContext m_vulkan;
	bool m_vulkanChecked = false;
	bool m_vulkanUsable = false;

	bool m_liveReported = false;
	bool m_failureReported = false;

	InteropBracket m_bracket;
};

}  // namespace obvr::render
