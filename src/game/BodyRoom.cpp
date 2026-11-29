#include "game/BodyRoom.h"

#include "vr/MirrorRoomLogic.h"

namespace obvr::game {

namespace {

struct NotedHead {
	bool fresh = false;  // noted since the last TakeBodyRoom
	bool valid = false;
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

NotedHead& Noted() {
	static NotedHead s;
	return s;
}

}  // namespace

void NoteBodyHeadInRoom(bool valid, const NiMatrix33& rot, const NiPoint3& pos) {
	NotedHead& h = Noted();
	h.fresh = true;
	h.valid = valid;
	h.rot = rot;
	h.pos = pos;
}

LeanCarryFrame TakeBodyRoom(bool cameraValid, const NiMatrix33& cameraRot, const NiPoint3& cameraPos) {
	NotedHead& h = Noted();
	const bool fresh = h.fresh;
	h.fresh = false;
	LeanCarryFrame room;
	if (!fresh || !h.valid || !cameraValid) {
		return room;
	}
	const vr::MirrorRoom r = vr::MirrorRoomOf(cameraRot, cameraPos, h.rot, h.pos);
	room.valid = r.valid;
	room.at = r.pos;
	room.rot = r.rot;
	return room;
}

}  // namespace obvr::game
