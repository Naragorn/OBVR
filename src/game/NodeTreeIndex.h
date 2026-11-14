#pragma once

// The model trees' lookups by name answered from an index of the tree
// (game/NodeTreeIndexLogic.h) for as long as one of OBVR's callbacks runs.
// Between two callbacks the engine runs and may free or swap any part of a
// tree, so nothing of an index outlives the callback it was made in: outside
// a scope every lookup walks the tree as before.

#include "core/Types.h"
#include "game/GameTypes.h"
#include "game/NodeNameList.h"

namespace obvr::game {

// While one lives, FindFirstPersonNode, FindNodesNamed and
// CollectNodesContaining (game/FirstPersonHide.h) read an index of the tree
// they are asked about - the first-person model's, made at its first lookup,
// and the tree IndexTreeForScope names. The last one to go drops the indexes.
class TreeIndexScope {
public:
	TreeIndexScope();
	~TreeIndexScope();
	TreeIndexScope(const TreeIndexScope&) = delete;
	TreeIndexScope& operator=(const TreeIndexScope&) = delete;

private:
	bool m_counted = false;
};

// A callback of the engine's run inside a scope: installed in its place.
template <void (*Callback)()>
void InTreeIndexScope() {
	const TreeIndexScope scope;
	Callback();
}

// The tree under `root` indexed for the lookups of the scope that is open -
// the player's body, whose bones are looked up several times a frame
// (game/BodyIk.cpp). Nothing outside a scope.
void IndexTreeForScope(NiAVObject* root);

// The indexes dropped: before or after a change OBVR itself makes to a tree
// inside a scope (the bow's arrow hung on a hand). The next lookup of the
// first-person model reads the tree again.
void ForgetTreeIndexes();

// The lookups, for game/FirstPersonHide.cpp. Each answers false when the
// index has no say - no scope, a tree not indexed or too big for an index, a
// tree that changed since it was read - and the caller walks the tree.
namespace tree_index {

bool FindNamed(NiAVObject* under, const ListEntry& wanted, NiAVObject*& found);
bool FindEach(NiAVObject* under, const ListEntry* wanted, UInt32 count, NiAVObject** out, UInt32& found);
bool Collect(NiAVObject* under, const char* part, NiAVObject** out, UInt32 capacity, UInt32& found);

}  // namespace tree_index

}  // namespace obvr::game
