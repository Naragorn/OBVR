// Checks game/NodeTreeIndexLogic.h: a model tree walked once into an index,
// the lookups answered from it as the walks answer them, and the check that
// an object handed out still hangs in the tree as it was indexed.

#include <cstdio>
#include <map>
#include <string>
#include <vector>

#include "game/NodeTreeIndexLogic.h"
#include "game/NodeTreeIndexScopeLogic.h"

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %-5s %s\n", condition ? "ok" : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

using obvr::game::BuildTreeIndex;
using obvr::game::CollectContainingIndexed;
using obvr::game::FindEachNamed;
using obvr::game::FirstNamed;
using obvr::game::IndexOfObject;
using obvr::game::ListEntry;
using obvr::game::MeasureEntry;
using obvr::game::NameHoldsPart;
using obvr::game::NameInList;
using obvr::game::StillAsIndexed;
using obvr::game::TreeIndex;

constexpr UInt32 kNone = TreeIndex::kNone;

// A made-up tree: objects by address, each with a name, whether it is a node
// and its children (0 is a hole in the array, as the engine's have).
struct FakeObject {
	std::string name;
	bool node = true;
	std::vector<UInt32> children;
	bool readable = true;
};

struct FakeTree {
	std::map<UInt32, FakeObject> objects;
	UInt32 firstPersonRoot = 0;

	UInt32 FirstPersonRoot() const { return firstPersonRoot; }

	UInt32 Add(UInt32 address, const char* name, bool node, UInt32 parent = 0) {
		objects[address].name = name;
		objects[address].node = node;
		if (parent != 0) {
			objects[parent].children.push_back(address);
		}
		return address;
	}

	bool Readable(UInt32 object) const {
		const auto found = objects.find(object);
		return found != objects.end() && found->second.readable;
	}
	const char* Name(UInt32 object, UInt32& length) const {
		const FakeObject& o = objects.at(object);
		length = static_cast<UInt32>(o.name.size());
		return o.name.c_str();
	}
	bool IsNode(UInt32 object) const { return objects.at(object).node; }
	const UInt32* Children(UInt32 object, UInt32& count) const {
		const FakeObject& o = objects.at(object);
		count = static_cast<UInt32>(o.children.size());
		return o.children.data();
	}
};

// The walks as game/FirstPersonHide.cpp has them, over the made-up tree.
UInt32 WalkFindNamed(const FakeTree& tree, UInt32 object, const char* name, UInt32 depth) {
	if (!tree.Readable(object)) {
		return 0;
	}
	UInt32 length = 0;
	if (NameInList(tree.Name(object, length), name)) {
		return object;
	}
	if (depth >= 32 || !tree.IsNode(object)) {
		return 0;
	}
	UInt32 count = 0;
	const UInt32* const children = tree.Children(object, count);
	for (UInt32 i = 0; i < count; ++i) {
		const UInt32 found = WalkFindNamed(tree, children[i], name, depth + 1);
		if (found != 0) {
			return found;
		}
	}
	return 0;
}

void WalkFindInto(const FakeTree& tree, UInt32 object, const char* const* names, UInt32 count, UInt32* out,
                  UInt32& found, UInt32 depth) {
	if (!tree.Readable(object) || found >= count) {
		return;
	}
	UInt32 length = 0;
	const char* const name = tree.Name(object, length);
	for (UInt32 i = 0; i < count; ++i) {
		if (out[i] == 0 && NameInList(name, names[i])) {
			out[i] = object;
			++found;
			break;
		}
	}
	if (depth >= 32 || !tree.IsNode(object)) {
		return;
	}
	UInt32 children = 0;
	const UInt32* const list = tree.Children(object, children);
	for (UInt32 i = 0; i < children && found < count; ++i) {
		WalkFindInto(tree, list[i], names, count, out, found, depth + 1);
	}
}

