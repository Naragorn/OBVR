#pragma once

// When a tree's index (game/NodeTreeIndexLogic.h) may be read, and what
// happens to it. An index is made and read only inside a scope - one of
// OBVR's callbacks, on the thread that runs it - and dropped when the scope
// ends: between two callbacks the engine runs and may free or swap any part
// of a tree. Two trees have one: the first-person model's, made at the first
// lookup from its root, and the tree a caller names (the player's body).
//
// A lookup answers false when the index has no say and the caller walks the
// tree as outside a scope: no scope, another thread, a tree that has no
// index, one too big for an index (not tried again in the scope), a lookup
// begun below the root of a tree deeper than the walks go. An object handed
// out is checked first (StillAsIndexed); one that fails drops the index and
// the walk answers that lookup - the next lookup from the root reads the tree
// again, and after two drops in one scope the walks answer until it ends.
//
// Pure: the tree is read through the reader of NodeTreeIndexLogic.h, which
// here also says where the first-person model's root is now
// (UInt32 FirstPersonRoot()). node_tree_index_test.

#include "core/Types.h"
#include "game/NodeTreeIndexLogic.h"

namespace obvr::game {

struct TreeIndexes {
	enum class Kept : UInt8 { None, Live, Refused };
	struct Tree {
		TreeIndex index;
		UInt32 root = 0;
		Kept state = Kept::None;
		UInt32 drops = 0;  // in this scope
	};
	enum : UInt32 { kFirstPerson = 0, kNamed = 1, kTrees = 2 };
	static constexpr UInt32 kMostDrops = 2;
	static constexpr UInt32 kMostNames = 48;      // a lookup of several names
	static constexpr UInt32 kMostCollected = 64;  // a lookup by a part of the name

