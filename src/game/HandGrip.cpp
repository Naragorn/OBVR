#include "game/HandGrip.h"

#include <cstdio>
#include <cstring>

#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/FingerTouchLogic.h"
#include "game/FirstPersonArms.h"
#include "game/FirstPersonHide.h"
#include "game/GameAddresses.h"
#include "game/GameCamera.h"
#include "game/GameTypes.h"
#include "game/HandBraceLogic.h"
#include "game/HeldObject.h"
#include "game/SpellOrb.h"
#include "test/HandScriptRuntime.h"

namespace obvr::game {
namespace {

constexpr UInt32 kMaxFingerLinks = 24;

// One hand's fingers while OBVR poses them: the links found under the hand
// bone, the rotations the animation had given them (put back when OBVR lets
// go), and what OBVR last wrote - a link that no longer holds that has been
// written by the animation since, and its rotation is the animation's again.
struct Fingers {
	const NiAVObject* root = nullptr;  // the first-person root they were found under
	NiAVObject* hand = nullptr;
	NiAVObject* links[kMaxFingerLinks] = {};
	NiMatrix33 base[kMaxFingerLinks];
	NiMatrix33 written[kMaxFingerLinks];
	UInt32 count = 0;
	bool found = false;
	FingerPose pose = FingerPose::Animation;
	bool gripReported = false;
	bool trackReported = false;
	bool littleReported = false;
	bool handleReported = false;
	bool fitReported = false;
	// The fitted curls closed to the held thing's surface (FingerTouchLogic.h),
	// worked out once a hold: which hold, whether the chains read, the curls.
	UInt32 touchSerial = 0;
	bool touchRead = false;
	FitCurls touch;
	// The surface the hand braces on (game/HandBraceLogic.h, SetBraceSlab):
	// a slab in the world and how much the hand braces, for the fingers to
	// close on; and the palm's normal in the hand bone's frame, read once a
	// tree from the fingers' own curl (PalmNormalWorld).
	bool braceOn = false;
	float braceWeight = 0.0f;
	HeldShapeInHand braceSlab;
	bool palmRead = false;
	bool palmTried = false;
	NiPoint3 palmNormal{0.0f, 0.0f, 0.0f};
};

Fingers g_fingers[2];

// Whether each hand held an item last frame, for the log.
signed char g_holdsLogged[2] = {-1, -1};
UInt32 g_holdLinesLeft = 8;

bool LooksLikeObject(const void* pointer) {
	return mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(pointer));
}

const char* NameOf(const NiAVObject* node) {
	return LooksLikeObject(node->name) ? node->name : "";
}

bool Same(const NiMatrix33& a, const NiMatrix33& b) { return std::memcmp(&a, &b, sizeof(NiMatrix33)) == 0; }

// Each link's animation rotation: what it holds now, unless that is what
// OBVR wrote last.
void TakeBases(Fingers& f, bool fresh) {
	for (UInt32 i = 0; i < f.count; ++i) {
		if (!LooksLikeObject(f.links[i])) {
			continue;
		}
		const NiMatrix33& now = f.links[i]->localTransform.rot;
		if (fresh || !Same(now, f.written[i])) {
			f.base[i] = now;
		}
	}
}

void GiveBack(Fingers& f) {
	for (UInt32 i = 0; i < f.count; ++i) {
		if (LooksLikeObject(f.links[i]) && Same(f.links[i]->localTransform.rot, f.written[i])) {
			f.links[i]->localTransform.rot = f.base[i];
		}
	}
	if (LooksLikeObject(f.hand)) {
		UpdateNodeTransforms(f.hand);
	}
	f.pose = FingerPose::Animation;
}

void Find(Fingers& f, bool rightHand, const char* handBoneName) {
	f.found = true;
	f.hand = FindFirstPersonNode(handBoneName);
	f.count = f.hand != nullptr ? CollectNodesContaining(f.hand, "Finger", f.links, kMaxFingerLinks) : 0;
	char names[256];
	UInt32 at = 0;
	for (UInt32 i = 0; i < f.count && at + 40 < sizeof(names); ++i) {
		const char* name = NameOf(f.links[i]);
		if (at > 0) {
			names[at++] = ',';
		}
		for (UInt32 c = 0; name[c] != '\0' && c < 32; ++c) {
			names[at++] = name[c];
		}
	}
	names[at] = '\0';
	OBVR_LOG("Hands: the %s hand's fingers - %u links under \"%s\" (%s)", rightHand ? "right" : "left", f.count,
	         handBoneName, names);
}

// The first tracked frame's check that the table and the engine agree: the
// index finger's first link is a constant in both the idle and the fists
// (idle.kf, handtohandidle.kf), so what the animation left there should be
// one of the two, to the table's three decimals.
void ReportTracking(const Fingers& f, bool rightHand) {
	for (UInt32 i = 0; i < f.count; ++i) {
		int finger = 0;
		int link = 0;
		if (!FingerLinkOf(NameOf(f.links[i]), finger, link) || link != 3) {
			continue;
		}
		const NiMatrix33 open = TrackedLinkRotation(rightHand, link, 0.0f);
		const NiMatrix33 fist = TrackedLinkRotation(rightHand, link, 1.0f);
		float offOpen = 0.0f;
		float offFist = 0.0f;
		for (int r = 0; r < 3; ++r) {
			for (int c = 0; c < 3; ++c) {
				const float a = f.base[i].data[r][c];
				const float toOpen = a > open.data[r][c] ? a - open.data[r][c] : open.data[r][c] - a;
				const float toFist = a > fist.data[r][c] ? a - fist.data[r][c] : fist.data[r][c] - a;
				offOpen = toOpen > offOpen ? toOpen : offOpen;
				offFist = toFist > offFist ? toFist : offFist;
			}
		}
		const NiMatrix33& b = f.base[i];
		OBVR_LOG("Hands: the %s fingers follow the controller - \"%s\" from the animation (%.3f %.3f %.3f / "
		         "%.3f %.3f %.3f / %.3f %.3f %.3f), off the table's open hand by %.3f, its fist by %.3f",
		         rightHand ? "right" : "left", NameOf(f.links[i]), static_cast<double>(b.data[0][0]),
		         static_cast<double>(b.data[0][1]), static_cast<double>(b.data[0][2]),
		         static_cast<double>(b.data[1][0]), static_cast<double>(b.data[1][1]),
		         static_cast<double>(b.data[1][2]), static_cast<double>(b.data[2][0]),
		         static_cast<double>(b.data[2][1]), static_cast<double>(b.data[2][2]),
		         static_cast<double>(offOpen), static_cast<double>(offFist));
		return;
	}
	OBVR_LOG("Hands: the %s fingers follow the controller - no index finger link found to compare",
	         rightHand ? "right" : "left");
}

// The little finger's links as OBVR wrote them this frame (the angle about
// z: the open hand's 4 to 30 degrees, the fist's 65 to 102) and whether last
// frame's write was still there - "kept no" means something else wrote the
// link in between, which the animation does each frame.
void ReportLittleFinger(const Fingers& f, bool rightHand, float share, const bool* kept) {
	char text[256];
	UInt32 at = 0;
	for (UInt32 i = 0; i < f.count && at + 64 < sizeof(text); ++i) {
		int finger = 0;
		int link = 0;
		if (!FingerLinkOf(NameOf(f.links[i]), finger, link) || finger != kLittleFinger) {
			continue;
		}
		const int written = std::snprintf(text + at, sizeof(text) - at, "%s\"%s\" %.0f degrees, kept %s",
		                                  at > 0 ? "; " : "", NameOf(f.links[i]),
		                                  static_cast<double>(LinkCurlDegrees(f.written[i])), kept[i] ? "yes" : "no");
		at += written > 0 ? static_cast<UInt32>(written) : 0;
	}
	OBVR_LOG("Hands: the %s little finger curled %.2f - %s", rightHand ? "right" : "left",
	         static_cast<double>(share), at > 0 ? text : "no little finger link found");
}

// A new model: the old links went with the old tree, never written. What has
// been logged once stays logged.
void ForgetForNewModel(Fingers& f, const NiAVObject* root) {
	Fingers fresh;
	fresh.root = root;
	fresh.gripReported = f.gripReported;
	fresh.trackReported = f.trackReported;
	fresh.littleReported = f.littleReported;
	fresh.handleReported = f.handleReported;
	fresh.fitReported = f.fitReported;
	f = fresh;
}

// The first frame of each pose, once per hand: what the fingers do.
// For the fitted pose, curls are the shape's own (where the fingers end up,
// not the first frame's on the way there).
void ReportPoseOnce(Fingers& f, bool rightHand, FingerPose pose, float curlDegrees, const FingerCurls* curls) {
	const char* const side = rightHand ? "right" : "left";
	if (pose == FingerPose::Grip && !f.gripReported) {
		f.gripReported = true;
		OBVR_LOG("Hands: the %s hand closes around what it holds, %.0f degrees a link", side,
		         static_cast<double>(curlDegrees));
	}
	if (pose == FingerPose::Handle && !f.handleReported) {
		f.handleReported = true;
		OBVR_LOG("Hands: the %s hand's fingers close round the handle - the game's own grip (twohandidle.kf), "
		         "%u links", side, f.count);
	}
	if (pose == FingerPose::Fitted && !f.fitReported && curls != nullptr) {
		f.fitReported = true;
		OBVR_LOG("Hands: the %s hand closes to fit the shape of what it holds - curls %.2f %.2f %.2f %.2f %.2f", side,
		         static_cast<double>(curls->curl[0]), static_cast<double>(curls->curl[1]),
		         static_cast<double>(curls->curl[2]), static_cast<double>(curls->curl[3]),
		         static_cast<double>(curls->curl[4]));
	}
	if (pose == FingerPose::Tracked && !f.trackReported) {
		f.trackReported = true;
		ReportTracking(f, rightHand);
	}
}

// How close a finger comes to the thing's surface before it stops: 0.3 units
// (about 4 mm), so it rests on the skin and not a step inside it.
constexpr float kTouchMarginUnits = 0.3f;

// The fingers' chains as this skeleton has them: each link's place in its
// parent, the tip a little short of the last link's length past it (a
// fingertip is about as long as the bone before it; derived, not measured).
bool ChainsOf(const Fingers& f, FingerChain chains[5]) {
	bool have[5][3] = {};
	for (UInt32 i = 0; i < f.count; ++i) {
		int finger = 0;
		int link = 0;
		if (!LooksLikeObject(f.links[i]) || !FingerLinkOf(NameOf(f.links[i]), finger, link)) {
			continue;
		}
		const int k = link - finger * 3;
		chains[finger].linkPos[k] = f.links[i]->localTransform.pos;
		have[finger][k] = true;
	}
	for (int finger = 0; finger < 5; ++finger) {
		if (!have[finger][0] || !have[finger][1] || !have[finger][2]) {
			return false;
		}
		chains[finger].tipLength = 0.8f * math::Sqrt(chains[finger].linkPos[2].LengthSquared());
	}
	return true;
}

// The fitted curls brought to the held thing's surface, worked out once a
// hold; `aim` becomes where the fingers end up, `onWay` this frame's share
// of the way there as the thing floats in.
void TouchFittedCurls(Fingers& f, bool rightHand, FitCurls& aim, FitCurls& onWay) {
	HeldShapeInHand shape;
	UInt32 serial = 0;
	float floated = 0.0f;
	if (!HeldObjectShapeInHand(rightHand, shape, serial, floated) || !LooksLikeObject(f.hand)) {
		return;
	}
	if (f.touchSerial != serial) {
		f.touchSerial = serial;
		FingerChain chains[5];
		f.touchRead = ChainsOf(f, chains);
		const float scale = f.hand->worldTransform.scale > 0.0f ? f.hand->worldTransform.scale : 1.0f;
		shape.centre = shape.centre * (1.0f / scale);
		for (int k = 0; k < 3; ++k) {
			shape.half[k] /= scale;
		}
		f.touch = aim;
		for (int i = 0; f.touchRead && i < 5; ++i) {
			f.touch.curl[i] = TouchCurl(rightHand, i, chains[i], shape, kTouchMarginUnits, aim.curl[i]);
		}
		OBVR_LOG("Hands: the %s fingers close till they touch it - curls %.2f %.2f %.2f %.2f %.2f (the size's guess "
		         "%.2f %.2f %.2f %.2f %.2f)%s", rightHand ? "right" : "left", static_cast<double>(f.touch.curl[0]),
		         static_cast<double>(f.touch.curl[1]), static_cast<double>(f.touch.curl[2]),
		         static_cast<double>(f.touch.curl[3]), static_cast<double>(f.touch.curl[4]),
		         static_cast<double>(aim.curl[0]), static_cast<double>(aim.curl[1]), static_cast<double>(aim.curl[2]),
		         static_cast<double>(aim.curl[3]), static_cast<double>(aim.curl[4]),
		         f.touchRead ? "" : " - the finger bones did not read, the guess kept");
	}
	if (f.touchRead) {
		aim = f.touch;
		onWay = CurlsOnTheWay(aim, floated);
	}
}

// A finger's points are held this far off the slab: about half a finger's
// thickness, so it rests on the surface rather than in it.
constexpr float kBraceTouchMarginUnits = 0.6f;

// The tracked curls braced on the slab (SetBraceSlab): each finger closed
// from open until it touches it, drawn towards that by the brace's weight.
// False, nothing written, while the hand does not brace or its chains do not
// read.
bool BraceCurls(const Fingers& f, bool rightHand, const FingerCurls& in, FingerCurls& out) {
	if (!f.braceOn || !(f.braceWeight > 0.0f) || !LooksLikeObject(f.hand)) {
		return false;
	}
	FingerChain chains[5];
	if (!ChainsOf(f, chains)) {
		return false;
	}
	const NiTransform& bone = f.hand->worldTransform;
	const HeldShapeInHand slab = SlabInHandBone(f.braceSlab, bone.rot, bone.pos, bone.scale);
	out = in;
	out.thumbJoints = false;  // the thumb by its curl, as the fingers
	float touch[5];
	for (int i = 0; i < 5; ++i) {
		touch[i] = TouchCurl(rightHand, i, chains[i], slab, kBraceTouchMarginUnits, -1.0f);
	}
	if (test::HandScriptMarkedThisFrame()) {
		OBVR_LOG("Brace: at the mark %s - the %s fingers meet the surface at curls %.2f %.2f %.2f %.2f %.2f (thumb "
		         "first, -1: not at all)",
		         test::HandScriptMarkName(), rightHand ? "right" : "left", static_cast<double>(touch[0]),
		         static_cast<double>(touch[1]), static_cast<double>(touch[2]), static_cast<double>(touch[3]),
		         static_cast<double>(touch[4]));
	}
	MissedGoWithNeighbours(touch);
	for (int i = 0; i < 5; ++i) {
		out.curl[i] = BracedCurl(in.curl[i], touch[i], touch[i] >= 0.0f, f.braceWeight);
	}
	return true;
}

}  // namespace