void WalkCollect(const FakeTree& tree, UInt32 object, const char* part, std::vector<UInt32>& out, UInt32 capacity,
                 UInt32 depth) {
	if (depth >= 32 || out.size() >= capacity || !tree.IsNode(object)) {
		return;
	}
	UInt32 count = 0;
	const UInt32* const children = tree.Children(object, count);
	for (UInt32 i = 0; i < count && out.size() < capacity; ++i) {
		if (!tree.Readable(children[i])) {
			continue;
		}
		UInt32 length = 0;
		if (NameHoldsPart(tree.Name(children[i], length), part)) {
			out.push_back(children[i]);
		}
		WalkCollect(tree, children[i], part, out, capacity, depth + 1);
	}
}

// A small first-person model: the root, a skeleton with two arms, a worn
// glove with two shapes, a hole and an object that does not read.
FakeTree SmallModel() {
	FakeTree t;
	t.Add(0x100, "Player1stPerson", true);
	t.Add(0x110, "Bip01", true, 0x100);
	t.Add(0x120, "Bip01 R Forearm", true, 0x110);
	t.Add(0x130, "Bip01 R Hand", true, 0x120);
	t.Add(0x140, "Bip01 R Finger0", true, 0x130);
	t.Add(0x150, "Bip01 R Finger1", true, 0x130);
	t.Add(0x160, "Weapon", true, 0x130);
	t.objects[0x110].children.push_back(0);  // a hole
	t.Add(0x170, "Bip01 L Forearm", true, 0x110);
	t.Add(0x180, "Bip01 L Hand", true, 0x170);
	t.Add(0x190, "Bip01 L Finger0", true, 0x180);
	t.Add(0x200, "Hand  (000661C2)", true, 0x100);
	t.Add(0x210, "Hand:0", false, 0x200);
	t.Add(0x220, "hand:1", false, 0x200);
	t.Add(0x230, "Broken", true, 0x100);
	t.objects[0x230].readable = false;
	t.Add(0x240, "Weapon", true, 0x100);  // a second node of the name, later in the walk
	return t;
}

void TestBuild() {
	std::printf("a tree walked into the index\n");
	FakeTree t = SmallModel();
	TreeIndex index;
	Check(BuildTreeIndex(index, t, 0x100) && index.whole && !index.cut, "a small tree: indexed whole, nothing cut");
	Check(index.count == 14, "every object that reads as one, the hole and the unreadable one left out");
	static const UInt32 kOrder[] = {0x100, 0x110, 0x120, 0x130, 0x140, 0x150, 0x160,
	                                0x170, 0x180, 0x190, 0x200, 0x210, 0x220, 0x240};
	bool order = true;
	for (UInt32 i = 0; i < 14; ++i) {
		order = order && index.entries[i].object == kOrder[i];
	}
	Check(order, "in the walk's order: an object, then all under it, then the next");
	Check(index.entries[0].parent == TreeIndex::kNoParent && index.entries[0].end == 14, "the root: no parent, all under it");
	Check(index.entries[3].parent == 2 && index.entries[3].end == 7, "the right hand: under the forearm, three under it");
	Check(index.entries[6].end == 7 && index.entries[11].end == 12, "an object with nothing under it ends at the next");
	Check(std::string(index.NameAt(3)) == "Bip01 R Hand" && index.entries[3].length == 12, "its name kept, with its length");
	Check(index.entries[10].node && !index.entries[11].node, "nodes and shapes told apart");
	Check(IndexOfObject(index, 0x180) == 8 && IndexOfObject(index, 0x230) == kNone && IndexOfObject(index, 0x999) == kNone,
	      "an object's place, none for one left out or unknown");

	// a shape's "children" are its own fields: never read
	FakeTree shape;
	shape.Add(0x100, "Root", true);
	shape.Add(0x110, "Shape", false, 0x100);
	shape.Add(0x120, "Under a shape", true, 0x110);
	Check(BuildTreeIndex(index, shape, 0x100) && index.count == 2, "nothing under a shape is indexed");

	Check(!BuildTreeIndex(index, t, 0x230) && !index.whole && index.count == 0, "a root that does not read: no index");
	Check(!BuildTreeIndex(index, t, 0x999) && !index.whole, "nor for a root that is no object");
}

