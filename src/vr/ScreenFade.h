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

struct ScreenFadeInput {
	bool enabled = false;         // [Hud] FadesInView
	bool worldFrame = false;      // the world shown, no menu over it (ViewFadeWorldFrame)
	bool teleportFading = false;  // the teleport's fade runs (it owns the compositor)
	float opacity = 0.0f;         // the faders' opacity, FaderOpacity
	bool loadingBlack = false;    // the eyes are black behind a loading screen (HeldPairBlackAfter)
	float frameSeconds = 0.0f;    // since the last step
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
	// the world is shown again, lifted from there at the lift's rate.
	if (in.loadingBlack) {
		s.carried = 1.0f;
	} else if (s.carried > 0.0f && in.worldFrame) {
		const float seconds = in.frameSeconds < 0.0f
		                          ? 0.0f
		                          : (in.frameSeconds > kLoadBlackFrameSecondsMax ? kLoadBlackFrameSecondsMax
		                                                                          : in.frameSeconds);
		s.carried -= seconds / kLoadBlackLiftSeconds;
		s.carried = s.carried < 0.0f ? 0.0f : s.carried;
	}
	const float fader = in.enabled && in.worldFrame ? opacity : 0.0f;
	const float want = fader > s.carried ? fader : s.carried;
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

}  // namespace obvr::vr
