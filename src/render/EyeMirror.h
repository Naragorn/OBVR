#pragma once

#include "core/Types.h"
#include "render/D3D9Types.h"
#include "render/DxvkInterop.h"
#include "render/EyeGeometry.h"
#include "render/GameDevice.h"
#include "render/InteropBracket.h"

namespace obvr::render {

// Two pictures OBVR owns, one per eye, each holding the last frame that was
// drawn for that eye.
//
// This exists because of one measured fact: the compositor counts a frame as
// delivered only when both eyes have been submitted. The first attempt at
// alternate eye rendering submitted one eye per frame and let the compositor
// hold the other eye's last texture. Every call reported success, no error of
// any kind reached the log, and SteamVR faded to Home after about ten frames -
// which is what it documents doing when an application stops delivering. So a
// single eye is a successful call and not a frame. The evidence is
// docs/verification/OBVR-aer-refused.log, and it says so by omission: there is
// nothing in it.
//
// Both eyes therefore have to be submitted every frame, which means the eye
// that was not drawn this time still needs a picture of its own. It cannot be
// the back buffer, because there is only one of those and the game is about to
// draw the next frame into it. Hence a copy per eye, owned here, alive for as
// long as OBVR wants it.
//
// What this costs is one full-screen GPU copy per frame. What it buys is that
// the two eyes hold pictures drawn from two different camera positions, which
// is the whole point.
class EyeMirror {
public:
	~EyeMirror() { Destroy(); }

	EyeMirror() = default;
	EyeMirror(const EyeMirror&) = delete;
	EyeMirror& operator=(const EyeMirror&) = delete;

	// Makes both pictures at the size the headset asked for, works out where
	// Oblivion's frame belongs inside each of them, and blacks out the rest.
	//
	// The texture is the eye's whole field of view; the game's frame occupies
	// only the part of it the game's own field of view is entitled to. That
	// is the difference between a world at its real size and a world magnified
	// by whatever ratio two unrelated frustums happen to have.
	//
	// CreateTexture rather than CreateRenderTarget, and the reason is in
	// D3D9Types.h: in DXVK only the former produces an image carrying
	// VK_IMAGE_USAGE_SAMPLED_BIT, SteamVR requires it, and usage is settled
	// when an image is created. A surface from CreateRenderTarget would be
	// perfectly good to draw into and impossible to submit.
	// `ipdMetres` and `flatDepthMetres`: a flat picture shown at that depth
	// rather than at infinity - each eye's copy moved towards the nose by
	// the parallax (EyeGeometry.h, FlatParallaxPixels); 0 for either keeps
	// it at infinity as before.
	bool Create(void* gameDevice, UInt32 textureWidth, UInt32 textureHeight,
	            const EyeProjection& leftEye, const EyeProjection& rightEye,
	            float gameFovDegrees, bool gameFovIsFor4x3, float cameraTanHalfWidth,
	            float cameraTanHalfHeight, float menuScale, float menuAspect, float ipdMetres = 0.0f,
	            float flatDepthMetres = 0.0f);

	void Destroy();

	bool IsReady() const { return m_eye[0].interop != nullptr && m_eye[1].interop != nullptr; }

	// Copies what the game has just drawn into one eye's own picture. Pure
	// Direct3D 9 - it must be called with no submission queue held, because
	// it puts work on the very queue the bracket locks.
	//
	// The first call fills both eyes rather than one. Otherwise the eye that
	// is not drawn first would be submitted once holding whatever an
	// uninitialised render target happens to contain, which is a flash of
	// something in one eye at exactly the moment the wearer is looking for
	// whether this works at all.
	// bothEyes fills both copies from the same picture, which is what a menu
	// wants: there is no camera and no eye separation, so anything else would
	// be inventing depth that is not there.
	bool CopyBackBuffer(void* gameDevice, bool isLeft, bool bothEyes = false);

	// Brackets both pictures for submission: re-reads their layouts, flushes,
	// locks the queue and moves both into TRANSFER_SRC_OPTIMAL.
	//
	// Held through this rather than through a pair of calls, because the
	// undo is not optional. A path that returns early with the queue locked
	// freezes Oblivion against its own renderer, and the log stays empty.
	class Submission {
	public:
		Submission(EyeMirror& mirror, void* gameDevice) : m_mirror(mirror) {
			m_held = mirror.BeginSubmit(gameDevice);
		}
		~Submission() { m_mirror.EndSubmit(); }

		Submission(const Submission&) = delete;
		Submission& operator=(const Submission&) = delete;

		bool IsHeld() const { return m_held; }

	private:
		EyeMirror& m_mirror;
		bool m_held = false;
	};