void TestLimits() {
	std::printf("the index's limits\n");
	TreeIndex index;
	// a chain: 0x1000 at depth 0, each the only child of the one before
	FakeTree chain;
	chain.Add(0x1000, "d0", true);
	for (UInt32 depth = 1; depth <= 40; ++depth) {
		chain.Add(0x1000 + depth, ("d" + std::to_string(depth)).c_str(), true, 0x1000 + depth - 1);
	}
	Check(BuildTreeIndex(index, chain, 0x1000) && index.count == 33 && index.cut,
	      "40 levels deep: the root and 32 levels under it, and the index says it was cut");
	Check(WalkFindNamed(chain, 0x1000, "d32", 0) == 0x1020 && WalkFindNamed(chain, 0x1000, "d33", 0) == 0,
	      "as the walk from the root goes: level 32 found, level 33 not");
	Check(BuildTreeIndex(index, chain, 0x1000 + 8) && index.count == 33 && !index.cut,
	      "exactly 32 levels under the root with nothing below: not cut");
	FakeTree leaf;
	leaf.Add(0x1000, "d0", true);
	for (UInt32 depth = 1; depth <= 32; ++depth) {
		leaf.Add(0x1000 + depth, "d", depth < 32, 0x1000 + depth - 1);
	}
	Check(BuildTreeIndex(index, leaf, 0x1000) && !index.cut, "a shape at the limit: nothing cut");

	FakeTree wide;
	wide.Add(0x10000, "Root", true);
	for (UInt32 i = 1; i < TreeIndex::kMostObjects; ++i) {
		wide.Add(0x10000 + i, "x", false, 0x10000);
	}
	Check(BuildTreeIndex(index, wide, 0x10000) && index.count == TreeIndex::kMostObjects, "as many objects as it holds: whole");
	wide.Add(0x20000, "one more", false, 0x10000);
	Check(!BuildTreeIndex(index, wide, 0x10000) && !index.whole, "one more: not whole, the walks answer");

	FakeTree wordy;
	wordy.Add(0x10000, "Root", true);
	const std::string longName(60, 'n');
	for (UInt32 i = 1; i <= TreeIndex::kNameBytes / 61 + 1; ++i) {
		wordy.Add(0x10000 + i, longName.c_str(), false, 0x10000);
	}
	Check(!BuildTreeIndex(index, wordy, 0x10000) && !index.whole, "more name text than it holds: not whole");
	FakeTree endless;
	endless.Add(0x10000, std::string(300, 'n').c_str(), true);
	Check(!BuildTreeIndex(index, endless, 0x10000), "a name longer than a length byte: not whole");
}

void TestLookups() {
	std::printf("the lookups\n");
	FakeTree t = SmallModel();
	TreeIndex index;
	BuildTreeIndex(index, t, 0x100);
	Check(FirstNamed(index, 0, MeasureEntry("Bip01 L Hand")) == 8, "a bone by its name");
	Check(FirstNamed(index, 0, MeasureEntry("weapon")) == 6, "two of a name: the first in the walk's order");
	Check(FirstNamed(index, 0, MeasureEntry("Player1stPerson")) == 0, "the root itself counts");
	Check(FirstNamed(index, 0, MeasureEntry("Hand")) == 11, "a part number aside (\"Hand:0\"), the worn item's node not taken for it");
	Check(FirstNamed(index, 0, MeasureEntry("Torch")) == kNone, "a name not there");
	Check(FirstNamed(index, 7, MeasureEntry("Bip01 R Hand")) == kNone && FirstNamed(index, 7, MeasureEntry("Bip01 L Hand")) == 8,
	      "from an object down: only what is under it");
	Check(FirstNamed(index, 6, MeasureEntry("Weapon")) == 6 && FirstNamed(index, 99, MeasureEntry("Weapon")) == kNone,
	      "an object with nothing under it answers for itself; no such place answers nothing");
	Check(FirstNamed(index, 0, MeasureEntry("Torch, Weapon")) == 6, "a list of names as NameInList reads it");

	const ListEntry each[4] = {MeasureEntry("Bip01 L Hand"), MeasureEntry("Quiver"), MeasureEntry("Weapon"),
	                           MeasureEntry("Weapon")};
	UInt32 out[4] = {};
	Check(FindEachNamed(index, 0, each, 4, out) == 3, "four names, one not there: three found");
	Check(out[0] == 8 && out[1] == kNone && out[2] == 6 && out[3] == 13,
	      "a name asked twice: the first object to the first, the next object to the second");
	Check(FindEachNamed(index, 7, each, 4, out) == 1 && out[0] == 8 && out[2] == kNone, "from an object down");
	Check(FindEachNamed(index, 99, each, 4, out) == 0 && out[0] == kNone, "no such place: nothing");
	Check(FindEachNamed(index, 0, each, 0, out) == 0, "no names: nothing");

	UInt32 got[8] = {};
	Check(CollectContainingIndexed(index, 0, "finger", got, 8) == 3 && got[0] == 4 && got[1] == 5 && got[2] == 9,
	      "every object whose name holds the part, in the walk's order");
	Check(CollectContainingIndexed(index, 3, "Finger", got, 8) == 2, "under one hand: its own");
	Check(CollectContainingIndexed(index, 3, "Hand", got, 8) == 0, "the object asked under is not among them");
	Check(CollectContainingIndexed(index, 0, "Finger", got, 2) == 2 && got[1] == 5, "no more than fit");
	Check(CollectContainingIndexed(index, 99, "Finger", got, 8) == 0, "no such place: none");
}

