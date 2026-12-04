// Checks the crash report's look at the game's sound map (core/CrashSoundMap.h)
// on a made-up memory: the crash site's range, the node pool's free list, the
// map's nodes with no sound and those freed while still linked, unreadable
// memory, the limits, and the lines written.

#include <cstdio>
#include <cstring>
#include <map>

#include "core/CrashSoundMap.h"

using namespace obvr;
using namespace obvr::crash;

namespace {

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf("  %s  %s\n", condition ? "ok  " : "FAIL", what);
	if (!condition) {
		++g_failures;
	}
}

std::map<UInt32, UInt32> g_memory;

bool Read(UInt32 address, UInt32* out) {
	const auto it = g_memory.find(address);
	if (it == g_memory.end()) {
		return false;
	}
	*out = it->second;
	return true;
}

void Node(UInt32 at, UInt32 next, UInt32 key, UInt32 value) {
	g_memory[at] = next;
	g_memory[at + 4] = key;
	g_memory[at + 8] = value;
}

// A map at 0x1000 with four buckets at 0x2000: bucket 0 two nodes, bucket 2
// one, bucket 3 a node whose second is unreadable. The pool's free list: 0x5000
// -> 0x3100 (a map node freed while linked) -> 0x5100 -> end.
void Build() {
	g_memory.clear();
	g_memory[0x1000] = 0xA7714C;  // the vtable
	g_memory[0x1004] = 4;
	g_memory[0x1008] = 0x2000;
	g_memory[0x2000] = 0x3000;
	g_memory[0x2004] = 0;
	g_memory[0x2008] = 0x3200;
	g_memory[0x200C] = 0x3300;
	Node(0x3000, 0x3100, 11, 0x9000);
	Node(0x3100, 0x5100, 0, 0);  // freed while linked: its next is the free list's, its key and sound 0
	Node(0x5100, 0, 0, 0);
	Node(0x3200, 0, 12, 0x9100);
	Node(0x3300, 0x7777, 13, 0x9200);  // its next cannot be read
	Node(0x5000, 0x3100, 0, 0);
	g_memory[kNodePoolFreeHead] = 0x5000;
}

void TestSite() {
	std::printf("The crash site\n");
	Check(IsSoundMapCrash(0x006AE93E), "0x006AE93E, the tester's: the sound loop");
	Check(IsSoundMapCrash(kSoundMapCrashFirst) && IsSoundMapCrash(kSoundMapCrashLast), "its range's ends");
	Check(!IsSoundMapCrash(kSoundMapCrashFirst - 1) && !IsSoundMapCrash(kSoundMapCrashLast + 1) && !IsSoundMapCrash(0x00401000),
	      "outside it: no walk");
}

void TestFreeList() {
	std::printf("The pool's free list\n");
	Build();
	UInt32 nodes[8];
	bool ended = false;
	UInt32 head = 0;
	Read(kNodePoolFreeHead, &head);
	Check(WalkFreeList(head, &Read, nodes, 8, &ended) == 3 && ended && nodes[0] == 0x5000 && nodes[1] == 0x3100 && nodes[2] == 0x5100,
	      "three nodes to its end");
	Check(WalkFreeList(head, &Read, nodes, 2, &ended) == 2 && !ended, "cut at its room: not to its end");
	g_memory[0x5100] = 0x6666;  // a next that cannot be read
	Check(WalkFreeList(head, &Read, nodes, 8, &ended) == 4 && !ended, "an unreadable node: kept, the walk stops, not ended");
	Check(WalkFreeList(0, &Read, nodes, 8, &ended) == 0 && ended, "an empty list");
	Check(InList(0x3100, nodes, 3) && !InList(0x3000, nodes, 3), "a node in it, one not");
}