	// Dresses the current pair for a pause menu the way vanilla dresses its own
	// static menu background: the world desaturated and re-toned (the sepia
	// look bStaticMenuBackground gives), not a colour laid over it. Each
	// eye's picture is copied aside and drawn back through a small pixel
	// shader - grey = dot(rgb, luminance), then grey times the tone in
	// shadeColorArgb's rgb, blended back towards the original by the
	// strength its alpha carries (0 meaning no shade at all). The side
	// strips only one eye shows are blacked out too (trimToSharedWindow),
	// so all four picture edges sit at angles both eyes agree on. See
	// MenuShade.h for why each piece exists. A black tone only darkens and is
	// drawn as a blended black quad instead, without the copy (DarkenEyes).
	//
	// Runs once per captured pair: the flag it sets survives until the next
	// CopyBackBuffer overwrites the pictures, which is also what naturally
	// undresses them - the world's next frame arrives untoned and untrimmed.
	// Pure Direct3D 9, so it must be called with no submission queue held.
	bool PrepareHeldShade(void* gameDevice, UInt32 shadeColorArgb, bool trimToSharedWindow);

	// The same shader over the rectangle occupied by a flat cinema picture.
	// Loading screens use this after their letterboxed copy; unlike a held
	// stereo pair they have neither per-eye world destinations nor a shared
	// edge window to trim to.
	bool PrepareFlatShade(void* gameDevice, UInt32 shadeColorArgb);
	bool IsHeldShaded() const { return m_heldShaded; }
	// The darkening pass refused (DarkenEyes): a partial fade cannot be drawn
	// into the pictures (vr::DressFreshPair), which is a black shade only.
	bool ShadeUnavailable() const { return m_darkenUnavailable; }

	// Both pictures filled opaque black, whole: for a flat frame whose menu
	// is shown on the overlay quad instead (HeadsetRenderer, flatBlack).
	// After the copy, so everything the copy settles - the placement, the
	// cropping, the held flag - stands as on any cinema frame. A StretchRect
	// from a small black render target (ColorFilled once), not a ColorFill
	// on the eyes: DXVK defers that and the compositor would read the copy
	// (EyeMirror.cpp). No pipeline state; pure Direct3D 9, no queue held.
	// False, said once, when the device refuses it.
	bool BlackOut(void* gameDevice);

	// The back buffer the monitor is about to show filled black, the same
	// blit from the same small black picture ([Render] MonitorMenusOnly).
	// From the Present hook after the eyes were taken, so the headset never
	// sees it. False, said once, when the device refuses it.
	bool BlackOutBackBuffer(void* gameDevice);

	// Both pictures written as BMPs, OBVR-Eye-Left-<mark>.bmp and
	// OBVR-Eye-Right-<mark>.bmp in the game's folder (Debug.EyeDump).
	// Pure Direct3D 9, no queue held. False when either was refused.
	bool DumpEyes(void* gameDevice, const char* mark, UInt32 divisor = 4);
	// One eye (0 left, 1 right) as OBVR-Eye-<Left|Right>-<name>.bmp, at a
	// divisor-th of its size (Debug.EyeDumpFrames: a frame of a run).
	bool DumpEye(void* gameDevice, unsigned eye, const char* name, UInt32 divisor);
	// The back buffer the monitor is about to show, as OBVR-Eye-Right-<name>.bmp
	// (the name the frame-series tools read): the world as the engine drew
	// it once, for a run with Stereo=none, where the eye pictures are a flat
	// frame OBVR does not refresh (2026-11-02).
	bool DumpBackBuffer(void* gameDevice, const char* name, UInt32 divisor);

	// Draws the captured 2D layer over the back buffer the monitor is about
	// to show, composited with its alpha. The redirect takes menus and the
	// HUD out of that picture on their way to the headset; this puts a copy
	// back on the monitor, so the game stays readable there when the headset
	// does not. Runs from the Present hook after the eyes were copied, so the
	// headset never sees this draw. Pure Direct3D 9, no queue held.
	bool BlendLayerOntoBackBuffer(void* gameDevice, void* layerTexture);

	const BackBufferImage& GetImage(bool isLeft) const { return m_eye[isLeft ? 0 : 1].image; }
	// The eye texture's level-0 surface, for drawing into the picture before
	// the submit (render::ControllerModels).
	void* EyeSurface(bool isLeft) const { return m_eye[isLeft ? 0 : 1].surface; }

	// The flat picture's size in eye-texture pixels (one size in both eyes)
	// and the window of the frame it shows, for a laser to point at it.
	// False before Create.
	bool FlatPlacement(SInt32& width, SInt32& height, d3d9::Rect& source) const {
		if (!IsReady()) {
			return false;
		}
		width = m_eye[0].flatDestination.right - m_eye[0].flatDestination.left;
		height = m_eye[0].flatDestination.bottom - m_eye[0].flatDestination.top;
		source = m_flatSource;
		return width > 0 && height > 0;
	}

	UInt32 GetWidth() const { return m_width; }
	UInt32 GetHeight() const { return m_height; }
	UInt32 GetFormat() const { return m_format; }

	// Whether any part of Oblivion's frame had to be cut away to fit.
	bool WasCropped() const { return m_cropped; }

private:
	bool PrepareShade(void* gameDevice, UInt32 shadeColorArgb,
	                  bool trimToSharedWindow, bool flatPicture);
	// A black shade's cheap pass (EyeMirrorDarken.cpp): a blended black quad
	// per eye instead of the copy and the sepia shader.
	bool DarkenEyes(void* gameDevice, UInt32 shadeColorArgb, bool trimToSharedWindow, bool flatPicture);
	bool BeginSubmit(void* gameDevice);
	void EndSubmit() { m_bracket.Release(); }