void TestStillAsIndexed() {
	std::printf("an object handed out only as it was indexed\n");
	FakeTree t = SmallModel();
	TreeIndex index;
	BuildTreeIndex(index, t, 0x100);
	Check(StillAsIndexed(index, t, 4) && StillAsIndexed(index, t, 0) && StillAsIndexed(index, t, 13), "a tree unchanged: every object stands");
	Check(!StillAsIndexed(index, t, 99), "no such place: not handed out");

	FakeTree gone = t;
	gone.objects[0x130].children.erase(gone.objects[0x130].children.begin());  // the first finger taken off the hand
	Check(!StillAsIndexed(index, gone, 4), "taken off its parent: no");
	Check(StillAsIndexed(index, gone, 5), "its neighbour still stands");

	FakeTree armGone = t;
	armGone.objects[0x110].children.erase(armGone.objects[0x110].children.begin());  // the right arm off the skeleton
	Check(!StillAsIndexed(index, armGone, 4) && !StillAsIndexed(index, armGone, 3), "an object above it taken off: no");
	Check(StillAsIndexed(index, armGone, 9), "the other arm still stands");

	FakeTree renamed = t;
	renamed.objects[0x140].name = "Bip01 R Finger9";
	Check(!StillAsIndexed(index, renamed, 4), "another name of the same length at its address: no");
	renamed.objects[0x140].name = "Bip01 R Finger";
	Check(!StillAsIndexed(index, renamed, 4), "a shorter name: no");
	FakeTree copied = t;
	copied.objects[0x140].name = std::string("Bip01 R Finger0");  // the same text in other memory
	Check(StillAsIndexed(index, copied, 4), "the same name read from elsewhere: yes");

	FakeTree shape = t;
	shape.objects[0x140].node = false;
	Check(!StillAsIndexed(index, shape, 4), "an object of another kind at its address: no");
	FakeTree parentShape = t;
	parentShape.objects[0x130].node = false;
	Check(!StillAsIndexed(index, parentShape, 4), "its parent no node any more: no");
	FakeTree unreadable = t;
	unreadable.objects[0x140].readable = false;
	Check(!StillAsIndexed(index, unreadable, 4), "it does not read as an object: no");

	FakeTree moved = t;
	moved.objects[0x130].children.erase(moved.objects[0x130].children.begin());
	moved.objects[0x180].children.push_back(0x140);  // the finger now under the other hand
	Check(!StillAsIndexed(index, moved, 4), "moved under another parent: no (the index has it elsewhere)");
}

