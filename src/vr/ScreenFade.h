#pragma once

#include "core/Types.h"

namespace obvr::vr {

// The engine's screen faders as a fade of the whole view (Nadi, 2026-10-27:
// "bei jedem spielstart kommt ein schwarzes bild mit den ausgeschnittenen
// vierecken").
//
// Oblivion fades the screen with three full-screen faders it draws in its 2D
// pass (game/ScreenFaders.h: the table at 0x00B12DC0, stepped by 0x00572F60) -
// after a load from black, and for the script and teleport fades. On a monitor
// that is a fade of the picture. In the headset the 2D pass lands on the HUD
// panel, so the fader hung there as a black panel, the hand HUD's lifted
// elements cut out of it (measured 2026-10-27: the whole believed 2568x1444 of
// the captured layer opaque black 0.3 s after the load, clear by 1.3 s, the
// interface manager's own fade at 0 throughout).
//
// So the fader is kept out of the 2D pass (its node culled) and its opacity
// goes to the compositor instead (IVRCompositor::FadeToColor, black): the view
// fades, the panel stays clear. Only on world frames - a menu up is the
// cinema screen or the held pair, and fading those would black out the very
// loading screen the fader sits behind - and never while the teleport's own
// fade owns the compositor. Pure: game/ScreenFaders reads the table and
// culls, the frame sends.

// Opacity changes smaller than this are not sent again: the engine steps the
// fader every frame, the compositor does not need every step.
inline constexpr float kScreenFadeStep = 0.02f;

// The black behind a loading screen is the compositor's fade too (Nadi,
// 2026-12-03, Windows headset: "der schwarze screen nach dem laden füllt nicht
// die komplette vr sicht. mehr schwarz"). Until then it was only a picture: the
// held eyes blacked out ([Render] LoadingBlack, camera::HeldLoadingBlackWanted)
// and handed to the compositor with the pose of the last world frame. The
// compositor pins such a picture where that pose looked (that is what a pose
// is for), so as the head turned during the load the black stood still in the
// room and its edge came into view, the compositor's own background beyond
// it - and when the load stalled the game's thread, the compositor's grid
// (OBVR's dome) faded in around the frozen picture. The compositor's fade is
// on the view, not in a picture: wherever the head turns and whether or not
// the game hands it frames (read: Valve's SteamVR_LoadLevel.cs fades the
// foreground black and then cuts to the compositor's grid, the black
// staying; openvr.h "Fades the view on the HMD").
//
// When the black lets go the view comes back over at least this long, from
// the first frame the world is shown again (not in one frame to whatever the
// game's own fader holds by then - 0.45 after a door's load in the log of
// 2026-12-03). The game's fader, when it is darker, wins.
inline constexpr float kLoadBlackLiftSeconds = 0.25f;
// A longer frame (the first after a load is often one) counts as this long,
// so the lift is not skipped in a frame.
inline constexpr float kLoadBlackFrameSecondsMax = 0.05f;

// The fade in the eye pictures themselves (Nadi, 2026-12-04, Windows headset,
// Pimax Dream Air: "NACH dem Ladebild wo wir ein paar sekunden schwarz rendern
// ganz aussen am rand noch das Spiel zu sehen (Punkt 3) für wenige pixel").
// After a load the game's fader holds the view black for a second or more,
// and that black was only the compositor's: the eyes went out with the world
// in them at full light, FadeToColor on top. Under a direct-mode driver
// (Pimax's driver_aapvr implements IVRDriverDirectModeComponent_009; the
// compositor log of 2026-12-03 says "Headset is using direct mode") the
// driver composes and warps the layers itself, and a driver layer carries a
// texture, its bounds and its pose, nothing else (openvr_driver.h
// SubmitLayerPerEye_t) - so the compositor's colour cannot ride on the
// world's layer, and where the driver's warp reaches past it the world's own
// pixels show: the rim the player saw. How the driver places the fade is
// not read (closed code); what is read is that the picture handed over held
// the world. So a fresh stereo pair carries the fade itself: blacked out
// whole (EyeMirror::BlackOut) or darkened by the fade's alpha (a shade with a
// black tone, drawn as a blended black quad, EyeMirror::DarkenEyes: the
// picture times 1 - alpha), and there is
// nothing of the world left in it to show at any edge.
//
// At a whole black the compositor's fade is sent as well - black over black
// changes nothing, and it covers a frame the picture could not be faded on.
// Below it only the picture fades: both together would darken by the square.
// Held pairs (the load's black, pinned at the last world frame's pose) keep
// the compositor's fade, which is what reaches past their edge as the head
// turns.
inline constexpr float kWholeFade = 254.5f / 255.0f;

struct ScreenFadeInput {
	bool enabled = false;         // [Hud] FadesInView
	bool worldFrame = false;      // the world shown, no menu over it (ViewFadeWorldFrame)
	bool worldUnderMenu = false;  // the world drawn under a menu, no load running (WorldUnderMenuFrame)
	bool teleportFading = false;  // the teleport's fade runs (it owns the compositor)
	float opacity = 0.0f;         // the faders' opacity, FaderOpacity
	bool loadingBlack = false;    // the eyes are black behind a loading screen (HeldPairBlackAfter)
	float frameSeconds = 0.0f;    // since the last step
	bool pictureFades = false;    // a fresh stereo pair that carries the fade itself (kWholeFade)
	bool pictureShaded = false;   // that pair wears a shade (a menu's sepia, death's grey): only a whole black on it
};

struct ScreenFadeState {
	bool owned = false;    // the compositor holds a fade this sent
	float sent = 0.0f;     // what it was sent last
	float carried = 0.0f;  // the loading black, lifting once the world is back
};

// Whether the view's fade follows the game's faders this frame: the world was
// drawn (or its held pair shown), no load runs, and no menu is over it. The
// engine stays in menu mode for a frame or two after the loading screen closes
// with nothing on the stack (docs/flicker-inventory.md SCAN-15); the world is
// drawn there already and its fader is kept out of the 2D pass, so those
// frames count as the world's. They did not until 2026-12-03: the first frame
// after a load showed the world and the HUD at full light, then the fade's
// black (Windows log of 2026-12-03, "the view black with the game's fade" a
// frame after "OpenVR overlays shown ... obvr.hud").
inline bool ViewFadeWorldFrame(bool worldShown, bool loading, bool menuMode, UInt32 topMenu) {
	return worldShown && !loading && (!menuMode || topMenu == 0);
}

// Whether the world is drawn under a menu this frame: a fresh pair (not a held
// one), no load running, a menu on the stack. The game's faders are not the
// view's there (the menu would go dark with them), but the load's black lifts
// on such a frame as on the world's own: a pop-up that opens on the frame a
// door's load ends (a quest's message, GitHub issue 5: Thieves Guild, "May the
// Best Thief Win") leaves no frame without a menu, and the black, held "until
// the world is shown again", stayed for good - over the pop-up too, since the
// overlays fade with the view. The loading screen itself is `loading`. A held
// pair does not count: between the load's last frame and the first pair drawn
// under the pop-up the eyes are held for a while (27 frames in the harness
// run of 2026-12-09, load-popup-black.txt), and what they hold then is not
// the new world.
inline bool WorldUnderMenuFrame(bool worldDrawn, bool loading, bool menuMode, UInt32 topMenu) {
	return worldDrawn && !loading && menuMode && topMenu != 0;
}

// Whether the held pair is black for a load after this frame: blacked out
// behind a loading screen this frame, or held black since. Every other
// delivery writes the eye pictures afresh (a world pair, the flat copy, the
// overlay menu's own black), so the black is gone with it.
inline bool HeldPairBlackAfter(bool before, bool heldDelivery, bool blackedThisFrame) {
	return heldDelivery && (before || blackedThisFrame);
}

struct ScreenFadeStep {
	bool send = false;  // FadeToColor(0 s, black, alpha)
	float alpha = 0.0f;
	bool cullFaders = false;  // keep the faders out of the 2D pass this frame
	float picture = 0.0f;     // the fade the fresh eye pair carries (pictureFades)
};

// The most opaque of the faders, within 0..1.
inline float FaderOpacity(const float* opacities, UInt32 count) {
	float most = 0.0f;
	for (UInt32 i = 0; opacities != nullptr && i < count; ++i) {
		const float o = opacities[i] < 0.0f ? 0.0f : (opacities[i] > 1.0f ? 1.0f : opacities[i]);
		most = o > most ? o : most;
	}
	return most;
}

// The faders that fade the view: all but the letterbox. Fader 0 draws
// LetterBox.dds - the bars above and below a scripted scene, opaque for as
// long as the scene runs (read in Oblivion.exe 2026-11-15: the table's
// texture names at +0x04 are LetterBox.dds, Black.dds, Black.dds; 0x00663070
// turns fader 0 on over a second and off again). Counted as a fade, the bars
// were a black view for the whole scene - at a new game from the moment the
// guards walk in (Nadi, 2026-11-15; the log's "the faders at 1.00 0.00
// 0.00"). The bars are still kept out of the 2D pass with the others
// (FaderOpacity for the cull): on the HUD panel they would be two black
// strips in front of the eyes.
inline constexpr UInt32 kLetterboxFader = 0;

inline float ViewFadeOpacity(const float* opacities, UInt32 count) {
	float most = 0.0f;
	for (UInt32 i = 0; opacities != nullptr && i < count; ++i) {
		const float one[1] = {opacities[i]};
		const float o = i == kLetterboxFader ? 0.0f : FaderOpacity(one, 1);
		most = o > most ? o : most;
	}
	return most;
}

// The overlays follow the view's fade (Nadi, 2026-10-31: "obwohl wir den
// blackscreen aktiv haben, ich noch notifications sehe und popups"):
// FadeToColor darkens the eyes only, the overlays stay over the black, so
// they fade out with it, one frame at a time. They were hidden whole at
// half dark and shown whole at half dark again - the HUD, the hand HUD and
// the crosshair gone in one frame at 0.50 and back in one frame at 0.48
// (Windows log of 2026-11-28, both loads with a fade; docs/flicker-inventory.md
// HUD-3).
//
// `fade` the alpha the view was last sent (0 when this owns no fade). The
// scale is what is left of the light, and the overlays are not shown once
// less than one fade step is left of it.
inline float HudFadeScale(float fade) {
	const float clamped = fade < 0.0f ? 0.0f : (fade > 1.0f ? 1.0f : fade);
	const float left = 1.0f - clamped;
	return left < kScreenFadeStep ? 0.0f : left;
}

inline bool HudHiddenByFade(float fade) { return HudFadeScale(fade) <= 0.0f; }

// An overlay's own opacity under the fade, within 0..1.
inline float HudFadedAlpha(float alpha, float fadeScale) {
	const float a = alpha * fadeScale;
	return a < 0.0f ? 0.0f : (a > 1.0f ? 1.0f : a);
}

inline ScreenFadeStep StepScreenFade(ScreenFadeState& s, const ScreenFadeInput& in) {
	ScreenFadeStep step;
	const float opacity = in.opacity < 0.0f ? 0.0f : (in.opacity > 1.0f ? 1.0f : in.opacity);
	step.cullFaders = in.enabled && opacity > 0.0f;
	if (in.teleportFading) {
		// The teleport sends its own fade in and out; what it leaves is not
		// known, so the first frame after it sends afresh.
		s.owned = false;
		s.sent = -1.0f;
		return step;
	}
	// The load's black: whole while the eyes are black for a load, held until
	// the world is shown again - or drawn under a menu - and lifted from there
	// at the lift's rate.
	if (in.loadingBlack) {
		s.carried = 1.0f;
	} else if (s.carried > 0.0f && (in.worldFrame || in.worldUnderMenu)) {
		const float seconds = in.frameSeconds < 0.0f
		                          ? 0.0f
		                          : (in.frameSeconds > kLoadBlackFrameSecondsMax ? kLoadBlackFrameSecondsMax
		                                                                          : in.frameSeconds);
		s.carried -= seconds / kLoadBlackLiftSeconds;
		s.carried = s.carried < 0.0f ? 0.0f : s.carried;
	}
	const float fader = in.enabled && in.worldFrame ? opacity : 0.0f;
	const float all = fader > s.carried ? fader : s.carried;
	step.picture = in.pictureFades && (!in.pictureShaded || all >= kWholeFade) ? all : 0.0f;
	const float want = step.picture > 0.0f && all < kWholeFade ? 0.0f : all;
	if (want > 0.0f) {
		const float apart = want > s.sent ? want - s.sent : s.sent - want;
		if (!s.owned || apart >= kScreenFadeStep) {
			step.send = true;
			step.alpha = want;
			s.owned = true;
			s.sent = want;
		}
		return step;
	}
	if (s.owned) {
		step.send = true;
		step.alpha = 0.0f;
	}
	s.owned = false;
	s.sent = 0.0f;
	return step;
}

// How a fresh stereo pair is dressed before it goes: blacked out whole at
// kWholeFade, whatever else it wears; else the menus' shade (and the
// held-only border) when a menu asked for it; else the view's fade below a
// whole black, through the shade's pass with a black tone at the fade's
// alpha (ARGB, alpha 0 meaning none). A shaded pair is handed a fade only
// when it is whole (pictureShaded): the frame after a load's screen, still in
// menu mode, wears the live menu's sepia (harness 2026-12-04, frames 346 and
// 1301) and the game's fader at 1 at once.
struct FreshPairDressing {
	bool blackOut = false;
	UInt32 shade = 0;
	bool singleBorder = false;
};

inline FreshPairDressing DressFreshPair(UInt32 menuShade, bool singleBorder, float pictureFade) {
	FreshPairDressing d;
	if (pictureFade >= kWholeFade) {
		d.blackOut = true;
		return d;
	}
	if (menuShade != 0 || singleBorder) {
		d.shade = menuShade;
		d.singleBorder = singleBorder;
		return d;
	}
	const float clamped = pictureFade > 0.0f ? pictureFade : 0.0f;
	d.shade = static_cast<UInt32>(clamped * 255.0f + 0.5f) << 24;  // black tone: the picture times 1 - alpha
	return d;
}

}  // namespace obvr::vr
