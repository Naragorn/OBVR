#include "game/AlchemyBenchScene.h"

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "core/Memory.h"
#include "game/BonePin.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameCamera.h"
#include "game/OwnedNode.h"

namespace obvr::game::alchemy_scene {
namespace {

using alchemy::BowlShape;

constexpr UInt16 kAppCulledBit = 0x0001;  // NiAVObject flags bit 0 (game/BowVisual.cpp)
constexpr UInt32 kCollisionObjectOffset = 0xA8;
constexpr UInt32 kRttiTESModel = 0x00B03304;  // as game/KeptOnBody.cpp casts to it
constexpr UInt32 kModelPathOffset = 0x04;

bool LooksLike(const void* p) { return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(p)); }
UInt32 Read(UInt32 address) { return *reinterpret_cast<const UInt32*>(address); }

struct Copy {
	NiAVObject* node = nullptr;
	UInt32 form = 0;       // base form id
	float wholeScale = 1.0f;
};

struct SceneState {
	Copy slots[alchemy::kBowlSlots];
	Copy bottle;
	NiAVObject* pestleCopy = nullptr;
	NiAVObject* pestleHidden = nullptr;  // the model's own, its culled bit set by OBVR
	bool pestleWasCulled = false;
	UInt32 lines = 24;
};

SceneState& State() {
	static SceneState s;
	return s;
}

bool Budget() {
	SceneState& s = State();
	if (s.lines == 0) {
		return false;
	}
	--s.lines;
	return true;
}

UInt32 CastToModel(UInt32 form) {
	using CastFn = void*(__cdecl*)(void* object, SInt32 delta, const void* from, const void* to, SInt32 isRef);
	return reinterpret_cast<UInt32>(reinterpret_cast<CastFn>(addr::kDynamicCast)(
		reinterpret_cast<void*>(form), 0, reinterpret_cast<const void*>(addr::kRttiTESForm),
		reinterpret_cast<const void*>(kRttiTESModel), 0));
}

const char* ModelPath(UInt32 form) {
	if (!mem::LooksLikeObjectAddress(form)) {
		return nullptr;
	}
	const UInt32 model = CastToModel(form);
	const UInt32 text = mem::LooksLikeObjectAddress(model) ? Read(model + kModelPathOffset) : 0;
	return mem::LooksLikeObjectAddress(text) && reinterpret_cast<const char*>(text)[0] != '\0'
	           ? reinterpret_cast<const char*>(text)
	           : nullptr;
}

// The copy's collision object let go (NiPointer's assign with null, as
// game/KeptOnBody.cpp DropCollision): a copy with one keeps the world
// transform of the moment it was hung.
void DropCollision(NiAVObject* copy) {
	static const UInt8 kAssignBytes[] = {0x53, 0x8B, 0x5C, 0x24, 0x08, 0x56, 0x57, 0x8B};
	static const bool assignAsRead = mem::Verify(addr::kNiPointerAssign, kAssignBytes, sizeof(kAssignBytes));
	UInt8* const slot = reinterpret_cast<UInt8*>(copy) + kCollisionObjectOffset;
	if (!assignAsRead || *reinterpret_cast<const UInt32*>(slot) == 0) {
		return;
	}
	using AssignFn = void(__fastcall*)(void* slot, void* edx, void* object);
	reinterpret_cast<AssignFn>(addr::kNiPointerAssign)(slot, nullptr, nullptr);
}

void Drop(Copy& c) {
	if (c.node != nullptr) {
		if (LooksLike(c.node->parent)) {
			RemoveChildNode(c.node->parent, c.node);
		}
		ReleaseNode(c.node);
	}
	c = Copy{};
}

// A model's copy hung under `root` at `local` (its scale too); false with `why`.
NiAVObject* HangCopy(NiAVObject* root, const char* path, const NiTransform& local, const char*& why) {
	if (path == nullptr) {
		why = "it has no model";
		return nullptr;
	}
	NiAVObject* const copy = LoadModelCopy(path, why);
	if (copy == nullptr) {
		return nullptr;
	}
	DropCollision(copy);
	copy->localTransform = local;
	AddChildNode(root, copy);
	if (!SettleNewNode(copy)) {
		RemoveChildNode(root, copy);
		ReleaseNode(copy);
		why = "the scene's updates are not as read";
		return nullptr;
	}
	return copy;
}

NiTransform SlotTransform(const BowlShape& b, UInt32 slot, float scale) {
	NiTransform t;
	t.rot = NiMatrix33::Identity();
	t.pos = alchemy::SlotPlace(b, slot);
	t.scale = scale;
	return t;
}

// The node's shapes under the root: how many, and the two first (a pestle
// mortar's bowl and pestle, the smaller bound the pestle).
UInt32 Shapes(const NiAVObject* root, NiAVObject* (&first)[2]) {
	UInt32 shapes = 0;
	UInt32 count = 0;
	NiAVObject* const* const children = NodeChildren(root, count);
	for (UInt32 i = 0; children != nullptr && i < count; ++i) {
		NiAVObject* const c = children[i];
		if (!LooksLike(c) || NiClassIsNode(NiClassNameOf(c))) {
			continue;
		}
		if (shapes < 2) {
			first[shapes] = c;
		}
		++shapes;
	}
	return shapes;
}

}  // namespace

