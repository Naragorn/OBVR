#pragma once

// A model tree read once and asked many times. The hands' and the body's
// code looks nodes up by name - a bone, the weapon's node, a hand's fingers -
// and each lookup walked the tree from its root: thirty to forty walks of the
// first-person model and the body a frame (docs/performance-spec.md, "the
// model trees walked by name"). Inside one of OBVR's callbacks the engine
// does not run, so the tree is the same for every lookup of that callback:
// it is walked once into this index - every object the walks would visit, in
// their order, with its parent, its name and whether it is a node - and the
// lookups read the index.
//
// The index is good for one callback and never kept past it (game/
// NodeTreeIndex.h, the scope). Inside it a call of OBVR's own into the engine
// can still change the tree, so an object the index hands out is checked
// first (StillAsIndexed): reached from the root through the children there
// are now, under the name it had. One that fails has the caller index the
// tree again - a pointer into a tree that changed is never handed out. What
// the check cannot see is an object that came new since the index was made:
// it is found from the next callback on.
//
// The walks' own rules are kept: an object that does not read as one is
// skipped, a walk goes down only through nodes and no deeper than 32 levels,
// the first match in walk order wins. Pure - the tree is read through a
// reader the caller brings, node_tree_index_test walks made-up trees with it:
//   bool Readable(UInt32 object)
//   const char* Name(UInt32 object, UInt32& length)   "" and 0 for none
//   bool IsNode(UInt32 object)
//   const UInt32* Children(UInt32 node, UInt32& count)

#include "core/Types.h"
#include "game/NodeNameList.h"

namespace obvr::game {

struct TreeIndex {
	static constexpr UInt32 kMostObjects = 1024;
	static constexpr UInt32 kNameBytes = 20 * 1024;
	static constexpr UInt32 kMostDepth = 32;  // the walks' kMaxFindDepth
	static constexpr UInt32 kNone = 0xFFFFFFFFu;
	static constexpr UInt16 kNoParent = 0xFFFF;

	struct Entry {
		UInt32 object = 0;
		UInt16 parent = kNoParent;  // its index
		UInt16 end = 0;             // one past the last object under it
		UInt16 name = 0;            // where its name begins in names
		UInt8 length = 0;
		bool node = false;
	};

	Entry entries[kMostObjects];
	char names[kNameBytes];
	UInt32 count = 0;
	UInt32 nameBytes = 0;
	// Every object a walk from the root visits is in it. False for a tree too
	// big for it (or no tree): the walks are left to answer.
	bool whole = false;
	// A node at the depth limit had children the index left out, as a walk from
	// the root does - but a walk begun further down would reach them, so only
	// lookups from the root may read this index.
	bool cut = false;