// Every lookup of the index against the walk it stands for, over trees made
// by a counter: names drawn from a few, so that names repeat and are missing.
void TestAgainstTheWalks() {
	std::printf("the index against the walks\n");
	static const char* const kNames[] = {"Bip01",  "Bip01 R Hand", "Bip01 L Hand", "Weapon", "Hand:0", "hand:1",
	                                     "Finger1", "bip01 r finger1", "Arms",     "",       "Torch",  "Quiver"};
	static const char* const kAsked[] = {"Bip01", "Bip01 R Hand", "bip01 l hand", "Weapon", "Hand", "Torch",
	                                     "Quiver", "Finger1",      "Arms, Hand",   "Nothing", "",    "Bip01 R Finger1"};
	static const char* const kParts[] = {"Finger", "hand", "Bip", "Arms", "zz"};
	UInt32 seed = 12345;
	const auto next = [&seed]() {
		seed = seed * 1664525u + 1013904223u;
		return seed >> 8;
	};
	UInt32 differing = 0;
	UInt32 found = 0;
	UInt32 unreadableRoots = 0;
	for (UInt32 round = 0; round < 300; ++round) {
		FakeTree t;
		const UInt32 objects = 2 + next() % 60;
		t.Add(0x1000, kNames[next() % 12], true);
		for (UInt32 i = 1; i < objects; ++i) {
			const UInt32 parent = 0x1000 + next() % i;
			t.Add(0x1000 + i, kNames[next() % 12], next() % 4 != 0, parent);
			if (next() % 10 == 0) {
				t.objects[parent].children.push_back(0);
			}
			if (next() % 25 == 0) {
				t.objects[0x1000 + i].readable = false;
			}
		}
		TreeIndex index;
		const UInt32 root = 0x1000;
		if (!BuildTreeIndex(index, t, root)) {
			++unreadableRoots;
			continue;
		}
		// from the root and from an object picked in the index
		const UInt32 unders[2] = {0, next() % index.count};
		for (const UInt32 under : unders) {
			const UInt32 from = index.entries[under].object;
			for (const char* asked : kAsked) {
				const UInt32 walked = WalkFindNamed(t, from, asked, 0);
				const UInt32 at = FirstNamed(index, under, MeasureEntry(asked));
				differing += (at == kNone ? 0u : index.entries[at].object) != walked ? 1 : 0;
				found += walked != 0 ? 1 : 0;
			}
			UInt32 walkedEach[12] = {};
			UInt32 walkedFound = 0;
			WalkFindInto(t, from, kAsked, 12, walkedEach, walkedFound, 0);
			ListEntry wanted[12];
			for (UInt32 i = 0; i < 12; ++i) {
				wanted[i] = MeasureEntry(kAsked[i]);
			}
			UInt32 each[12] = {};
			differing += FindEachNamed(index, under, wanted, 12, each) != walkedFound ? 1 : 0;
			for (UInt32 i = 0; i < 12; ++i) {
				differing += (each[i] == kNone ? 0u : index.entries[each[i]].object) != walkedEach[i] ? 1 : 0;
			}
			for (const char* part : kParts) {
				for (const UInt32 capacity : {3u, 64u}) {
					std::vector<UInt32> walked;
					WalkCollect(t, from, part, walked, capacity, 0);
					UInt32 got[64] = {};
					const UInt32 count = CollectContainingIndexed(index, under, part, got, capacity);
					differing += count != walked.size() ? 1 : 0;
					for (UInt32 i = 0; i < count && i < walked.size(); ++i) {
						differing += index.entries[got[i]].object != walked[i] ? 1 : 0;
					}
				}
			}
			for (UInt32 i = 0; i < index.count; ++i) {
				differing += StillAsIndexed(index, t, i) ? 0 : 1;
			}
		}
	}
	Check(differing == 0, "300 trees, from the root and from an object in each: every lookup as its walk answers");
	Check(found > 1000, "and the walks found names as well as missed them");
	Check(unreadableRoots == 0, "every tree was indexed");
}

using obvr::game::CloseTreeScope;
using obvr::game::ForgetTrees;
using obvr::game::IndexedCollect;
using obvr::game::IndexedFindEach;
using obvr::game::IndexedFindNamed;
using obvr::game::NameTreeForScope;
using obvr::game::OpenTreeScope;
using obvr::game::TreeIndexes;

