#include "game/NodeTreeIndex.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FirstPersonArms.h"
#include "game/FirstPersonHide.h"
#include "game/NodeTreeIndexScopeLogic.h"
#include "platform/Win32Min.h"

namespace obvr::game {
namespace {

// The lookups hand addresses out as the pointers the callers ask for.
static_assert(sizeof(NiAVObject*) == sizeof(UInt32), "scene objects are addressed in 32 bits");

// The tree as the walks of game/FirstPersonHide.cpp read it.
struct GameReader {
	bool Readable(UInt32 object) const { return mem::LooksLikeObjectAddress(object); }
	const char* Name(UInt32 object, UInt32& length) const {
		return NiNameOf(reinterpret_cast<const void*>(object), length);
	}
	bool IsNode(UInt32 object) const { return NiObjectIsNode(reinterpret_cast<const void*>(object)); }
	const UInt32* Children(UInt32 object, UInt32& count) const {
		return reinterpret_cast<const UInt32*>(NodeChildren(reinterpret_cast<const NiAVObject*>(object), count));
	}
	UInt32 FirstPersonRoot() const { return reinterpret_cast<UInt32>(FirstPersonArmsNode()); }
};

struct State {
	TreeIndexes indexes;
	bool said = false;
};

State& TheState() {
	static State s_state;
	return s_state;
}

UInt32 AddressOf(const NiAVObject* object) { return reinterpret_cast<UInt32>(object); }

// Once early, so a short session's log has it, then every few minutes.
void SayCounts(State& state) {
	TreeIndexes& s = state.indexes;
	if ((state.said || s.callbacks < 1024) && s.callbacks < 32768) {
		return;
	}
	OBVR_LOG("Trees: the lookups by name read from an index - %u callbacks, %u tree(s) indexed, %u lookups answered, "
	         "%u index(es) dropped for a tree that changed, %u tree(s) too big for one",
	         s.callbacks, s.indexed, s.answered, s.dropped, s.tooBig);
	state.said = true;
	s.callbacks = s.indexed = s.answered = s.dropped = s.tooBig = 0;
}

}  // namespace

TreeIndexScope::TreeIndexScope() : m_counted(OpenTreeScope(TheState().indexes, GetCurrentThreadId())) {}

TreeIndexScope::~TreeIndexScope() {
	State& state = TheState();
	if (CloseTreeScope(state.indexes, m_counted)) {
		SayCounts(state);
	}
}

void IndexTreeForScope(NiAVObject* root) {
	GameReader reader;
	NameTreeForScope(TheState().indexes, reader, GetCurrentThreadId(), AddressOf(root));
}

void ForgetTreeIndexes() { ForgetTrees(TheState().indexes, GetCurrentThreadId()); }

namespace tree_index {

bool FindNamed(NiAVObject* under, const ListEntry& wanted, NiAVObject*& found) {
	GameReader reader;
	UInt32 address = 0;
	if (!IndexedFindNamed(TheState().indexes, reader, GetCurrentThreadId(), AddressOf(under), wanted, address)) {
		return false;
	}
	found = reinterpret_cast<NiAVObject*>(address);
	return true;
}

bool FindEach(NiAVObject* under, const ListEntry* wanted, UInt32 count, NiAVObject** out, UInt32& found) {
	GameReader reader;
	return IndexedFindEach(TheState().indexes, reader, GetCurrentThreadId(), AddressOf(under), wanted, count,
	                       reinterpret_cast<UInt32*>(out), found);
}

bool Collect(NiAVObject* under, const char* part, NiAVObject** out, UInt32 capacity, UInt32& found) {
	GameReader reader;
	return IndexedCollect(TheState().indexes, reader, GetCurrentThreadId(), AddressOf(under), part,
	                      reinterpret_cast<UInt32*>(out), capacity, found);
}

}  // namespace tree_index

}  // namespace obvr::game