void TestMap() {
	std::printf("The map\n");
	Build();
	UInt32 freeNodes[8];
	bool ended = false;
	const UInt32 freeCount = WalkFreeList(0x5000, &Read, freeNodes, 8, &ended);
	const SoundMapWalk w = WalkSoundMap(0x1000, &Read, freeNodes, freeCount);
	Check(w.mapRead && w.buckets == 4, "read: four buckets");
	// Bucket 0: 0x3000, then 0x3100 (freed), whose next is the free list's 0x5100 - walked on as the game would.
	Check(w.nodes == 5 && w.unreadable == 1, "five nodes (the freed one's next too), one chain cut by unreadable memory");
	Check(w.withoutSound == 2 && w.freedLinked == 2, "two with no sound, both in the free list (the freed node and the free list's next)");
	Check(w.namedCount == 2 && w.named[0].node == 0x3100 && w.named[0].freed && w.named[0].bucket == 0 && w.named[1].node == 0x5100 &&
	          w.named[1].freed,
	      "both named, marked as freed");
	Check(!WalkSoundMap(0, &Read, freeNodes, freeCount).mapRead && !WalkSoundMap(0x8888, &Read, freeNodes, freeCount).mapRead,
	      "no map, or one that cannot be read: not read");
	g_memory[0x1008] = 0;
	Check(!WalkSoundMap(0x1000, &Read, freeNodes, freeCount).mapRead, "no buckets' table: not read");
}

void TestLimits() {
	std::printf("The limits\n");
	g_memory.clear();
	g_memory[0x1004] = 100000;  // more buckets than it walks
	g_memory[0x1008] = 0x10000;
	// bucket 0: a chain that loops on itself
	g_memory[0x10000] = 0x20000;
	Node(0x20000, 0x20000, 1, 0);
	const SoundMapWalk w = WalkSoundMap(0x1000, &Read, nullptr, 0);
	Check(w.mapRead && w.nodes == kMostChain, "a looping chain: stopped at its room");
	Check(w.unreadable == kMostBuckets - 1, "the buckets walked: at most kMostBuckets (the rest unreadable here)");
	Check(w.namedCount == kNodesNamed && w.withoutSound == kMostChain, "named up to its room, all counted");
}

void TestFormat() {
	std::printf("The lines\n");
	Build();
	UInt32 freeNodes[8];
	bool ended = false;
	const UInt32 freeCount = WalkFreeList(0x5000, &Read, freeNodes, 8, &ended);
	SoundMapWalk w = WalkSoundMap(0x1000, &Read, freeNodes, freeCount);
	w.freeWalked = freeCount;
	w.freeEnded = ended;
	char text[2048];
	FormatSoundMapWalk(w, 0x180FFF00, 0x3100, true, text, sizeof(text));
	Check(std::strstr(text, "AudioManager 180FFF00 +0x300): 4 bucket(s), 5 node(s), 2 with no sound, 2 of the map's nodes") != nullptr,
	      "the counts");
	Check(std::strstr(text, "(3 free node(s) walked, to its end)") != nullptr && std::strstr(text, "03100 is in the free list") != nullptr,
	      "the free list and the crash's node");
	Check(std::strstr(text, "node 00003100 in bucket 0: key 00000000, sound 00000000, next 00005100 - in the free list\n") != nullptr,
	      "the freed node's line");
	char small[40];
	FormatSoundMapWalk(w, 0x180FFF00, 0x3100, false, small, sizeof(small));
	Check(std::strlen(small) < sizeof(small), "a small buffer: cut, terminated");
	SoundMapWalk unread;
	FormatSoundMapWalk(unread, 0x1234, 0, false, text, sizeof(text));
	Check(std::strstr(text, "could not be read") != nullptr, "a map not read: said so");
	FormatSoundMapWalk(unread, 0x1234, 0, false, nullptr, 10);
	Check(true, "no buffer: nothing written, no crash");
}

}  // namespace

int main() {
	TestSite();
	TestFreeList();
	TestMap();
	TestLimits();
	TestFormat();
	if (g_failures != 0) {
		std::printf("%d check(s) failed\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