	Tree trees[kTrees];
	UInt32 scopes = 0;  // open now
	UInt32 thread = 0;  // the thread that opened them
	// Counted for the caller's line in the log, which clears them.
	UInt32 callbacks = 0;
	UInt32 indexed = 0;
	UInt32 answered = 0;
	UInt32 dropped = 0;
	UInt32 tooBig = 0;
};

// A scope opened: true when it counts - the first, or another on the thread
// that holds the open ones. One opened on another thread meanwhile stands for
// nothing (false), and is closed as such.
inline bool OpenTreeScope(TreeIndexes& s, UInt32 thread) {
	if (s.scopes == 0) {
		s.thread = thread;
	}
	if (s.thread != thread) {
		return false;
	}
	++s.scopes;
	return true;
}

// A scope closed, with what OpenTreeScope answered for it: true when it was
// the last one open - the indexes are dropped and a callback is counted.
inline bool CloseTreeScope(TreeIndexes& s, bool counted) {
	if (!counted || s.scopes == 0 || --s.scopes > 0) {
		return false;
	}
	for (TreeIndexes::Tree& tree : s.trees) {
		tree.state = TreeIndexes::Kept::None;
		tree.drops = 0;
	}
	++s.callbacks;
	return true;
}

inline bool InTreeScope(const TreeIndexes& s, UInt32 thread) { return s.scopes > 0 && s.thread == thread; }

namespace tree_index_detail {

template <class Reader>
bool IndexTree(TreeIndexes& s, TreeIndexes::Tree& tree, Reader& reader, UInt32 root) {
	tree.root = root;
	if (tree.drops >= TreeIndexes::kMostDrops) {
		tree.state = TreeIndexes::Kept::Refused;
		return false;
	}
	++s.indexed;
	if (BuildTreeIndex(tree.index, reader, root)) {
		tree.state = TreeIndexes::Kept::Live;
		return true;
	}
	tree.state = TreeIndexes::Kept::Refused;
	++s.tooBig;
	return false;
}

// The live index that holds `under` and where in it, or null; the
// first-person model's is made here when `under` is its root.
template <class Reader>
TreeIndexes::Tree* IndexFor(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 under, UInt32& at) {
	if (!InTreeScope(s, thread) || !reader.Readable(under)) {
		return nullptr;
	}
	for (TreeIndexes::Tree& tree : s.trees) {
		if (tree.state != TreeIndexes::Kept::Live) {
			continue;
		}
		at = tree.root == under ? 0 : IndexOfObject(tree.index, under);
		if (at != TreeIndex::kNone) {
			return at != 0 && tree.index.cut ? nullptr : &tree;
		}
	}
	TreeIndexes::Tree& firstPerson = s.trees[TreeIndexes::kFirstPerson];
	if (firstPerson.state == TreeIndexes::Kept::None && under == reader.FirstPersonRoot() &&
	    IndexTree(s, firstPerson, reader, under)) {
		at = 0;
		return &firstPerson;
	}
	return nullptr;
}

// One lookup: `lookup(index, at)` reads the index from `at` and answers
// whether every object it hands out stands as indexed.
template <class Reader, class Lookup>
bool Answer(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 under, Lookup&& lookup) {
	UInt32 at = 0;
	TreeIndexes::Tree* const tree = IndexFor(s, reader, thread, under, at);
	if (tree == nullptr) {
		return false;
	}
	if (lookup(tree->index, at)) {
		++s.answered;
		return true;
	}
	tree->state = TreeIndexes::Kept::None;
	++tree->drops;
	++s.dropped;
	return false;
}

}  // namespace tree_index_detail

// The tree under `root` given the named index for the open scope; nothing
// outside a scope, or for the root that already has it.
template <class Reader>
void NameTreeForScope(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 root) {
	TreeIndexes::Tree& named = s.trees[TreeIndexes::kNamed];
	if (!InTreeScope(s, thread) || !reader.Readable(root) ||
	    (named.state != TreeIndexes::Kept::None && named.root == root)) {
		return;
	}
	tree_index_detail::IndexTree(s, named, reader, root);
}

// The indexes dropped inside a scope, for a change the caller itself makes to
// a tree: the first-person model's is read again at its next lookup, the
// named tree's when it is named again.
inline void ForgetTrees(TreeIndexes& s, UInt32 thread) {
	if (!InTreeScope(s, thread)) {
		return;
	}
	for (TreeIndexes::Tree& tree : s.trees) {
		tree.state = TreeIndexes::Kept::None;
	}
}

// FindNamed's answer from the index: the object's address, 0 for a name not
// there. False: the index has no say.
template <class Reader>
bool IndexedFindNamed(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 under, const ListEntry& wanted,
                      UInt32& found) {
	return tree_index_detail::Answer(s, reader, thread, under, [&](const TreeIndex& tree, UInt32 at) {
		const UInt32 index = FirstNamed(tree, at, wanted);
		if (index != TreeIndex::kNone && !StillAsIndexed(tree, reader, index)) {
			return false;
		}
		found = index != TreeIndex::kNone ? tree.entries[index].object : 0;
		return true;
	});
}

// FindNamedInto's: an address for each wanted name, 0 for one not there.
template <class Reader>
bool IndexedFindEach(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 under, const ListEntry* wanted,
                     UInt32 count, UInt32* out, UInt32& found) {
	if (count > TreeIndexes::kMostNames) {
		return false;
	}
	return tree_index_detail::Answer(s, reader, thread, under, [&](const TreeIndex& tree, UInt32 at) {
		UInt32 indexes[TreeIndexes::kMostNames];
		const UInt32 got = FindEachNamed(tree, at, wanted, count, indexes);
		for (UInt32 i = 0; i < count; ++i) {
			if (indexes[i] != TreeIndex::kNone && !StillAsIndexed(tree, reader, indexes[i])) {
				return false;
			}
		}
		for (UInt32 i = 0; i < count; ++i) {
			out[i] = indexes[i] != TreeIndex::kNone ? tree.entries[indexes[i]].object : 0;
		}
		found = got;
		return true;
	});
}

// CollectContaining's: the addresses, in walk order.
template <class Reader>
bool IndexedCollect(TreeIndexes& s, Reader& reader, UInt32 thread, UInt32 under, const char* part, UInt32* out,
                    UInt32 capacity, UInt32& found) {
	if (capacity > TreeIndexes::kMostCollected) {
		return false;
	}
	return tree_index_detail::Answer(s, reader, thread, under, [&](const TreeIndex& tree, UInt32 at) {
		UInt32 indexes[TreeIndexes::kMostCollected];
		const UInt32 got = CollectContainingIndexed(tree, at, part, indexes, capacity);
		for (UInt32 i = 0; i < got; ++i) {
			if (!StillAsIndexed(tree, reader, indexes[i])) {
				return false;
			}
		}
		for (UInt32 i = 0; i < got; ++i) {
			out[i] = tree.entries[indexes[i]].object;
		}
		found = got;
		return true;
	});
}

}  // namespace obvr::game
