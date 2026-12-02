#include "camera/hands/WorldHands.h"

#include "game/BodyRoom.h"
#include "vr/HandMode.h"
#include "vr/MirrorRoomLogic.h"

namespace obvr::camera::hands {
namespace {

// The noted head in the room, in the game's axes and units (vr::HeadInRoomOf).
struct HandsHead {
	bool valid = false;
	NiMatrix33 rot = NiMatrix33::Identity();
	NiPoint3 pos{0.0f, 0.0f, 0.0f};
};

HandsHead& NotedHead() {
	static HandsHead s;
	return s;
}

}  // namespace

void NoteHandsHead(bool valid, const vr::Quaternion& head, const NiPoint3& headPosition, float unitsPerMetre) {
	HandsHead& h = NotedHead();
	h.valid = valid;
	if (valid) {
		vr::HeadInRoomOf(head, headPosition, unitsPerMetre, h.rot, h.pos);
	}
	game::NoteBodyHeadInRoom(valid, h.rot, h.pos);  // the room the body's lean is carried in (game/BodyRoom.h)
}

void PlaceWorldHands(render::ControllerModels::WorldView& view, const NiTransform& camera,
                     const vr::HandModeResult& hand, bool rolesSwapped) {
	const NiMatrix33& camRot = camera.rot;
	const NiPoint3& camPos = camera.pos;
	view.hands[0].valid = hand.rightHandValid;
	view.hands[0].rightModel = !rolesSwapped;
	view.hands[0].rot = camRot * hand.rightHandRotation;
	view.hands[0].pos = camPos + camRot * hand.rightHandOffsetUnits;
	view.hands[1].valid = hand.leftHandValid;
	view.hands[1].rightModel = rolesSwapped;
	view.hands[1].rot = camRot * hand.leftHandRotation;
	view.hands[1].pos = camPos + camRot * hand.leftHandOffsetUnits;
	const HandsHead& h = NotedHead();
	const vr::MirrorRoom room = h.valid ? vr::MirrorRoomOf(camRot, camPos, h.rot, h.pos) : vr::MirrorRoom{};
	view.roomValid = room.valid;
	view.roomRot = room.rot;
	view.roomPos = room.pos;
}

}  // namespace obvr::camera::hands