void SetBraceSlab(bool rightHand, bool on, const HeldShapeInHand& slabWorld, float weight) {
	Fingers& f = g_fingers[rightHand ? 0 : 1];
	f.braceOn = on;
	f.braceWeight = on ? weight : 0.0f;
	if (on) {
		f.braceSlab = slabWorld;
	}
}

bool PalmNormalWorld(bool rightHand, NiPoint3& out) {
	Fingers& f = g_fingers[rightHand ? 0 : 1];
	if (!f.found || f.root != FirstPersonArmsNode() || !LooksLikeObject(f.hand)) {
		return false;
	}
	if (!f.palmTried) {
		// The way the middle finger sets out as it closes (PalmWayFromCurl).
		f.palmTried = true;
		FingerChain chains[5];
		if (ChainsOf(f, chains)) {
			f.palmRead = PalmWayFromCurl(rightHand, 2, chains[2], f.palmNormal);
			OBVR_LOG("Hands: the %s palm faces %.2f %.2f %.2f in its hand bone's frame (from the middle finger's "
			         "curl)%s",
			         rightHand ? "right" : "left", static_cast<double>(f.palmNormal.x),
			         static_cast<double>(f.palmNormal.y), static_cast<double>(f.palmNormal.z),
			         f.palmRead ? "" : " - not read, the hand does not brace");
		}
	}
	if (!f.palmRead) {
		return false;
	}
	out = Unit3(f.hand->worldTransform.rot * f.palmNormal, NiPoint3{0.0f, 0.0f, 1.0f});
	return true;
}

