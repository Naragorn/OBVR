#include "game/GameLoadCount.h"

#include <atomic>

namespace obvr::game {

namespace {
std::atomic<UInt32>& Count() {
	static std::atomic<UInt32> s_count{0};
	return s_count;
}
}  // namespace

void NoteGameLoaded() { Count().fetch_add(1); }

UInt32 GameLoadCount() { return Count().load(); }

}  // namespace obvr::game