	bool CreateOne(void* gameDevice, int index);

	// Builds what the sepia pass needs, once: a scratch copy of the eye
	// picture for the shader to read - a shader must never sample the surface
	// it writes - and the ps_2_0 shader itself, assembled at runtime through
	// d3dx9_27.dll, which Oblivion imports and therefore ships with.
	bool EnsureShadeResources(void* gameDevice);
	// The small opaque black render target BlackOut and BlackOutBackBuffer
	// blit from, made and filled once.
	bool EnsureBlackSource(void* gameDevice);

	struct Eye {
		void* texture = nullptr;  // IDirect3DTexture9
		void* surface = nullptr;  // IDirect3DSurface9, level 0 of that texture
		void* interop = nullptr;  // ID3D9VkInteropTexture
		BackBufferImage image;

		// Where Oblivion's frame is copied to inside this eye's texture, and
		// which part of the frame is used. Worked out once, because neither
		// the eye's frustum nor the game's can change within a run.
		d3d9::Rect destination = {};
		d3d9::Rect source = {};

		// Where a flat picture goes: menus, videos, loading screens. Smaller
		// and centred, so it reads as a screen in front of the wearer rather
		// than as the world.
		d3d9::Rect flatDestination = {};

		// The part of destination that shows frame pixels BOTH eyes show.
		// Worked out once in Create, from the two source slices, because the
		// placements cannot change within a run. What lies outside it in one
		// eye has no partner edge in the other - see MenuShade.h.
		d3d9::Rect commonDestination = {};
	};

	// Index 0 is the left eye, 1 the right. Which eye a frame belongs to is
	// camera::IsLeftEyeFrame and nothing here decides it independently - the
	// camera hook has already moved the camera by the time this runs, and the
	// two disagreeing would show each eye the other's viewpoint.
	Eye m_eye[2];

	// The eye texture's size - the eye's whole field of view.
	UInt32 m_width = 0;
	UInt32 m_height = 0;

	// Oblivion's own frame, which covers only part of that. Kept because the
	// source rectangle is in its coordinates, not the texture's.
	UInt32 m_frameWidth = 0;
	UInt32 m_frameHeight = 0;

	// The corner of that frame the game lays its 2D in - the size it believes
	// its screen is. Equal to the frame when no resize happened; smaller when
	// the frame is eye-sized, and then it is what the flat picture must show
	// instead of a mostly-empty buffer.
	UInt32 m_contentWidth = 0;
	UInt32 m_contentHeight = 0;

	// Which slice of the frame a flat picture takes, so a cinema shape is a
	// crop rather than a squeeze.
	d3d9::Rect m_flatSource = {};

	UInt32 m_format = 0;  // D3DFORMAT, taken from the back buffer

	// The filter StretchRect is given. Linear, because the copy scales now -
	// but a device that refuses linear stretching falls back to point rather
	// than losing the picture.
	UInt32 m_filter = 0;

	// Whether any part of Oblivion's frame had to be cut away to fit. Only
	// happens when the game renders wider than the headset can show.
	bool m_cropped = false;

	// Whether the last copy was a flat one. A change either way needs the
	// margin blacking out again, because the two placements are different
	// sizes and the larger leaves pixels outside the smaller.
	bool m_lastWasFlat = false;
	bool m_everCopied = false;

	// Whether both pictures have ever been written to.
	bool m_primed = false;

	// Whether the held pair currently wears the menu dressing. Cleared by
	// every copy, because a copy replaces the very pixels the dressing was
	// painted on.
	bool m_heldShaded = false;

	// Said once per run each, so a device that refuses the pass does not
	// refuse it into the log every frame.
	bool m_shadeFailureLogged = false;
	bool m_blackOutFailureLogged = false;
	bool m_monitorFailureLogged = false;
	bool m_monitorBlackFailureLogged = false;

	// The sepia pass's standing pieces, built on first use and kept for the
	// mirror's lifetime. m_shadeResourcesTried keeps a failed build from
	// being retried every menu.
	void* m_scratchTexture = nullptr;  // IDirect3DTexture9
	void* m_scratchSurface = nullptr;  // its level 0
	void* m_sepiaShader = nullptr;     // IDirect3DPixelShader9
	bool m_shadeResourcesTried = false;
	bool m_darkenUnavailable = false;  // DarkenEyes refused once: no picture fade

	// BlackOut's source: a small render target filled black once, built on
	// first use. A blit from it reaches the compositor; a ColorFill on the
	// eyes did not (DXVK defers it).
	static constexpr UInt32 kBlackSourceSize = 16;
	void* m_blackTexture = nullptr;  // IDirect3DTexture9
	void* m_blackSurface = nullptr;  // its level 0

	InteropBracket m_bracket;
};

}  // namespace obvr::render