bool FingersFollowController(bool rightHand) { return g_fingers[rightHand ? 0 : 1].pose == FingerPose::Tracked; }

void ForgetHandGrip() {
	g_fingers[0] = Fingers{};
	g_fingers[1] = Fingers{};
}

void StepHandFingers(bool rightHand, const char* handBoneName, FingerPose pose, float curlDegrees,
                     const FingerCurls* curls, float towardHandle) {
	// Closing round a small thing fitted to its shape: its grip's curls.
	FitCurls fit;
	FitCurls aim;
	FingerCurls fitted;
	FingerCurls aimed;
	pose = FittedOrAsIs(pose, pose == FingerPose::Grip && HeldObjectFitCurls(rightHand, fit, &aim));
	if (pose == FingerPose::Fitted) {
		FingerCurlsOfFit(fit.curl, fitted.curl);
		FingerCurlsOfFit(aim.curl, aimed.curl);
		curls = &fitted;
	}
	if (test::HandScriptMarkedThisFrame()) {
		OBVR_LOG("Hands: at the mark %s - the %s fingers %s", test::HandScriptMarkName(), rightHand ? "right" : "left",
		         FingerPoseWords(pose));
	}
	Fingers& f = g_fingers[rightHand ? 0 : 1];
	NiAVObject* const root = FirstPersonArmsNode();
	if (root == nullptr || f.root != root) {
		ForgetForNewModel(f, root);
		if (root == nullptr) {
			return;
		}
	}
	if (!f.found) {
		Find(f, rightHand, handBoneName);
	}
	// The animation's fingers on their way to a handle are written too.
	if (pose == FingerPose::Animation && !(towardHandle > 0.0f)) {
		if (f.pose != FingerPose::Animation) {
			GiveBack(f);
		}
		return;
	}
	if (f.count == 0) {
		return;
	}
	if (pose == FingerPose::Fitted) {
		TouchFittedCurls(f, rightHand, aim, fit);
		FingerCurlsOfFit(fit.curl, fitted.curl);
		FingerCurlsOfFit(aim.curl, aimed.curl);
	}
	FingerCurls braced;  // an empty hand braced on a surface (game/HandBraceLogic.h)
	curls = pose == FingerPose::Tracked && curls != nullptr && BraceCurls(f, rightHand, *curls, braced) ? &braced : curls;
	// Before the bases are taken: whether last frame's writes were kept.
	const bool littleDue = curls != nullptr && f.pose == FingerPose::Tracked &&
	                       LittleFingerCheckDue(f.littleReported, pose, curls->curl[kLittleFinger]);
	bool littleKept[kMaxFingerLinks] = {};
	for (UInt32 i = 0; littleDue && i < f.count; ++i) {
		littleKept[i] = LooksLikeObject(f.links[i]) && Same(f.links[i]->localTransform.rot, f.written[i]);
	}
	TakeBases(f, f.pose == FingerPose::Animation);
	ReportPoseOnce(f, rightHand, pose, curlDegrees, pose == FingerPose::Fitted ? &aimed : curls);
	// Written this frame, whichever pose: the next frame keeps its bases.
	f.pose = pose == FingerPose::Animation ? FingerPose::Handle : pose;
	for (UInt32 i = 0; i < f.count; ++i) {
		if (!LooksLikeObject(f.links[i])) {
			continue;
		}
		const char* const name = NameOf(f.links[i]);
		NiMatrix33 rot = f.base[i];
		int finger = 0;
		int link = 0;
		const bool known = FingerLinkOf(name, finger, link);
		if (pose == FingerPose::Grip) {
			rot = CurledAboutZ(f.base[i], FingerCurlDegrees(name, curlDegrees));
		} else if (pose == FingerPose::Tracked || pose == FingerPose::Fitted) {
			if (known && curls != nullptr) {
				rot = TrackedLinkRotation(rightHand, link, LinkShare(*curls, finger, link));
			}
		}
		// Round the handle: the game's own grip (a link it does not know keeps
		// the animation's).
		NiMatrix33 onHandle = f.base[i];
		if (known) {
			HandleLinkRotation(rightHand, link, onHandle);
		}
		if (pose == FingerPose::Handle) {
			rot = onHandle;
		} else if (towardHandle > 0.0f) {
			rot = BlendRotation(rot, onHandle, towardHandle);
		}
		f.links[i]->localTransform.rot = rot;
		f.written[i] = rot;
	}
	UpdateNodeTransforms(f.hand);
	if (littleDue) {
		f.littleReported = true;
		ReportLittleFinger(f, rightHand, curls->curl[kLittleFinger], littleKept);
	}
}

