#include "camera/hands/Alchemy.h"

#include "game/AlchemyPredict.h"
#include "game/AlchemyProbe.h"
#include "test/HandScriptRuntime.h"
#include "ui/AlchemyCard.h"

namespace obvr::camera::hands {

void StepAlchemy(const HandStep& step, const HandShared& shared, const vr::HandModeFrame& frame) {
	game::ProbeAlchemyAtMark(test::HandScriptMarkName());
	game::alchemy::CheckPredictionAtMark(test::HandScriptMarkName());
	ui::StepAlchemyCard(step, shared, frame);
}

}  // namespace obvr::camera::hands
