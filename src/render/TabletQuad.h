#pragma once

// The tablet's picture drawn into the eyes' pictures (docs/inventory-tablet-
// spec.md section 3, B): the cut of the 2D layer the player's menus are on,
// as one textured quad on the hand that holds it - into the back buffer
// while an eye's picture is still there, against the game's own depth and
// through the projection the game drew with, the way the controllers are
// (render/ControllerModels.h, DrawIntoWorld). So the tapping hand is seen in
// front of the page instead of behind an overlay.
//
// The picture is the layer's texture as the interface pass last drew it:
// the first eye's capture comes before this frame's 2D pass (Tracker::
// hudBetweenPasses), the second after it - the content lags a frame in one
// eye, the place never does.

#include "core/Types.h"
#include "game/NiMath.h"
#include "render/ControllerModels.h"
#include "render/D3D9Types.h"
#include "vr/MirrorGlassLogic.h"
#include "vr/MirrorGlassMap.h"
#include "vr/MirrorRoomLogic.h"

namespace obvr::render {

// What is drawn this frame (the rolls at the open part's edges last, while it
// unrolls): up to kTabletPieces quads on the hand of the left role,
// in order - the page (the layer's picture); with the figure on a page of its
// own (vr::SetFigurePage) that page's edge and paper in plain colour and the
// figure; with the tab strip (vr::SetTabs) the page's and the figure's tabs
// with a small picture of the page and of the figure, and the figure on paper
// over the page while its tab is chosen; the Mirror tab and the mirror page
// (kTabletMirrorTabPieces, kTabletMirrorPagePieces) and the camera's buttons over its glass
// (kTabletMirrorCameraPieces). Corners in the holding controller's frame (OpenVR's axes - x
// right, y up, z back - in metres; top left, top right, bottom left, bottom
// right) with their texture coordinates; the layer's texture
// (IDirect3DTexture9) for the textured ones.
struct TabletQuadPiece {
	bool valid = false;
	bool textured = true;
	UInt32 colour = 0xFFFFFFFFu;  // ARGB, for a plain one
	// The game's page paper (vr/TabletPaper.h) instead of the plain colour,
	// u and v then in the paper's texture, its colour times `tint`; the plain
	// colour while the paper is not loaded.
	bool paper = false;
	UInt32 tint = 0xFFFFFFFFu;
	// The mirror page's glass (the reflection once there is one, else its
	// plain colour) and the dust over it (TabletQuad's own texture, drawn
	// blended; none while that texture is not made).
	bool glass = false;
	bool dust = false;
	// The camera's buttons and count on the mirror's glass: the icons'
	// texture (vr/MirrorCameraIcons.h, TabletQuad's own) times the colour; not
	// drawn while that texture is not made.
	bool camera = false;
	NiPoint3 corners[4] = {};
	float u[4] = {};
	float v[4] = {};
};

inline constexpr UInt32 kTabletPieces = 27;
// The camera's buttons and count over the mirror's glass
// (vr::MirrorCameraPiecesOf, vr::kMirrorCameraPieceCount of them).
inline constexpr UInt32 kTabletMirrorCameraPieces = 20;
// The HUD's texts above the page (vr/TabletTexts.h).
inline constexpr UInt32 kTabletTextsPiece = 25;
// The touch mark where the finger's tip would land (vr/TouchHandover.h), drawn last.
inline constexpr UInt32 kTabletTouchMarkPiece = 26;
// The Mirror tab: its paper, then the rim and the glass of its small picture.
inline constexpr UInt32 kTabletMirrorTabPieces = 14;
// The mirror page, drawn over the page's picture: the frame, the glass inside
// it, the dust over the glass.
inline constexpr UInt32 kTabletMirrorPagePieces = 17;
inline constexpr UInt32 kTabletMirrorGlassPiece = kTabletMirrorPagePieces + 1;

// Where the mirror's glass is, for whoever renders the reflection (stage 2,
// render/MirrorGlassPass.cpp).
struct MirrorPageState {
	bool up = false;  // the mirror's page is among this frame's pieces
	// The glass's four corners in the holding controller's frame (OpenVR's
	// axes, metres): top left, top right, bottom left, bottom right.
	NiPoint3 corners[4] = {};
	// This frame's captures: where the glass was drawn into each eye (index 0
	// left) and the eye's place, and the holding hand's pose the glass was
	// drawn on (the world camera's units) - reset before the frame's captures
	// (TakeDrawnEyes).
	vr::GlassOnScreen eyes[2];
	NiPoint3 handPos{0.0f, 0.0f, 0.0f};
	NiMatrix33 handRot = NiMatrix33::Identity();
	float unitsPerMetre = 0.0f;
	// The room the hand stood in at that draw (vr/MirrorRoomLogic.h): what the
	// mirror steadies its glass in.
	vr::MirrorRoom room;
	// This frame's draws of the glass with a picture laid through its camera
	// (vr/MirrorGlassMap.h), an eye each: how many, with a corner past the
	// picture (dark there), and not mapped (drawn plain dark).
	UInt32 glassDraws = 0;
	UInt32 glassOutside = 0;
	UInt32 glassUnmapped = 0;
};

// The part of the mirror's texture the glass shows: left, top, right, bottom,
// in 0..1 of the texture (all of it by default). With a valid `view` the
// picture is laid onto the glass through the camera it was rendered with
// (the steady picture, vr/MirrorGlassMap.h) instead of stuck to its corners;
// the texture must then be black outside `rect`.
struct MirrorGlassUv {
	float rect[4] = {0.0f, 0.0f, 1.0f, 1.0f};
	vr::MirrorPictureView view;
	bool unflipped = false;  // the back camera's picture: shown as a screen, not as a mirror (stuck to the corners)
};

struct TabletQuadFrame {
	bool hidden = false;
	bool valid = false;
	bool mirrorUp = false;  // the mirror's page is among the pieces
	TabletQuadPiece pieces[kTabletPieces];
	void* texture = nullptr;
};

class TabletQuad {
public:
	void Set(const TabletQuadFrame& frame) { m_frame = frame; }

