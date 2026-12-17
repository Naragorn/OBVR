#include "game/ShapeGrip.h"

#include <windows.h>

#include "core/Config.h"
#include "game/NearbyItems.h"

namespace obvr::game {
namespace {

void TakeMoment(void* context, const NiPoint3& v) { AddVertex(*static_cast<ShapeMoments*>(context), v); }

struct ExtentWalk {
	const ShapeAxes* axes;
	ShapeExtent extent;
};

void TakeExtent(void* context, const NiPoint3& v) {
	ExtentWalk& walk = *static_cast<ExtentWalk*>(context);
	AddExtent(walk.extent, *walk.axes, v);
}

double MicrosecondsSince(const LARGE_INTEGER& from) {
	LARGE_INTEGER now;
	LARGE_INTEGER frequency;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&frequency);
	return static_cast<double>(now.QuadPart - from.QuadPart) * 1.0e6 / static_cast<double>(frequency.QuadPart);
}

}  // namespace

bool ShapeGripWanted(float& perMetre) {
	const Config& config = GetConfig();
	perMetre = config.tracker.unitsPerMetre > 0.0f ? config.tracker.unitsPerMetre : 70.0f;
	return config.hands.fitGrip;
}

bool ReadObjectShape(const NiAVObject* node, ObjectShape& out, UInt32& vertices, double& microseconds) {
	LARGE_INTEGER start;
	QueryPerformanceCounter(&start);
	vertices = 0;
	ShapeMoments moments;
	ShapeAxes axes;
	bool read = node != nullptr && ForEachVertexUnder(node, TakeMoment, &moments) && PrincipalAxes(moments, axes);
	if (read) {
		ExtentWalk walk{&axes, ShapeExtent{}};
		read = ForEachVertexUnder(node, TakeExtent, &walk) && ObjectShapeOf(axes, walk.extent, out);
	}
	vertices = moments.count;
	microseconds = MicrosecondsSince(start);
	return read;
}

}  // namespace obvr::game
