#include "camera/TargetRowLog.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/NearbyItems.h"
#include "game/QuickKeys.h"

namespace obvr::camera {
namespace {

struct RowLogState {
	UInt32 ref = 0;
	UInt32 frames = 0;
	UInt32 lines = 60;
};

RowLogState& State() {
	static RowLogState s;
	return s;
}

double D(float v) { return static_cast<double>(v); }

}  // namespace

void LogTargetRowFrame(const TargetRowTrace& t) {
	RowLogState& s = State();
	if (t.ref != s.ref) {
		s.ref = t.ref;
		s.frames = 0;
	}
	if (s.frames < 3 && s.lines > 0) {
		--s.lines;
		char rowName[48] = {};
		if (s.frames == 0) {
			const UInt32 rowBase =
				mem::LooksLikeObjectAddress(t.ref) ? *reinterpret_cast<const UInt32*>(t.ref + addr::kRefBaseFormOffset) : 0;
			if (mem::LooksLikeObjectAddress(rowBase)) {
				game::ReadFormFullName(rowBase, rowName, sizeof(rowName));
			}
		}
		OBVR_LOG("Hands: row on %08X (type %u \"%s\"), frame %u - hit %s at %.0f %.0f %.0f (the bound %s %.0f %.0f %.0f radius "
		         "%.0f, %s, the pick's frame %u on it), wanted %.0f %.0f %.0f, hang %.0f %.0f %.0f, %.2f m from the head",
		         t.ref, game::RefBaseFormType(t.ref), rowName, s.frames + 1, t.from, D(t.hit.x), D(t.hit.y), D(t.hit.z),
		         t.haveHitBound ? "at" : "unknown", D(t.hitCentre.x), D(t.hitCentre.y), D(t.hitCentre.z), D(t.hitRadius),
		         t.withinSlack ? "within its slack" : "OUTSIDE its slack", t.pickFrames + 1, D(t.wanted.x), D(t.wanted.y),
		         D(t.wanted.z), D(t.hang.x), D(t.hang.y), D(t.hang.z), D(t.metres));
	}
	++s.frames;
}

}  // namespace obvr::camera