bool FingerJointsWorld(bool rightHand, NiPoint3 (&at)[kFingerLinkCount], bool (&found)[kFingerLinkCount],
                       NiPoint3& wrist) {
	const Fingers& f = g_fingers[rightHand ? 0 : 1];
	for (int k = 0; k < kFingerLinkCount; ++k) {
		found[k] = false;
	}
	if (!f.found || f.root != FirstPersonArmsNode() || !LooksLikeObject(f.hand)) {
		return false;
	}
	wrist = f.hand->worldTransform.pos;
	bool any = false;
	for (UInt32 i = 0; i < f.count && i < kMaxFingerLinks; ++i) {
		int finger = 0;
		int link = 0;
		if (!LooksLikeObject(f.links[i]) || !FingerLinkOf(NameOf(f.links[i]), finger, link) || link < 0 ||
		    link >= kFingerLinkCount) {
			continue;
		}
		at[link] = f.links[i]->worldTransform.pos;
		found[link] = true;
		any = true;
	}
	return any;
}

namespace {

// The hand bone the fingers were found under, while that tree stands.
const NiAVObject* HandBoneFor(bool rightHand, const char* handBoneName) {
	const Fingers& f = g_fingers[rightHand ? 0 : 1];
	NiAVObject* const root = FirstPersonArmsNode();
	return f.found && root != nullptr && f.root == root ? f.hand : FindFirstPersonNode(handBoneName);
}

// What the hand holds (HandChildHoldsItem): the first such child's first
// hung model, its name into `holder`. Unread: no hand, or its child list
// cannot be read.
enum class HeldRead : UInt8 { Nothing, Held, Unread };

HeldRead ReadHeld(const NiAVObject* hand, const char** holder, UInt32* model) {
	if (!LooksLikeObject(hand)) {
		return HeldRead::Unread;
	}
	const UInt8* const bytes = reinterpret_cast<const UInt8*>(hand);
	UInt8* const* const children = *reinterpret_cast<UInt8* const* const*>(bytes + addr::kNiChildrenOffset);
	const UInt16 count = *reinterpret_cast<const UInt16*>(bytes + addr::kNiChildCountOffset);
	if (!LooksLikeObject(children) || count > 64) {
		return HeldRead::Unread;
	}
	for (UInt16 i = 0; i < count; ++i) {
		const NiAVObject* const child = reinterpret_cast<const NiAVObject*>(children[i]);
		if (!LooksLikeObject(child)) {
			continue;
		}
		const char* const name = NameOf(child);
		int finger = 0;
		int link = 0;
		const bool fingerLink = FingerLinkOf(name, finger, link);
		const bool isNode = NiClassIsNode(NiClassNameOf(child));
		const UInt8* const childBytes = reinterpret_cast<const UInt8*>(child);
		UInt8* const* const hung = *reinterpret_cast<UInt8* const* const*>(childBytes + addr::kNiChildrenOffset);
		const UInt16 hungCount = *reinterpret_cast<const UInt16*>(childBytes + addr::kNiChildCountOffset);
		UInt32 first = 0;
		for (UInt16 k = 0; !fingerLink && isNode && LooksLikeObject(hung) && k < hungCount && k < 64; ++k) {
			if (LooksLikeObject(hung[k])) {
				first = reinterpret_cast<UInt32>(hung[k]);
				break;
			}
		}
		if (HandChildHoldsItem(fingerLink, isNode, child->flags, first != 0, IsSpellOrbNode(child))) {
			*holder = name;
			*model = first;
			return HeldRead::Held;
		}
	}
	return HeldRead::Nothing;
}

}  // namespace