constexpr UInt32 kThread = 7;
constexpr UInt32 kOtherThread = 8;

// The small model as the first-person model, and a body beside it.
FakeTree ModelAndBody() {
	FakeTree t = SmallModel();
	t.firstPersonRoot = 0x100;
	t.Add(0x500, "Body", true);
	t.Add(0x510, "Bip01", true, 0x500);
	t.Add(0x520, "Bip01 Head", true, 0x510);
	t.Add(0x530, "SideWeapon", true, 0x510);
	t.Add(0x900, "Elsewhere", true);
	return t;
}

void TestScopes() {
	std::printf("an index only inside a scope, on its thread\n");
	FakeTree t = ModelAndBody();
	static TreeIndexes s;
	s = TreeIndexes{};
	UInt32 found = 99;
	Check(!IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Bip01 L Hand"), found) && s.indexed == 0,
	      "no scope: the index has no say, nothing is indexed");
	Check(OpenTreeScope(s, kThread), "a scope opened: it counts");
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Bip01 L Hand"), found) && found == 0x180 && s.indexed == 1,
	      "the first lookup from the first-person root: the tree indexed, the bone answered");
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && found == 0x160 && s.indexed == 1 &&
	          s.answered == 2,
	      "the next: answered from the same index");
	found = 99;
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Torch"), found) && found == 0, "a name not there: answered, none");
	Check(IndexedFindNamed(s, t, kThread, 0x170, MeasureEntry("Bip01 L Hand"), found) && found == 0x180,
	      "from an object of the indexed tree down");
	Check(!IndexedFindNamed(s, t, kThread, 0x900, MeasureEntry("Elsewhere"), found), "from an object of no indexed tree: no say");
	Check(!IndexedFindNamed(s, t, kThread, 0x999, MeasureEntry("Weapon"), found), "from what is no object: no say");
	Check(!IndexedFindNamed(s, t, kOtherThread, 0x100, MeasureEntry("Weapon"), found), "another thread: no say");
	Check(!OpenTreeScope(s, kOtherThread) && s.scopes == 1, "a scope opened on another thread meanwhile does not count");
	Check(!CloseTreeScope(s, false) && s.scopes == 1, "and closing it ends nothing");
	Check(OpenTreeScope(s, kThread) && s.scopes == 2, "a scope inside the scope counts");
	Check(!CloseTreeScope(s, true) && IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && s.indexed == 1,
	      "closed, the outer one still open: the index stays");
	Check(CloseTreeScope(s, true) && s.callbacks == 1 && s.scopes == 0, "the last one closed: a callback counted");
	Check(!IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found), "and no say after it");
	Check(!CloseTreeScope(s, true) && s.scopes == 0, "a close too many ends nothing");

	// between two scopes the engine ran: the next scope reads the tree afresh
	t.objects[0x160].name = "Torch";
	OpenTreeScope(s, kThread);
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && found == 0x240 && s.indexed == 2,
	      "a tree changed between two scopes: the next scope's index has the change");
	CloseTreeScope(s, true);

	OpenTreeScope(s, kOtherThread);
	Check(IndexedFindNamed(s, t, kOtherThread, 0x100, MeasureEntry("Torch"), found) && found == 0x160,
	      "a first scope on another thread is that thread's");
	CloseTreeScope(s, true);
}

