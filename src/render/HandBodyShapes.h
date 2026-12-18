#pragma once

#include "core/Types.h"
#include "render/ControllerModels.h"
#include "render/D3D9Types.h"

namespace obvr::render {

// [Debug] ShowHandBodies: the hands', fingers' and blade's Havok capsules
// (game/HandBodies.h, HandBodyShapesNow) drawn into each eye's picture where
// Havok has them this frame, see-through and over everything, so a film shows
// them over the drawn hands - the palms yellow, the finger links cyan, the
// blade magenta. Drawn the way the real controllers are drawn into the world
// (ControllerModels::DrawIntoWorld): projected on the CPU through the
// projection the eye was drawn with, as pre-transformed triangles, the
// device's state put back after. A tool for films and checks, off by default.
class HandBodyShapes {
public:
	HandBodyShapes() = default;
	HandBodyShapes(const HandBodyShapes&) = delete;
	HandBodyShapes& operator=(const HandBodyShapes&) = delete;
	~HandBodyShapes();

	// Into the back buffer for one eye, after the world. False, drawing
	// nothing, when it is off, no body stands, or the device's projection is
	// not the world camera's.
	bool DrawIntoWorld(void* device, const ControllerModels::WorldView& view, bool leftEye);

private:
	d3d9::Matrix4 m_projection{};  // the world camera's, the last time it was on the device
	bool m_haveProjection = false;
	void* m_mesh = nullptr;  // the scratch the capsules are built in, made on the first draw
	bool m_reported = false;
	bool m_refusedReported = false;
};

}  // namespace obvr::render
