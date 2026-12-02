#include "camera/HeldNameRowStep.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/HeldNameHook.h"
#include "game/NearbyItems.h"
#include "game/QuickKeys.h"

namespace obvr::camera {
namespace {

struct RowStepState {
	HeldRowState row;
	HeldRowMode lastMode = HeldRowMode::None;
	UInt32 lines = 40;
};

RowStepState& State() {
	static RowStepState s;
	return s;
}

const char* ModeName(HeldRowMode mode) {
	switch (mode) {
	case HeldRowMode::None:
		return "the pointing row's";
	case HeldRowMode::Held:
		return "under the held thing";
	case HeldRowMode::Old:
		return "kept where it was while the old text fades";
	case HeldRowMode::Hidden:
		return "hidden until the held thing's name is up";
	}
	return "?";
}

void SayMode(RowStepState& s, const HeldRowInput& in, const HeldRowOut& out) {
	const bool changed = out.mode != s.lastMode || out.firstHeldFrame;
	s.lastMode = out.mode;
	if (!changed || s.lines == 0) {
		return;
	}
	--s.lines;
	if (out.firstHeldFrame) {
		char name[64] = {};
		const UInt32 base = game::RefBaseForm(out.ref);
		if (base != 0) {
			game::ReadFormFullName(base, name, sizeof(name));
		}
		OBVR_LOG("Held name: \"%s\" (%08X, type %02X) hangs under it - %.1f units below its middle (the bound's "
		         "radius %.1f kept for the hold), at %.0f %.0f %.0f",
		         name, out.ref, base != 0 ? game::RefBaseFormType(out.ref) : 0u,
		         static_cast<double>(in.centre.z - out.wanted.z), static_cast<double>(State().row.radius),
		         static_cast<double>(out.wanted.x), static_cast<double>(out.wanted.y), static_cast<double>(out.wanted.z));
		return;
	}
	OBVR_LOG("Held name: the row %s (the hold %08X, the info on %08X, up %d)", ModeName(out.mode), in.heldNameRef,
	         in.infoRef, in.infoUp ? 1 : 0);
}

}  // namespace

HeldRowOut StepHeldNameRow(UInt32 infoRef, bool infoUp) {
	RowStepState& s = State();
	HeldRowInput in;
	in.heldNameRef = game::HeldNameGiven();
	in.infoRef = infoRef;
	in.infoUp = infoUp;
	if (in.heldNameRef != 0 && mem::LooksLikeObjectAddress(in.heldNameRef)) {
		in.haveBound = game::RefWorldBound(in.heldNameRef, in.centre, in.radius);
	}
	const HeldRowOut out = StepHeldRow(s.row, in);
	SayMode(s, in, out);
	return out;
}

}  // namespace obvr::camera
