#include "game/ReinsDrawn.h"

#include <cstdio>
#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameCamera.h"
#include "game/GameTypes.h"
#include "game/HandBones.h"
#include "game/HeldObject.h"
#include "game/OwnedNode.h"
#include "game/PlayerTeleport.h"
#include "test/HandScriptRuntime.h"
#include "vr/ReinsDrawn.h"

namespace obvr::game {
namespace {

// Under Meshes, as the engine's loader takes a path (DismemberCaps' "Creatures\\...").
const char* const kReinModel = "obvr\\rein.nif";

// A skinned shape's skin instance and its bone list (game/DismemberCaps.cpp).
constexpr UInt32 kGeometrySkinInstance = 0xB8;
constexpr UInt32 kSkinInstanceData = 0x08;
constexpr UInt32 kSkinInstanceBones = 0x14;
constexpr UInt32 kSkinDataBoneCount = 0x40;

struct Strap {
	NiAVObject* root = nullptr;  // OBVR's clone, held by OBVR
	NiAVObject* bone[vr::kReinsStrapBones] = {};
};

struct DrawnState {
	vr::ReinsDrawnHeld held;
	Strap strap[2];  // 0 the horse's right ring's, 1 its left's
	NiAVObject* horseBone[vr::kReinsHorseBones] = {};
	float sinceLine = 0.0f;
	bool mountSaid = false;    // the once-a-mount line
	bool bonesMissing = false;  // said once a mount
	UInt32 lines = 200;        // the events'
	UInt32 secondLines = 1800;  // the once-a-second line's: half an hour's ride
};

DrawnState& State() {
	static DrawnState s_state;
	return s_state;
}

bool Budget(UInt32& lines) {
	if (lines == 0) {
		return false;
	}
	--lines;
	return true;
}

bool LooksLikeObject(const void* p) { return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(p)); }
UInt32 Read(UInt32 a) { return *reinterpret_cast<const UInt32*>(a); }

NiAVObject* HorseRoot(UInt32 horse) {
	if (horse == 0 || !mem::LooksLikeObjectAddress(horse)) {
		return nullptr;
	}
	NiAVObject* const node = *reinterpret_cast<NiAVObject* const*>(horse + addr::kRefNiNodeOffset);
	return LooksLikeObject(node) ? node : nullptr;
}

// Taken off the horse model it hangs on when it still hangs there (a dead
// parent has let go of it: NiNode's destructor detaches each child), OBVR's
// reference given back.
void DropStrap(Strap& strap, NiAVObject* hungOn) {
	if (strap.root == nullptr) {
		return;
	}
	if (hungOn != nullptr && strap.root->parent == hungOn) {
		RemoveChildNode(hungOn, strap.root);
	}
	ReleaseNode(strap.root);
	strap = Strap{};
}

// How many of the clone's 13 bones its skin draws by: all, when the clone
// carries a skin of its own over its own bones (the engine's clone of a
// whole model maps the skin's bones to their clones - OBNG
// knowledge/skinned-part-attach.md); else the original's would move.
UInt32 OwnSkinBones(const Strap& strap) {
	UInt32 count = 0;
	NiAVObject* const* const children = NodeChildren(strap.root, count);
	for (UInt32 i = 0; children != nullptr && i < count; ++i) {
		const char* const kind = NiClassNameOf(children[i]);
		if (kind == nullptr || std::strncmp(kind, "NiTriShape@", 11) != 0) {
			continue;
		}
		const UInt32 skin = Read(reinterpret_cast<UInt32>(children[i]) + kGeometrySkinInstance);
		const UInt32 data = mem::LooksLikeObjectAddress(skin) ? Read(skin + kSkinInstanceData) : 0;
		const UInt32 bones = mem::LooksLikeObjectAddress(skin) ? Read(skin + kSkinInstanceBones) : 0;
		if (!mem::LooksLikeObjectAddress(data) || !mem::LooksLikeObjectAddress(bones) ||
		    Read(data + kSkinDataBoneCount) != vr::kReinsStrapBones) {
			return 0;
		}
		UInt32 own = 0;
		for (int b = 0; b < vr::kReinsStrapBones; ++b) {
			own += reinterpret_cast<const UInt32*>(bones)[b] == reinterpret_cast<UInt32>(strap.bone[b]) ? 1u : 0u;
		}
		return own;
	}
	return 0;
}

bool HangStrap(Strap& strap, NiAVObject* horseRoot, const char*& why) {
	NiAVObject* const copy = LoadModelCopy(kReinModel, why);
	if (copy == nullptr) {
		return false;
	}
	char names[vr::kReinsStrapBones][8];
	const char* list[vr::kReinsStrapBones];
	for (int i = 0; i < vr::kReinsStrapBones; ++i) {
		std::snprintf(names[i], sizeof(names[i]), "Rein%02d", i);
		list[i] = names[i];
	}
	strap.root = copy;
	if (FindNodesNamed(copy, list, vr::kReinsStrapBones, strap.bone) != static_cast<UInt32>(vr::kReinsStrapBones) ||
	    OwnSkinBones(strap) != static_cast<UInt32>(vr::kReinsStrapBones)) {
		ReleaseNode(copy);
		strap = Strap{};
		why = "the model has not its 13 bones, or its skin is not over them";
		return false;
	}
	AddChildNode(horseRoot, copy);
	if (!SettleNewNode(copy)) {
		RemoveChildNode(horseRoot, copy);
		ReleaseNode(copy);
		strap = Strap{};
		why = "the scene's updates are not as read";
		return false;
	}
	return true;
}

bool Hang(DrawnState& s, NiAVObject* horseRoot) {
	const char* why = "";
	if (!HangStrap(s.strap[0], horseRoot, why) || !HangStrap(s.strap[1], horseRoot, why)) {
		DropStrap(s.strap[0], horseRoot);
		s.held.failedRoot = reinterpret_cast<UInt32>(horseRoot);
		if (Budget(s.lines)) {
			OBVR_LOG("Reins drawn: NOT drawn - the strap model %s: %s", kReinModel, why);
		}
		return false;
	}
	s.held.root = reinterpret_cast<UInt32>(horseRoot);
	s.held.failedRoot = 0;
	s.mountSaid = false;
	s.bonesMissing = false;
	s.sinceLine = 0.0f;
	const char* names[vr::kReinsHorseBones];
	for (int i = 0; i < vr::kReinsHorseBones; ++i) {
		names[i] = vr::ReinsHorseBoneName(i);
		s.horseBone[i] = nullptr;
	}
	const UInt32 found = FindNodesNamed(horseRoot, names, vr::kReinsHorseBones, s.horseBone);
	if (Budget(s.lines)) {
		OBVR_LOG("Reins drawn: the strap model %s loaded and hung twice under the horse's model %08X (%s), each skinned "
		         "to its own %d bones; %u of the horse's %d bones found", kReinModel, s.held.root,
		         LooksLikeObject(horseRoot->name) ? horseRoot->name : "?", vr::kReinsStrapBones, found,
		         vr::kReinsHorseBones);
	}
	return true;
}

void Drop(DrawnState& s, const char* why) {
	NiAVObject* const hungOn = reinterpret_cast<NiAVObject*>(s.held.root);
	DropStrap(s.strap[0], hungOn);
	DropStrap(s.strap[1], hungOn);
	s.held.root = 0;
	for (NiAVObject*& bone : s.horseBone) {
		bone = nullptr;
	}
	if (Budget(s.lines)) {
		OBVR_LOG("Reins drawn: taken off - %s", why);
	}
}

void ShowStraps(DrawnState& s, bool shown) {
	for (Strap& strap : s.strap) {
		if (strap.root != nullptr) {
			strap.root->flags = static_cast<UInt16>(shown ? strap.root->flags & ~1u : strap.root->flags | 1u);
		}
	}
}

// The bones under the strap's root, whose world is the horse model's (its
// own local is none): each local the bone's world in that frame.
void WriteStrap(Strap& strap, const NiTransform& horse, const vr::ReinsStrap& shape) {
	const NiMatrix33 inverse = InverseMatrix(horse.rot);
	strap.root->localTransform.rot = NiMatrix33::Identity();
	strap.root->localTransform.pos = NiPoint3{0.0f, 0.0f, 0.0f};
	strap.root->localTransform.scale = 1.0f;
	for (int i = 0; i < vr::kReinsStrapBones; ++i) {
		NiTransform& local = strap.bone[i]->localTransform;
		local.rot = inverse * shape.frame[i];
		local.pos = PointInFrame(horse, shape.point[i]);
		local.scale = 1.0f;
	}
	UpdateNodeTransforms(strap.root);
}

void SayPoint(char* out, UInt32 size, const NiPoint3& p) {
	std::snprintf(out, size, "%.1f %.1f %.1f", static_cast<double>(p.x), static_cast<double>(p.y), static_cast<double>(p.z));
}

void LogStraps(const char* what, const vr::ReinsStrap* shape, const vr::ReinsStrapEnds& ends, bool rolesSwapped) {
	char from[2][48];
	char to[2][48];
	for (int i = 0; i < 2; ++i) {
		SayPoint(from[i], sizeof(from[i]), shape[i].point[0]);
		SayPoint(to[i], sizeof(to[i]), shape[i].point[vr::kReinsStrapBones - 1]);
	}
	OBVR_LOG("Reins drawn: %s - %s: the right strap from the bit at %s to %s (%s), span %.1f, sag %.1f, %s, %d laid on "
	         "the horse; the left strap from the bit at %s to %s (%s), span %.1f, sag %.1f, %s, %d laid on the horse",
	         what, vr::ReinsHeldName(ends, rolesSwapped),
	         from[0], to[0], vr::ReinsStrapEndName(ends.end[0], rolesSwapped), static_cast<double>(shape[0].span),
	         static_cast<double>(shape[0].sag), shape[0].taut ? "taut" : "slack", shape[0].lifted, from[1], to[1],
	         vr::ReinsStrapEndName(ends.end[1], rolesSwapped), static_cast<double>(shape[1].span),
	         static_cast<double>(shape[1].sag), shape[1].taut ? "taut" : "slack", shape[1].lifted);
}

// This frame's drawn palm of each of the reins' hands; whether it was drawn.
void ReadPalms(float unitsPerMetre, bool drawn[2], NiPoint3 palm[2]) {
	for (int role = 0; role < 2; ++role) {
		NiMatrix33 rot = NiMatrix33::Identity();
		NiPoint3 pos{0.0f, 0.0f, 0.0f};
		drawn[role] = HandPinnedThisFrame(role == 0) && ReadHandBoneWorld(role == 0, rot, pos);
		palm[role] = drawn[role] ? PalmPoint(rot, pos, kPalmAlongMetres * unitsPerMetre) : NiPoint3{0.0f, 0.0f, 0.0f};
	}
}

bool ShapeStraps(DrawnState& s, const ReinsDrawnInput& in, const NiTransform& horse, vr::ReinsStrap* shape,
                 vr::ReinsStrapEnds& ends) {
	const NiTransform* bones[vr::kReinsHorseBones];
	for (int i = 0; i < vr::kReinsHorseBones; ++i) {
		bones[i] = s.horseBone[i] != nullptr ? &s.horseBone[i]->worldTransform : nullptr;
	}
	vr::ReinsCapsule capsules[vr::kReinsCapsules];
	if (vr::ReinsCapsulesFrom(bones, capsules) == 0) {
		if (!s.bonesMissing && Budget(s.lines)) {
			OBVR_LOG("Reins drawn: the horse has not all of %s, %s, %s, %s, %s, %s, %s - the straps hidden",
			         vr::ReinsHorseBoneName(0), vr::ReinsHorseBoneName(1), vr::ReinsHorseBoneName(2),
			         vr::ReinsHorseBoneName(3), vr::ReinsHorseBoneName(4), vr::ReinsHorseBoneName(5),
			         vr::ReinsHorseBoneName(6));
		}
		s.bonesMissing = true;
		return false;
	}
	bool drawn[2];
	NiPoint3 palm[2];
	ReadPalms(in.unitsPerMetre, drawn, palm);
	ends = vr::ReinsStrapEndsFor(in.holds, drawn, in.rolesSwapped);
	const NiPoint3 horseRight{horse.rot.data[0][0], horse.rot.data[1][0], horse.rot.data[2][0]};
	for (int side = 0; side < 2; ++side) {
		const bool right = side == 0;
		vr::ReinsStrapIn strap;
		strap.from = vr::ReinsOnBone(*bones[vr::kReinsHead], vr::ReinsBitRing(right));
		strap.lying = ends.end[side] == vr::ReinsStrapEnd::Lying;
		strap.to = strap.lying ? vr::ReinsOnBone(*bones[vr::kReinsSpine3], vr::ReinsRestEnd(right))
		                       : vr::ReinsHandEnd(palm[ends.end[side] == vr::ReinsStrapEnd::Role0 ? 0 : 1], horseRight,
		                                          right, ends.oneHand);
		strap.length = in.lengthUnits;
		strap.tension = in.tension;
		strap.right = horseRight;
		if (!vr::ShapeReinsStrap(strap, capsules, vr::kReinsCapsules, shape[side])) {
			return false;
		}
	}
	return true;
}

void Place(DrawnState& s, const ReinsDrawnInput& in, NiAVObject* horseRoot) {
	vr::ReinsStrap shape[2];
	vr::ReinsStrapEnds ends;
	const NiTransform& horse = horseRoot->worldTransform;
	if (!ShapeStraps(s, in, horse, shape, ends)) {
		ShowStraps(s, false);
		return;
	}
	WriteStrap(s.strap[0], horse, shape[0]);
	WriteStrap(s.strap[1], horse, shape[1]);
	ShowStraps(s, true);
	if (!s.mountSaid && Budget(s.lines)) {
		s.mountSaid = true;
		LogStraps("on the horse, the bit's rings found on Bip02 Head", shape, ends, in.rolesSwapped);
	}
	const bool second = vr::ReinsDrawnSecondDue(s.sinceLine, in.dt);
	if ((second || test::HandScriptMarkedThisFrame()) && Budget(s.secondLines)) {
		char what[96];
		std::snprintf(what, sizeof(what), test::HandScriptMarkedThisFrame() ? "at the mark %s" : "riding%s",
		              test::HandScriptMarkedThisFrame() ? test::HandScriptMarkName() : "");
		LogStraps(what, shape, ends, in.rolesSwapped);
	}
}

}  // namespace

void StepReinsDrawn(const ReinsDrawnInput& in) {
	DrawnState& s = State();
	NiAVObject* const horseRoot = in.enabled && in.riding ? HorseRoot(PlayerMountedHorse()) : nullptr;
	const UInt32 root = reinterpret_cast<UInt32>(horseRoot);
	switch (vr::ReinsDrawnActFor(s.held, in.enabled, in.riding, root)) {
	case vr::ReinsDrawnAct::Nothing:
		return;
	case vr::ReinsDrawnAct::Drop:
		Drop(s, vr::ReinsDropReason(in.enabled, in.riding, root, s.held.root));
		return;
	case vr::ReinsDrawnAct::DropAndHang:
		Drop(s, vr::ReinsDropReason(in.enabled, in.riding, root, s.held.root));
		if (!Hang(s, horseRoot)) {
			return;
		}
		break;
	case vr::ReinsDrawnAct::Hang:
		if (!Hang(s, horseRoot)) {
			return;
		}
		break;
	case vr::ReinsDrawnAct::Place:
		break;
	}
	Place(s, in, horseRoot);
}

}  // namespace obvr::game