	// Whether the mirror's page is up this frame, and where its glass is. The
	// one thing stage 2 asks before it renders a reflection: nothing is
	// rendered unless `up`.
	MirrorPageState MirrorPage() const {
		MirrorPageState state;
		state.up = m_frame.valid && m_frame.mirrorUp && m_frame.pieces[kTabletMirrorGlassPiece].valid;
		if (state.up) {
			for (int i = 0; i < 4; ++i) {
				state.corners[i] = m_frame.pieces[kTabletMirrorGlassPiece].corners[i];
			}
			state.eyes[0] = m_glassSeen[0];
			state.eyes[1] = m_glassSeen[1];
			state.handPos = m_glassHandPos;
			state.handRot = m_glassHandRot;
			state.unitsPerMetre = m_glassUnitsPerMetre;
			state.room = m_glassRoom;
			state.glassDraws = m_glassLaid[0];
			state.glassOutside = m_glassLaid[1];
			state.glassUnmapped = m_glassLaid[2];
		}
		return state;
	}

	// Where stage 2 hands in the reflection: the mirror's picture for each eye
	// (an IDirect3DTexture9 on the game's device, drawn as it is, premultiplied
	// or opaque) and the part of it the glass shows. With no texture the glass
	// stays its plain dark colour. One texture alone is shown to both eyes.
	void SetMirrorGlass(void* leftEye, void* rightEye, const MirrorGlassUv& uv) {
		SetMirrorGlass(leftEye, rightEye, uv, uv);
	}
	// Stage 4: each eye's picture with its own part and camera
	// (vr::GlassPictureFor picks the eye's; the left's alone is both eyes').
	void SetMirrorGlass(void* leftEye, void* rightEye, const MirrorGlassUv& leftUv, const MirrorGlassUv& rightUv) {
		m_glassTexture[0] = leftEye;
		m_glassTexture[1] = rightEye;
		m_glassUv[0] = leftUv;
		m_glassUv[1] = rightUv;
	}

	// Into the back buffer for one eye, on the hand of the left role
	// (view.hands[1]). False, drawing nothing, without a quad, a hand, or the
	// world camera's projection on the device.
	bool DrawIntoWorld(void* device, const ControllerModels::WorldView& view, bool leftEye);

	// The glass's colour under its picture (vr::MirrorShadeColour): the
	// mirror's 90 percent, dark for the shutter's blink.
	void SetMirrorShade(UInt32 colour) { m_glassShade = colour; }

