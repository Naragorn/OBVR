#pragma once

#include "vr/TabletScroll.h"

namespace obvr::vr {

enum class PracticeStep { Ready, Retry, Pull, Open, Done };

struct InventoryPractice {
	TabletScrollState scroll;
	PracticeStep step = PracticeStep::Ready;
	bool armed = false;
	float doneSeconds = 0;
};

// Use the real two-grip scroll with a private menu state. No menu key ever
// leaves the exercise. Require a deliberate close, never an automatic rollback.
inline PracticeStep StepPractice(InventoryPractice& s, TabletScrollFrame f) {
	using P = PracticeStep;
	if (s.step == P::Done) {
		s.doneSeconds += f.dt;
		return s.step;
	}
	const bool both = f.grip[0] && f.grip[1];
	const bool pulling = s.step == P::Pull || s.step == P::Open;
	if (!f.tracked || (pulling && !both)) {
		s.armed = false;
	}
	if (!s.armed) {
		s.armed = f.tracked && !f.grip[0] && !f.grip[1];
		if (!s.armed) return s.step = P::Retry;
		s.scroll = TabletScrollState{};
		s.step = P::Ready;
	}
	f.allowed = f.handsEmpty = true;
	f.menuMode = f.tabletUp = s.step != P::Ready;
	const auto result = StepTabletScroll(s.scroll, f);
	if (result.began) s.step = P::Pull;
	if (result.amount >= 1.0f) s.step = P::Open;
	if (result.rolledUp || result.phase == TabletScrollPhase::RollingBack) {
		if (s.step == P::Open) return s.step = P::Done;
	} else if (!both || s.step != P::Ready) {
		return s.step;
	}
	s.armed = false;
	return s.step = P::Retry;
}

}  // namespace obvr::vr