bool ReadBenchModel(UInt32 ref, BenchModel& out) {
	const UInt32 node = mem::LooksLikeObjectAddress(ref) ? Read(ref + addr::kRefNiNodeOffset) : 0;
	const UInt32 base = mem::LooksLikeObjectAddress(ref) ? Read(ref + addr::kRefBaseFormOffset) : 0;
	if (!mem::LooksLikeObjectAddress(node) || !mem::LooksLikeObjectAddress(base)) {
		return false;
	}
	out.ref = ref;
	out.formId = Read(ref + addr::kFormIdOffset);
	out.baseForm = base;
	out.root = reinterpret_cast<NiAVObject*>(node);
	out.path = ModelPath(base);
	NiAVObject* shapes[2] = {nullptr, nullptr};
	const UInt32 n = Shapes(out.root, shapes);
	out.tool = alchemy::ToolOfModel(out.path, n);
	out.pestleShape = nullptr;
	if (out.tool == alchemy::GrindTool::Pestle) {
		const bool firstSmaller = shapes[0]->worldBound.radius < shapes[1]->worldBound.radius;
		out.pestleShape = firstSmaller ? shapes[0] : shapes[1];
	}
	if (alchemy::VanillaBowlModel(out.path) || n == 0) {
		out.bowl = alchemy::kVanillaBowl;
	} else {
		// The largest shape's world bound taken back into the model's frame (G).
		NiAVObject* const bowl = n >= 2 && shapes[1]->worldBound.radius > shapes[0]->worldBound.radius ? shapes[1] : shapes[0];
		const NiTransform& w = out.root->worldTransform;
		const float s = w.scale > 0.0f ? w.scale : 1.0f;
		const NiPoint3 local = InverseRotation(w.rot) * (bowl->worldBound.center - w.pos) * (1.0f / s);
		out.bowl = alchemy::BowlOfBound(local, bowl->worldBound.radius / s);
	}
	return true;
}

NiPoint3 BowlTopWorld(const BenchModel& m) {
	const NiTransform& w = m.root->worldTransform;
	return w.pos + w.rot * NiPoint3{m.bowl.axisX, m.bowl.axisY, m.bowl.rimZ} * w.scale;
}

NiPoint3 ToBowl(const BenchModel& m, const NiPoint3& world, float unitsPerMetre) {
	const NiTransform& w = m.root->worldTransform;
	return alchemy::BowlMetres(w.rot, w.pos, w.scale, m.bowl, world, unitsPerMetre);
}

bool ShowSlot(const BenchModel& m, UInt32 slot, UInt32 baseForm, float radiusUnits, const char*& why) {
	SceneState& s = State();
	if (slot >= alchemy::kBowlSlots) {
		why = "no such slot";
		return false;
	}
	Drop(s.slots[slot]);
	const float rootScale = m.root->worldTransform.scale > 0.0f ? m.root->worldTransform.scale : 1.0f;
	const float whole = alchemy::SlotScale(m.bowl, radiusUnits / rootScale, 0.0f);
	NiAVObject* const copy = HangCopy(m.root, ModelPath(baseForm), SlotTransform(m.bowl, slot, whole), why);
	if (copy == nullptr) {
		return false;
	}
	s.slots[slot].node = copy;
	s.slots[slot].form = Read(baseForm + addr::kFormIdOffset);
	s.slots[slot].wholeScale = whole;
	if (Budget()) {
		OBVR_LOG("Alchemy bench: a copy of %08X (%s) in the bowl's slot %u, scale %.2f, under the mortar %08X",
		         s.slots[slot].form, ModelPath(baseForm), slot, static_cast<double>(whole), m.formId);
	}
	return true;
}