	// The game's paper and the mirror's dust made now, while nothing is seen to
	// wait for them (the main menu): the paper made at the tablet's first draw
	// cost that frame about 12 ms (tablet-open-hitch.txt, 2026-11-20). Once;
	// later calls are free.
	void Prepare(void* device, bool mirror) {
		Paper(device);
		Dust(device);
		if (mirror) {
			CameraIcons(device);  // the camera's buttons: only with the Mirror tab on
		}
	}

	// The eyes the tablet was drawn into since the last asking (1 the left, 2
	// the right; 3 both - the overlay need not show it), and a fresh count
	// from here. Asked once a frame, at Present, after the frame's captures
	// and before the next frame's: a frame with no capture at all answers 0,
	// and the overlay shows the tablet. Serial(): the tablet's frame those
	// captures drew in (the refusal lines' "tablet's frame"), read before.
	UInt32 TakeDrawnEyes() {
		SayDrawCost();
		const UInt32 eyes = m_eyes;
		m_eyes = 0;
		m_glassSeen[0] = vr::GlassOnScreen{};
		m_glassSeen[1] = vr::GlassOnScreen{};
		m_glassLaid[0] = m_glassLaid[1] = m_glassLaid[2] = 0;
		++m_serial;
		return eyes;
	}
	UInt32 Serial() const { return m_serial; }

private:
	// The paper's texture on the game's device, made the first time a piece
	// asks for it; tried once.
	void* Paper(void* device);
	// One eye's draw (DrawIntoWorld, which times it).
	bool DrawEye(void* device, const ControllerModels::WorldView& view, bool leftEye);
	// The mirror page's draws since the last hand-script mark, said at the next.
	void SayDrawCost();
	// The mirror's dust, made the same way (vr/MirrorDust.h).
	void* Dust(void* device);
	// The camera's icons, made the same way (vr/MirrorCameraIcons.h).
	void* CameraIcons(void* device);

	TabletQuadFrame m_frame;
	void* m_paper = nullptr;
	bool m_paperTried = false;
	void* m_dust = nullptr;
	bool m_dustTried = false;
	void* m_cameraIcons = nullptr;
	bool m_cameraIconsTried = false;
	void* m_glassTexture[2] = {nullptr, nullptr};
	MirrorGlassUv m_glassUv[2];
	UInt32 m_glassShade = 0xFFE6E6E6u;  // vr::MirrorShadeColour(vr::kMirrorShadeLevel)
	// Where the glass went into each eye this frame, and on which hand pose (MirrorPage).
	vr::GlassOnScreen m_glassSeen[2];
	NiPoint3 m_glassHandPos{0.0f, 0.0f, 0.0f};
	NiMatrix33 m_glassHandRot = NiMatrix33::Identity();
	float m_glassUnitsPerMetre = 0.0f;
	vr::MirrorRoom m_glassRoom;
	// This frame's glass draws laid through the picture's camera: all, with a
	// corner past the picture, not mapped (MirrorPageState).
	UInt32 m_glassLaid[3] = {0, 0, 0};
	UInt32 m_eyes = 0;  // bit 1 left, bit 2 right
	// The eyes' draws with the mirror page up since the last mark (SayDrawCost):
	// performance-counter ticks, the worst, how many.
	long long m_mirrorDrawTicks = 0;
	long long m_mirrorDrawWorst = 0;
	UInt32 m_mirrorDraws = 0;
	// The frame's count (TakeDrawnEyes), and the world projection of its
	// first eye, for the second when the 2D pass between them set another.
	UInt32 m_serial = 1;
	UInt32 m_projectionSerial = 0;
	d3d9::Matrix4 m_projection{};
	bool m_reported = false;
	// The eye's refusals, said with their reason and frame (docs/flicker-inventory.md
	// NEW-3), the first several; and per eye the frame the near plane began to
	// cut the tablet (0: not cut), its start and end said the first several times.
	UInt32 m_refusedLines = 12;
	UInt32 m_cutFrom[2] = {0, 0};
	UInt32 m_cutLines = 24;
	void NoteNearCut(bool leftEye, UInt32 cutPieces, UInt32 behindPieces);
	void NoteRefused(bool leftEye, const char* why);
};

}  // namespace obvr::render
