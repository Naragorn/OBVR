#pragma once

// The crash report's look at the game's sound map (core/CrashHandler.cpp;
// a public tester, Windows, 2026-12-03: beta 10 crashed in the main menu a
// second after the start guide ended, "access violation reading 00000000 at
// Oblivion.exe+2AE93E", and again in the main menu after a restart).
//
// Read in the EXE: 0x006AE93E is AudioManager::UpdateAudio (0x006AE860), in
// its menu loop over the sound map at AudioManager+0x300 - the map's GetNext
// (0x00452600) gave the node in eax, `mov ecx,[esp+0x10]; mov eax,[ecx]`
// read its sound, which was null. The map is a NiTPointerMap: +4 the
// buckets' count, +8 the buckets (a node's address each); a node is {next,
// key, value}. A deleted node (the map's DeleteItem 0x004B2ED0 sets its value
// to 0) goes to the pool all the engine's lists share (0x0044D880: its key 0,
// its next the free list's head at 0x00B33EAC, the head it). A node with no
// sound in the map is one freed while still linked - freed twice, or freed by
// an owner that was not the map's - and which owner did it is what the log
// could not say.
//
// So at that crash the report walks the map and the pool's free list and
// writes what it finds: each node with no sound, its key, its bucket, and
// whether it sits in the free list; and the node the crash read. The next log
// of that crash then says whether the node was freed and still linked, and
// how many there are. Pure: memory is read through `read`, which says false
// for an address it cannot read; crash_sound_map_test.

#include <cstdio>

#include "core/Types.h"

namespace obvr::crash {

inline constexpr UInt32 kSoundMapCrashFirst = 0x006AE920;  // the loop's GetNext and its read of the sound
inline constexpr UInt32 kSoundMapCrashLast = 0x006AE972;
inline constexpr UInt32 kAudioManagerSoundMap = 0x300;      // AudioManager+0x300, the map (read 0x006AE909)
inline constexpr UInt32 kNodePoolFreeHead = 0x00B33EAC;     // the shared node pool's free list (read 0x0044D880)
inline constexpr UInt32 kMostBuckets = 4096;
inline constexpr UInt32 kMostChain = 256;
inline constexpr UInt32 kMostFree = 16384;
inline constexpr UInt32 kNodesNamed = 6;

using ReadWordFn = bool (*)(UInt32 address, UInt32* out);

inline bool IsSoundMapCrash(UInt32 eip) { return eip >= kSoundMapCrashFirst && eip <= kSoundMapCrashLast; }

struct NodeSeen {
	UInt32 node = 0;
	UInt32 next = 0;
	UInt32 key = 0;
	UInt32 value = 0;
	UInt32 bucket = 0;
	bool freed = false;  // in the pool's free list
};

struct SoundMapWalk {
	bool mapRead = false;
	UInt32 buckets = 0;
	UInt32 nodes = 0;
	UInt32 withoutSound = 0;
	UInt32 freedLinked = 0;     // nodes in the map that sit in the free list
	UInt32 unreadable = 0;      // chains cut short by memory that could not be read
	UInt32 freeWalked = 0;      // the free list's nodes walked
	bool freeEnded = false;     // the free list ended (0) within kMostFree
	NodeSeen named[kNodesNamed];
	UInt32 namedCount = 0;
};

// The pool's free list from `head`, into `out` (at most `most`); how many.
// `ended`: it reached its end.
inline UInt32 WalkFreeList(UInt32 head, ReadWordFn read, UInt32* out, UInt32 most, bool* ended) {
	UInt32 count = 0;
	UInt32 node = head;
	*ended = false;
	while (count < most) {
		if (node == 0) {
			*ended = true;
			return count;
		}
		out[count++] = node;
		if (!read(node, &node)) {
			return count;
		}
	}
	return count;
}

inline bool InList(UInt32 node, const UInt32* list, UInt32 count) {
	for (UInt32 i = 0; i < count; ++i) {
		if (list[i] == node) {
			return true;
		}
	}
	return false;
}

// The map at `map`, each node checked against the free list's `freeNodes`.
inline SoundMapWalk WalkSoundMap(UInt32 map, ReadWordFn read, const UInt32* freeNodes, UInt32 freeCount) {
	SoundMapWalk w;
	UInt32 table = 0;
	if (map == 0 || !read(map + 4, &w.buckets) || !read(map + 8, &table) || table == 0) {
		return w;
	}
	w.mapRead = true;
	const UInt32 buckets = w.buckets < kMostBuckets ? w.buckets : kMostBuckets;
	for (UInt32 b = 0; b < buckets; ++b) {
		UInt32 node = 0;
		if (!read(table + 4 * b, &node)) {
			++w.unreadable;
			continue;
		}
		for (UInt32 step = 0; node != 0 && step < kMostChain; ++step) {
			NodeSeen s;
			s.node = node;
			s.bucket = b;
			if (!read(node, &s.next) || !read(node + 4, &s.key) || !read(node + 8, &s.value)) {
				++w.unreadable;
				break;
			}
			++w.nodes;
			s.freed = InList(node, freeNodes, freeCount);
			w.freedLinked += s.freed ? 1 : 0;
			if (s.value == 0) {
				++w.withoutSound;
			}
			if ((s.value == 0 || s.freed) && w.namedCount < kNodesNamed) {
				w.named[w.namedCount++] = s;
			}
			node = s.next;
		}
	}
	return w;
}

// The report's lines into `out` (each ended by '\n', the whole terminated);
// `crashNode` the node the crash read (eax), `audioManager` esi.
inline void FormatSoundMapWalk(const SoundMapWalk& w, UInt32 audioManager, UInt32 crashNode, bool crashNodeFreed, char* out,
                               UInt32 size) {
	if (out == nullptr || size == 0) {
		return;
	}
	UInt32 used = 0;
	const auto add = [&](int wrote) {
		if (wrote > 0 && used + static_cast<UInt32>(wrote) < size) {
			used += static_cast<UInt32>(wrote);
		} else {
			used = size - 1;
		}
	};
	out[0] = '\0';
	if (!w.mapRead) {
		add(std::snprintf(out, size, "the game's sound map (AudioManager %08X +0x300) could not be read\n", audioManager));
		return;
	}
	add(std::snprintf(out + used, size - used,
	                  "the game's sound map (AudioManager %08X +0x300): %u bucket(s), %u node(s), %u with no sound, %u of the "
	                  "map's nodes in the node pool's free list (%u free node(s) walked%s), %u chain(s) cut by unreadable "
	                  "memory; the node the crash read %08X is %sin the free list\n",
	                  audioManager, w.buckets, w.nodes, w.withoutSound, w.freedLinked, w.freeWalked,
	                  w.freeEnded ? ", to its end" : ", not to its end", w.unreadable, crashNode, crashNodeFreed ? "" : "not "));
	for (UInt32 i = 0; i < w.namedCount && used + 1 < size; ++i) {
		const NodeSeen& s = w.named[i];
		add(std::snprintf(out + used, size - used, "node %08X in bucket %u: key %08X, sound %08X, next %08X%s\n", s.node, s.bucket,
		                  s.key, s.value, s.next, s.freed ? " - in the free list" : ""));
	}
}

}  // namespace obvr::crash