void SyncSlots(const BenchModel& m, const alchemy::BenchRecord& r) {
	SceneState& s = State();
	Copy sorted[alchemy::kBowlSlots];
	for (UInt32 i = 0; i < r.count && i < alchemy::kBowlSlots; ++i) {
		for (Copy& c : s.slots) {
			if (c.node != nullptr && c.form == r.slots[i].form) {
				sorted[i] = c;
				c = Copy{};
				break;
			}
		}
	}
	for (Copy& c : s.slots) {
		Drop(c);  // a kind no longer in the record
	}
	for (UInt32 i = 0; i < alchemy::kBowlSlots; ++i) {
		s.slots[i] = sorted[i];
		Copy& c = s.slots[i];
		if (c.node == nullptr) {
			continue;
		}
		if (c.node->parent != m.root) {
			if (LooksLike(c.node->parent)) {
				RemoveChildNode(c.node->parent, c.node);
			}
			AddChildNode(m.root, c.node);  // the mortar's 3D made anew: hung on the new one
			SettleNewNode(c.node);
		}
		const float ground = r.slots[i].ground;
		const NiTransform t = SlotTransform(m.bowl, i, c.wholeScale * (1.0f - 0.6f * (ground < 1.0f ? ground : 1.0f)));
		const NiTransform& now = c.node->localTransform;
		if (now.pos.x != t.pos.x || now.pos.y != t.pos.y || now.pos.z != t.pos.z || now.scale != t.scale) {
			c.node->localTransform = t;
			UpdateNodeTransforms(c.node);
		}
	}
}

void DropSlots() {
	for (Copy& c : State().slots) {
		Drop(c);
	}
}

UInt32 SlotsShown() {
	UInt32 n = 0;
	for (const Copy& c : State().slots) {
		n += c.node != nullptr ? 1 : 0;
	}
	return n;
}

bool ShowBottle(const BenchModel& m, UInt32 potionForm, const char*& why) {
	SceneState& s = State();
	Drop(s.bottle);
	NiTransform t;
	t.rot = NiMatrix33::Identity();
	t.pos = NiPoint3{m.bowl.axisX, m.bowl.axisY, m.bowl.floorZ};
	t.scale = 1.0f;
	NiAVObject* const copy = HangCopy(m.root, ModelPath(potionForm), t, why);
	if (copy == nullptr) {
		return false;
	}
	s.bottle.node = copy;
	s.bottle.form = Read(potionForm + addr::kFormIdOffset);
	return true;
}

void PlaceBottle(const BenchModel& m, float seconds, float riseSeconds, float unitsPerMetre) {
	Copy& b = State().bottle;
	if (b.node == nullptr || b.node->parent != m.root) {
		return;
	}
	const float z = alchemy::BottleRise(m.bowl, seconds, riseSeconds, unitsPerMetre, m.root->worldTransform.scale);
	if (b.node->localTransform.pos.z != z) {
		b.node->localTransform.pos.z = z;
		UpdateNodeTransforms(b.node);
	}
}

void DropBottle() { Drop(State().bottle); }

bool BottleWorld(NiPoint3& out) {
	const Copy& b = State().bottle;
	if (b.node == nullptr) {
		return false;
	}
	out = b.node->worldTransform.pos;
	return true;
}

bool TakePestle(const BenchModel& m, const char*& why) {
	SceneState& s = State();
	if (m.pestleShape == nullptr) {
		why = "the model has no pestle of its own";
		return false;
	}
	PutPestleBack();
	NiAVObject* const copy = CloneNode(m.pestleShape);
	if (copy == nullptr) {
		why = "the clone was not made";
		return false;
	}
	HoldNode(copy);
	copy->flags = static_cast<UInt16>(copy->flags & ~kAppCulledBit);
	AddChildNode(m.root, copy);
	if (!SettleNewNode(copy)) {
		RemoveChildNode(m.root, copy);
		ReleaseNode(copy);
		why = "the scene's updates are not as read";
		return false;
	}
	s.pestleWasCulled = (m.pestleShape->flags & kAppCulledBit) != 0;
	HoldNode(m.pestleShape);  // OBVR's reference: the shape outlives a mortar unloaded meanwhile
	m.pestleShape->flags = static_cast<UInt16>(m.pestleShape->flags | kAppCulledBit);
	s.pestleHidden = m.pestleShape;
	s.pestleCopy = copy;
	if (Budget()) {
		const NiTransform& t = m.pestleShape->localTransform;
		OBVR_LOG("Alchemy bench: the pestle taken - the model's own (%s, local %.2f %.2f %.2f scale %.2f) hidden, a "
		         "clone in the hand",
		         NiClassNameOf(m.pestleShape), static_cast<double>(t.pos.x), static_cast<double>(t.pos.y),
		         static_cast<double>(t.pos.z), static_cast<double>(t.scale));
	}
	return true;
}

