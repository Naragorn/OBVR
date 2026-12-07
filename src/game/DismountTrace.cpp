#include "game/DismountTrace.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
#include "game/PlayerTeleport.h"

namespace obvr::game {

namespace {

struct TraceRow {
	UInt32 frame = 0;
	UInt16 bytes = 0;
	UInt32 horse = 0;
	NiPoint3 at{0.0f, 0.0f, 0.0f};
	float heading = 0.0f;
	NiPoint3 node{0.0f, 0.0f, 0.0f};
	UInt32 flags = 0xFFFFFFFFu;
	NiPoint3 player{0.0f, 0.0f, 0.0f};
	bool anim = false;
	NiPoint3 delta{0.0f, 0.0f, 0.0f};  // the anim data's movement delta (+0x0C) - what the horse is moved by
	NiPoint3 accum{0.0f, 0.0f, 0.0f};  // its accumulated root translate (+0x18)
};

// xOBSE GameProcess.h (as game/AttackTempo.cpp reads it): the process's ActorAnimData; tes4decomp Animation.cpp
// (3015, 3340-3355): movementDelta at +0x0C, AccumRootTranslate at +0x18.
constexpr UInt32 kProcessAnimDataOffset = 0x17C;
constexpr UInt32 kAnimMovementDeltaOffset = 0x0C;
constexpr UInt32 kAnimAccumRootOffset = 0x18;
constexpr UInt32 kRidingRowEvery = 30;

TraceRow ReadRow(UInt32 frame, UInt32 horse) {
	TraceRow r;
	r.frame = frame;
	r.bytes = PlayerSitMountBytes();
	r.horse = horse;
	ReadActorPlacement(horse, r.heading, r.at);
	const UInt32 node = *reinterpret_cast<const UInt32*>(horse + addr::kRefNiNodeOffset);
	if (mem::LooksLikeObjectAddress(node)) {
		r.node = reinterpret_cast<const NiAVObject*>(node)->worldTransform.pos;
	}
	const UInt32 process = *reinterpret_cast<const UInt32*>(horse + 0x58);
	if (mem::LooksLikeObjectAddress(process)) {
		r.flags = *reinterpret_cast<const UInt16*>(process + addr::kProcessMovementFlagsOffset);
		const UInt32 anim = *reinterpret_cast<const UInt32*>(process + kProcessAnimDataOffset);
		if (mem::LooksLikeObjectAddress(anim)) {
			r.anim = true;
			r.delta = *reinterpret_cast<const NiPoint3*>(anim + kAnimMovementDeltaOffset);
			r.accum = *reinterpret_cast<const NiPoint3*>(anim + kAnimAccumRootOffset);
		}
	}
	float playerYaw = 0.0f;
	ReadActorPlacement(*reinterpret_cast<const UInt32*>(addr::kPlayerPointer), playerYaw, r.player);
	return r;
}

void SayRow(const TraceRow& r, const char* when) {
	OBVR_LOG("Dismount trace frame %u (%s) - sit/mount bytes %04X, the horse %08X at %.1f %.1f %.1f heading %.4f, its "
	         "node at %.1f %.1f %.1f, its movement flags %04X, the player at %.1f %.1f %.1f; its anim data %s, the "
	         "movement delta %.1f %.1f %.1f, the accumulated root %.1f %.1f %.1f",
	         r.frame, when, r.bytes, r.horse, static_cast<double>(r.at.x), static_cast<double>(r.at.y),
	         static_cast<double>(r.at.z), static_cast<double>(r.heading), static_cast<double>(r.node.x),
	         static_cast<double>(r.node.y), static_cast<double>(r.node.z), r.flags, static_cast<double>(r.player.x),
	         static_cast<double>(r.player.y), static_cast<double>(r.player.z), r.anim ? "read" : "not read",
	         static_cast<double>(r.delta.x), static_cast<double>(r.delta.y), static_cast<double>(r.delta.z),
	         static_cast<double>(r.accum.x), static_cast<double>(r.accum.y), static_cast<double>(r.accum.z));
}

struct TraceState {
	TraceRow ring[kDismountTraceBefore];
	UInt32 ringCount = 0;
	UInt32 frame = 0;
	UInt32 horse = 0;
	UInt32 after = 0;
	bool inDismount = false;
	UInt32 lines = 1200;
};

}  // namespace

void TraceDismountFrame(UInt32 horse) {
	static TraceState s_state;
	TraceState& t = s_state;
	++t.frame;
	if (horse != 0) {
		t.horse = horse;
	}
	if (t.lines == 0 || !mem::LooksLikeObjectAddress(t.horse)) {
		return;
	}
	const TraceRow row = ReadRow(t.frame, t.horse);
	const bool dismounting = (row.bytes & 0xFF00u) != 0;
	if (dismounting && !t.inDismount) {
		// The ring first, oldest to newest: the frames before the byte came on.
		const UInt32 count = t.ringCount < kDismountTraceBefore ? t.ringCount : kDismountTraceBefore;
		for (UInt32 i = count; i > 0 && t.lines > 0; --i, --t.lines) {
			SayRow(t.ring[(t.ringCount - i) % kDismountTraceBefore], "before");
		}
	}
	t.inDismount = dismounting;
	if (dismounting) {
		t.after = kDismountTraceAfter;
	}
	if (dismounting || t.after > 0) {
		if (!dismounting) {
			--t.after;
		}
		if (t.lines == 0) {
			return;
		}
		--t.lines;
		SayRow(row, dismounting ? "dismounting" : "after");
		return;
	}
	if (horse != 0) {
		t.ring[t.ringCount % kDismountTraceBefore] = row;
		++t.ringCount;
		if (t.ringCount % kRidingRowEvery == 0) {  // the ride itself, thinly: what accumulates while it is stuck
			--t.lines;
			SayRow(row, "riding");
		}
	}
}

}  // namespace obvr::game