void TestScopeLookups() {
	std::printf("the lookups through a scope\n");
	FakeTree t = ModelAndBody();
	static TreeIndexes s;
	s = TreeIndexes{};
	OpenTreeScope(s, kThread);
	const ListEntry each[3] = {MeasureEntry("Bip01 L Hand"), MeasureEntry("Quiver"), MeasureEntry("Weapon")};
	UInt32 out[3] = {9, 9, 9};
	UInt32 found = 0;
	Check(IndexedFindEach(s, t, kThread, 0x100, each, 3, out, found) && found == 2 && out[0] == 0x180 && out[1] == 0 &&
	          out[2] == 0x160,
	      "several names: each one's object, none for a name not there");
	Check(IndexedFindEach(s, t, kThread, 0x170, each, 3, out, found) && found == 1 && out[2] == 0, "from an object down");
	std::vector<ListEntry> many(TreeIndexes::kMostNames + 1, MeasureEntry("Weapon"));
	std::vector<UInt32> manyOut(many.size());
	Check(!IndexedFindEach(s, t, kThread, 0x100, many.data(), static_cast<UInt32>(many.size()), manyOut.data(), found),
	      "more names than a lookup holds: no say");
	UInt32 got[TreeIndexes::kMostCollected + 1] = {};
	Check(IndexedCollect(s, t, kThread, 0x100, "Finger", got, 8, found) && found == 3 && got[0] == 0x140 && got[2] == 0x190,
	      "by a part of the name: the objects in the walk's order");
	Check(IndexedCollect(s, t, kThread, 0x130, "Finger", got, 1, found) && found == 1 && got[0] == 0x140,
	      "under one hand, no more than fit");
	Check(!IndexedCollect(s, t, kThread, 0x100, "Finger", got, TreeIndexes::kMostCollected + 1, found),
	      "more asked than a lookup holds: no say");

	// the body: not indexed until it is named
	Check(!IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("Bip01 Head"), found), "a tree not named: no say");
	NameTreeForScope(s, t, kThread, 0x500);
	Check(s.indexed == 2 && IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("Bip01 Head"), found) && found == 0x520,
	      "named: indexed, and answered");
	NameTreeForScope(s, t, kThread, 0x500);
	Check(s.indexed == 2, "named again: not read again");
	NameTreeForScope(s, t, kThread, 0x999);
	NameTreeForScope(s, t, kOtherThread, 0x900);
	Check(s.indexed == 2, "what is no object, or another thread's call: nothing");
	NameTreeForScope(s, t, kThread, 0x900);
	Check(s.indexed == 3 && IndexedFindNamed(s, t, kThread, 0x900, MeasureEntry("Elsewhere"), found) && found == 0x900 &&
	          !IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("Bip01 Head"), found),
	      "another tree named: it has the index now, the first one no more");
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && found == 0x160,
	      "the first-person model's index beside it");

	// the caller changes a tree itself
	ForgetTrees(s, kOtherThread);
	Check(IndexedFindNamed(s, t, kThread, 0x900, MeasureEntry("Elsewhere"), found) && s.indexed == 3, "forgotten from another thread: nothing forgotten");
	t.Add(0x250, "Arrow", true, 0x130);
	ForgetTrees(s, kThread);
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Arrow"), found) && found == 0x250 && s.indexed == 4,
	      "forgotten: the first-person model read again at its next lookup, the new object in it");
	Check(!IndexedFindNamed(s, t, kThread, 0x900, MeasureEntry("Elsewhere"), found), "the named tree waits to be named again");
	CloseTreeScope(s, true);
	NameTreeForScope(s, t, kThread, 0x500);
	ForgetTrees(s, kThread);
	Check(s.indexed == 4, "outside a scope: nothing named, nothing to forget");

	// the first-person model swapped inside a scope: the old index is not the new root's
	OpenTreeScope(s, kThread);
	IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found);
	t.firstPersonRoot = 0x900;
	Check(!IndexedFindNamed(s, t, kThread, 0x900, MeasureEntry("Elsewhere"), found), "a new first-person root inside the scope: no say");
	CloseTreeScope(s, true);
}

