#include "game/AlchemyBenchView.h"

namespace obvr::game {

namespace {
AlchemyBenchView g_benchView;
}  // namespace

const AlchemyBenchView& CurrentAlchemyBenchView() {
	return g_benchView;
}

}  // namespace obvr::game