	const char* NameAt(UInt32 index) const { return names + entries[index].name; }
};

namespace tree_index_detail {

template <class Reader>
void IndexUnder(TreeIndex& tree, Reader& reader, UInt32 object, UInt16 parent, UInt32 depth) {
	if (!tree.whole || !reader.Readable(object)) {
		return;
	}
	UInt32 length = 0;
	const char* const name = reader.Name(object, length);
	if (tree.count >= TreeIndex::kMostObjects || length > 255 ||
	    tree.nameBytes + length + 1 > TreeIndex::kNameBytes) {
		tree.whole = false;
		return;
	}
	const UInt32 at = tree.count++;
	TreeIndex::Entry& entry = tree.entries[at];
	entry.object = object;
	entry.parent = parent;
	entry.name = static_cast<UInt16>(tree.nameBytes);
	entry.length = static_cast<UInt8>(length);
	for (UInt32 i = 0; i < length; ++i) {
		tree.names[tree.nameBytes++] = name[i];
	}
	tree.names[tree.nameBytes++] = '\0';
	entry.node = reader.IsNode(object);
	if (entry.node) {
		UInt32 count = 0;
		const UInt32* const children = reader.Children(object, count);
		if (depth >= TreeIndex::kMostDepth) {
			tree.cut = tree.cut || count > 0;
		} else {
			for (UInt32 i = 0; i < count; ++i) {
				IndexUnder(tree, reader, children[i], static_cast<UInt16>(at), depth + 1);
			}
		}
	}
	tree.entries[at].end = static_cast<UInt16>(tree.count);
}

}  // namespace tree_index_detail

// The tree under `root` walked into the index; false (and `whole` false) when
// the root does not read as an object or the tree does not fit.
template <class Reader>
bool BuildTreeIndex(TreeIndex& tree, Reader& reader, UInt32 root) {
	tree.count = 0;
	tree.nameBytes = 0;
	tree.whole = true;
	tree.cut = false;
	tree_index_detail::IndexUnder(tree, reader, root, TreeIndex::kNoParent, 0);
	tree.whole = tree.whole && tree.count > 0;
	return tree.whole;
}

// Where an object is in the index, or kNone.
inline UInt32 IndexOfObject(const TreeIndex& tree, UInt32 object) {
	for (UInt32 i = 0; i < tree.count; ++i) {
		if (tree.entries[i].object == object) {
			return i;
		}
	}
	return TreeIndex::kNone;
}

// The first object at or under `under` (an index) carrying the wanted name,
// in walk order, or kNone - FindNamed's walk.
inline UInt32 FirstNamed(const TreeIndex& tree, UInt32 under, const ListEntry& wanted) {
	if (under >= tree.count) {
		return TreeIndex::kNone;
	}
	const UInt32 end = tree.entries[under].end;
	for (UInt32 i = under; i < end; ++i) {
		if (NameIsEntry(tree.NameAt(i), tree.entries[i].length, wanted)) {
			return i;
		}
	}
	return TreeIndex::kNone;
}

// For each of `count` wanted names the first object at or under `under`
// carrying it, kNone for a name not there; an object answers one name only,
// the first still open that it carries - FindNamedInto's walk. Answers how
// many were found.
inline UInt32 FindEachNamed(const TreeIndex& tree, UInt32 under, const ListEntry* wanted, UInt32 count, UInt32* out) {
	for (UInt32 i = 0; i < count; ++i) {
		out[i] = TreeIndex::kNone;
	}
	if (under >= tree.count) {
		return 0;
	}
	UInt32 found = 0;
	const UInt32 end = tree.entries[under].end;
	for (UInt32 at = under; at < end && found < count; ++at) {
		const char* const name = tree.NameAt(at);
		const UInt32 length = tree.entries[at].length;
		for (UInt32 i = 0; i < count; ++i) {
			if (out[i] == TreeIndex::kNone && NameIsEntry(name, length, wanted[i])) {
				out[i] = at;
				++found;
				break;
			}
		}
	}
	return found;
}

// The objects under `under` (itself left out) whose names contain `part`,
// case aside, in walk order, at most `capacity` - CollectContaining's walk.
inline UInt32 CollectContainingIndexed(const TreeIndex& tree, UInt32 under, const char* part, UInt32* out,
                                       UInt32 capacity) {
	if (under >= tree.count) {
		return 0;
	}
	UInt32 found = 0;
	const UInt32 end = tree.entries[under].end;
	for (UInt32 at = under + 1; at < end && found < capacity; ++at) {
		if (NameHoldsPart(tree.NameAt(at), part)) {
			out[found++] = at;
		}
	}
	return found;
}

// Whether the object at `index` hangs in the tree now as it was indexed: it
// reads as an object of the same kind under the same name, and each object
// from it up to the root is still among its parent's children, the parent
// still a node. Only then is its pointer handed out.
template <class Reader>
bool StillAsIndexed(const TreeIndex& tree, Reader& reader, UInt32 index) {
	if (index >= tree.count) {
		return false;
	}
	const TreeIndex::Entry& entry = tree.entries[index];
	if (!reader.Readable(entry.object) || reader.IsNode(entry.object) != entry.node) {
		return false;
	}
	UInt32 length = 0;
	const char* const name = reader.Name(entry.object, length);
	if (length != entry.length) {
		return false;
	}
	const char* const indexed = tree.NameAt(index);
	for (UInt32 i = 0; i < length; ++i) {
		if (name[i] != indexed[i]) {
			return false;
		}
	}
	for (UInt32 at = index; tree.entries[at].parent != TreeIndex::kNoParent; at = tree.entries[at].parent) {
		const UInt32 parent = tree.entries[tree.entries[at].parent].object;
		if (!reader.IsNode(parent)) {
			return false;
		}
		UInt32 count = 0;
		const UInt32* const children = reader.Children(parent, count);
		bool listed = false;
		for (UInt32 i = 0; i < count && !listed; ++i) {
			listed = children[i] == tree.entries[at].object;
		}
		if (!listed) {
			return false;
		}
	}
	return true;
}

}  // namespace obvr::game