void TestScopeChanges() {
	std::printf("a tree that changes inside a scope\n");
	FakeTree t = ModelAndBody();
	static TreeIndexes s;
	s = TreeIndexes{};
	OpenTreeScope(s, kThread);
	UInt32 found = 99;
	IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found);
	t.objects[0x130].children.erase(t.objects[0x130].children.begin());  // a finger freed
	Check(!IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Bip01 R Finger0"), found) && s.dropped == 1,
	      "the object found is gone from the tree: not handed out, the index dropped");
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Bip01 R Finger0"), found) && found == 0 && s.indexed == 2,
	      "the next lookup reads the tree again: the object is not there");
	UInt32 got[8] = {};
	t.objects[0x130].children.erase(t.objects[0x130].children.begin());  // the next finger
	Check(!IndexedCollect(s, t, kThread, 0x100, "Finger", got, 8, found) && s.dropped == 2, "changed again, seen by a lookup by part: dropped again");
	Check(!IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && s.indexed == 2,
	      "dropped twice in one scope: not indexed a third time, the walks answer");
	Check(!IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && s.indexed == 2, "and stay answering");
	CloseTreeScope(s, true);
	OpenTreeScope(s, kThread);
	Check(IndexedFindNamed(s, t, kThread, 0x100, MeasureEntry("Weapon"), found) && found == 0x160, "the next scope starts afresh");
	const ListEntry each[2] = {MeasureEntry("Bip01 L Hand"), MeasureEntry("Weapon")};
	UInt32 out[2] = {};
	t.objects[0x160].name = "Sheath";
	Check(!IndexedFindEach(s, t, kThread, 0x100, each, 2, out, found) && s.dropped == 3,
	      "one of several found has another name now: none handed out");
	CloseTreeScope(s, true);

	// a named tree dropped, then named again
	OpenTreeScope(s, kThread);
	NameTreeForScope(s, t, kThread, 0x500);
	t.objects[0x510].children.clear();
	Check(!IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("SideWeapon"), found), "the named tree changed: dropped");
	Check(!IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("SideWeapon"), found), "and no say until it is named again");
	NameTreeForScope(s, t, kThread, 0x500);
	Check(IndexedFindNamed(s, t, kThread, 0x500, MeasureEntry("SideWeapon"), found) && found == 0, "named again: read again");
	CloseTreeScope(s, true);
}

void TestScopeRefusals() {
	std::printf("a tree the index does not take\n");
	static TreeIndexes s;
	s = TreeIndexes{};
	FakeTree wide;
	wide.firstPersonRoot = 0x10000;
	wide.Add(0x10000, "Root", true);
	for (UInt32 i = 1; i <= TreeIndex::kMostObjects; ++i) {
		wide.Add(0x10000 + i, "x", false, 0x10000);
	}
	UInt32 found = 0;
	OpenTreeScope(s, kThread);
	Check(!IndexedFindNamed(s, wide, kThread, 0x10000, MeasureEntry("x"), found) && s.tooBig == 1 && s.indexed == 1,
	      "a tree too big for an index: no say");
	Check(!IndexedFindNamed(s, wide, kThread, 0x10000, MeasureEntry("x"), found) && s.indexed == 1,
	      "and not read again in the scope");
	NameTreeForScope(s, wide, kThread, 0x10000);
	NameTreeForScope(s, wide, kThread, 0x10000);
	Check(s.indexed == 2 && s.tooBig == 2, "named: tried once, not twice");
	CloseTreeScope(s, true);

	FakeTree chain;
	chain.firstPersonRoot = 0x1000;
	chain.Add(0x1000, "d0", true);
	for (UInt32 depth = 1; depth <= 40; ++depth) {
		chain.Add(0x1000 + depth, ("d" + std::to_string(depth)).c_str(), true, 0x1000 + depth - 1);
	}
	OpenTreeScope(s, kThread);
	Check(IndexedFindNamed(s, chain, kThread, 0x1000, MeasureEntry("d32"), found) && found == 0x1020,
	      "a tree deeper than the walks go: from the root the index reads as the walk");
	Check(!IndexedFindNamed(s, chain, kThread, 0x1008, MeasureEntry("d40"), found),
	      "from further down the walk would reach deeper: no say");
	Check(WalkFindNamed(chain, 0x1008, "d40", 0) == 0x1028, "(the walk from there finds it)");
	CloseTreeScope(s, true);
}

}  // namespace

int main() {
	TestBuild();
	TestLimits();
	TestLookups();
	TestStillAsIndexed();
	TestAgainstTheWalks();
	TestScopes();
	TestScopeLookups();
	TestScopeChanges();
	TestScopeRefusals();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