bool HandHoldsItem(bool rightHand, const char* handBoneName) {
	const NiAVObject* const hand = HandBoneFor(rightHand, handBoneName);
	if (!LooksLikeObject(hand)) {
		return false;
	}
	const char* holding = nullptr;
	UInt32 model = 0;
	const HeldRead read = ReadHeld(hand, &holding, &model);
	if (read == HeldRead::Unread) {
		return true;  // cannot be told: the animation keeps the fingers
	}
	const signed char now = read == HeldRead::Held ? 1 : 0;
	signed char& logged = g_holdsLogged[rightHand ? 0 : 1];
	if (now != logged && g_holdLinesLeft > 0) {
		--g_holdLinesLeft;
		if (now != 0) {
			OBVR_LOG("Hands: the %s hand holds \"%s\" - its fingers stay as the animation has them",
			         rightHand ? "right" : "left", holding);
		} else {
			OBVR_LOG("Hands: the %s hand holds nothing of its own", rightHand ? "right" : "left");
		}
		logged = now;
	}
	return now != 0;
}

UInt32 HandHungItem(bool rightHand, const char* handBoneName, const char** holder) {
	const char* name = nullptr;
	UInt32 model = 0;
	const bool held = ReadHeld(HandBoneFor(rightHand, handBoneName), &name, &model) == HeldRead::Held;
	if (holder != nullptr) {
		*holder = held ? name : nullptr;
	}
	return held ? model : 0;
}

}  // namespace obvr::game