void PlacePestle(const BenchModel& m, const NiMatrix33& handRot, const NiPoint3& grip, NiPoint3& tipWorld) {
	SceneState& s = State();
	NiAVObject* const copy = s.pestleCopy;
	if (copy == nullptr || copy->parent != m.root) {
		return;
	}
	static const NiMatrix33 kTurn = alchemy::TurnOntoY(alchemy::Unit(alchemy::kPestleTop - alchemy::kPestleTip));
	const NiTransform& root = m.root->worldTransform;
	const float scale = root.scale > 0.0f ? root.scale : 1.0f;
	BonePose world;
	world.rot = handRot * kTurn;
	world.pos = grip - world.rot * alchemy::PestleGripLocal() * scale;
	const BonePose local = LocalUnderParent(root.rot, root.pos, scale, world);
	copy->localTransform.rot = local.rot;
	copy->localTransform.pos = local.pos;
	copy->localTransform.scale = 1.0f;
	UpdateNodeTransforms(copy);
	tipWorld = world.pos + world.rot * alchemy::kPestleTip * scale;
}

NiPoint3 PestleGripWorld(const BenchModel& m) {
	const NiTransform& w = m.root->worldTransform;
	return w.pos + w.rot * alchemy::PestleGripLocal() * w.scale;
}

void PutPestleBack() {
	SceneState& s = State();
	if (s.pestleHidden != nullptr) {
		if (!s.pestleWasCulled) {
			s.pestleHidden->flags = static_cast<UInt16>(s.pestleHidden->flags & ~kAppCulledBit);
		}
		ReleaseNode(s.pestleHidden);
	}
	s.pestleHidden = nullptr;
	if (s.pestleCopy != nullptr) {
		Copy c;
		c.node = s.pestleCopy;
		Drop(c);
		s.pestleCopy = nullptr;
		if (Budget()) {
			OBVR_LOG("Alchemy bench: the pestle put back in the bowl");
		}
	}
}

bool PestleHeld() { return State().pestleCopy != nullptr; }

void ProbeSplit(const BenchModel& m) {
	NiAVObject* shapes[2] = {nullptr, nullptr};
	const UInt32 n = Shapes(m.root, shapes);
	if (n != 1) {
		OBVR_LOG("Alchemy bench: split probe - the mortar %08X has %u shapes, not one", m.formId, n);
		return;
	}
	NiAVObject* const clone = CloneNode(shapes[0]);
	if (clone == nullptr) {
		OBVR_LOG("Alchemy bench: split probe - the clone was not made");
		return;
	}
	HoldNode(clone);
	constexpr UInt32 kGeometryData = 0xB4;  // NiGeometry's data (game/NearbyItems.cpp)
	const UInt32 original = Read(reinterpret_cast<UInt32>(shapes[0]) + kGeometryData);
	const UInt32 copied = Read(reinterpret_cast<UInt32>(clone) + kGeometryData);
	const auto vertices = [](UInt32 data) {
		return mem::LooksLikeObjectAddress(data) ? *reinterpret_cast<const UInt16*>(data + 0x08) : 0;
	};
	OBVR_LOG("Alchemy bench: split probe - the mortar %08X's one shape %s, its data %08X (%s, %u vertices); the "
	         "clone's data %08X (%s, %u vertices): %s",
	         m.formId, NiClassNameOf(shapes[0]), original, NiClassNameOf(reinterpret_cast<const void*>(original)),
	         vertices(original), copied, NiClassNameOf(reinterpret_cast<const void*>(copied)), vertices(copied),
	         original == copied ? "SHARED - collapsing a piece in the clone would cut the world's mortar too"
	                            : "its own - a piece can be collapsed in the clone alone");
	ReleaseNode(clone);
}

void DropAll() {
	PutPestleBack();
	DropSlots();
	DropBottle();
}

}  // namespace obvr::game::alchemy_scene
