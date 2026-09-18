// Checks the arithmetic of a blade meeting a body: the blade in the world
// from the hand's pose, the distance from a point to a segment, the strike
// against a bound sphere, the once-per-swing ledger, and which weapon types
// are swung.

#include <cstdio>
#include <limits>

#include "core/Rotation.h"
#include "game/MeleeHit.h"
#include "game/BladeSweep.h"

namespace {

using namespace obvr;
using namespace obvr::game;

int g_failures = 0;

void Check(bool condition, const char* what) {
	std::printf(condition ? "  ok    %s\n" : "  FAIL  %s\n", what);
	if (!condition) {
		++g_failures;
	}
}

bool Near(float a, float b, float eps = 0.01f) { return a - b < eps && b - a < eps; }

bool Near(const NiPoint3& a, const NiPoint3& b, float eps = 0.01f) {
	return Near(a.x, b.x, eps) && Near(a.y, b.y, eps) && Near(a.z, b.z, eps);
}

void TestBladeInWorld() {
	std::printf("The blade in the world\n");
	const NiMatrix33 identity = NiMatrix33::Identity();
	const NiPoint3 eyes{100.0f, 200.0f, 300.0f};

	Blade blade = BladeInWorld(identity, eyes, identity, NiPoint3{20.0f, 30.0f, -10.0f}, 90.0f);
	Check(Near(blade.base, NiPoint3{120.0f, 230.0f, 290.0f}),
	      "an unturned camera puts the hilt at the eyes plus the hand's offset");
	Check(Near(blade.tip, NiPoint3{120.0f, 320.0f, 290.0f}),
	      "and an unturned hand points the blade forward (y) for the reach");

	// The hand turned ninety degrees to the right about the up axis: its
	// forward is now the world's +x.
	const NiMatrix33 handRight = EulerToMatrix(0.0f, 0.0f, -90.0f);
	blade = BladeInWorld(identity, eyes, handRight, NiPoint3{0.0f, 0.0f, 0.0f}, 50.0f);
	const NiPoint3 along = blade.tip - blade.base;
	Check(Near(along.x, 50.0f, 0.05f) || Near(along.x, -50.0f, 0.05f),
	      "a hand turned about the up axis points the blade sideways");
	Check(Near(along.y, 0.0f, 0.05f) && Near(along.z, 0.0f, 0.05f), "and nowhere else");

	// The camera turned instead: the hand's offset and the blade turn with it.
	const NiMatrix33 cameraRight = EulerToMatrix(0.0f, 0.0f, -90.0f);
	blade = BladeInWorld(cameraRight, eyes, identity, NiPoint3{0.0f, 30.0f, 0.0f}, 50.0f);
	const NiPoint3 hilt = blade.base - eyes;
	const NiPoint3 dir = blade.tip - blade.base;
	Check(Near(hilt.y, 0.0f, 0.05f) && (Near(hilt.x, 30.0f, 0.05f) || Near(hilt.x, -30.0f, 0.05f)),
	      "a turned camera carries the hand's offset round");
	Check(Near(dir.y, 0.0f, 0.05f) && Near(dir.z, 0.0f, 0.05f) &&
	          ((hilt.x > 0.0f) == (dir.x > 0.0f)),
	      "and the blade round with it, the same way");

	blade = BladeInWorld(identity, eyes, identity, NiPoint3{0.0f, 0.0f, 0.0f}, 0.0f);
	Check(Near(blade.base, blade.tip), "no reach is a blade of no length");
}

void TestSegmentDistance() {
	std::printf("Point to segment\n");
	const NiPoint3 a{0.0f, 0.0f, 0.0f};
	const NiPoint3 b{10.0f, 0.0f, 0.0f};
	Check(Near(SegmentPointDistance(a, b, NiPoint3{5.0f, 3.0f, 0.0f}), 3.0f),
	      "beside the middle: the perpendicular");
	Check(Near(SegmentPointDistance(a, b, NiPoint3{-4.0f, 3.0f, 0.0f}), 5.0f),
	      "before the start: the distance to the start");
	Check(Near(SegmentPointDistance(a, b, NiPoint3{13.0f, 4.0f, 0.0f}), 5.0f),
	      "past the end: the distance to the end");
	Check(Near(SegmentPointDistance(a, b, NiPoint3{7.0f, 0.0f, 0.0f}), 0.0f), "on it: nothing");
	Check(Near(SegmentPointDistance(a, a, NiPoint3{0.0f, 0.0f, 2.0f}), 2.0f),
	      "a segment of no length is its one point");
}

void TestStrike() {
	std::printf("The strike\n");
	Blade blade;
	blade.base = NiPoint3{0.0f, 0.0f, 100.0f};
	blade.tip = NiPoint3{0.0f, 90.0f, 100.0f};
	// A body sixty units across, its centre forty units ahead of the tip's
	// path, sideways.
	const NiPoint3 centre{40.0f, 50.0f, 100.0f};
	Check(!BladeStrikes(blade, centre, 60.0f, 0.5f, 8.0f),
	      "forty units away with thirty plus eight allowed: a miss");
	Check(BladeStrikes(blade, centre, 60.0f, 0.7f, 0.0f),
	      "forty-two allowed: a strike");
	Check(BladeStrikes(blade, NiPoint3{0.0f, 120.0f, 100.0f}, 60.0f, 0.5f, 0.0f),
	      "thirty past the tip, thirty allowed: a strike at the very end");
	Check(!BladeStrikes(blade, NiPoint3{0.0f, 121.0f, 100.0f}, 60.0f, 0.5f, 0.0f),
	      "one more unit past: a miss");
	Check(BladeStrikes(blade, NiPoint3{0.0f, 45.0f, 100.0f}, 0.0f, 0.7f, 0.0f),
	      "a bound of no radius still takes a blade through its centre");
	Check(!BladeStrikes(blade, NiPoint3{1.0f, 45.0f, 100.0f}, 0.0f, 0.7f, 0.0f),
	      "but nothing beside it");
	Check(BladeStrikes(blade, NiPoint3{5.0f, 45.0f, 100.0f}, 0.0f, 0.7f, 8.0f),
	      "unless the pad allows it");
	Check(!BladeStrikes(blade, NiPoint3{5.0f, 45.0f, 100.0f}, -60.0f, -1.0f, -8.0f),
	      "negative numbers count as zero, not as a strike on everything");
}

void TestLedger() {
	std::printf("Once per swing\n");
	SwingLedger ledger;
	int a = 0, b = 0;
	Check(LedgerAdmits(ledger, 1, &a), "the first body of a swing is admitted");
	Check(!LedgerAdmits(ledger, 1, &a), "the same body again in the same swing is not");
	Check(LedgerAdmits(ledger, 1, &b), "another body in the same swing is");
	Check(LedgerAdmits(ledger, 2, &a), "the next swing starts afresh");
	Check(!LedgerAdmits(ledger, 2, &a), "and remembers its own");

	SwingLedger full;
	int bodies[SwingLedger::kCapacity + 1] = {};
	for (UInt32 at = 0; at < SwingLedger::kCapacity; ++at) {
		LedgerAdmits(full, 7, &bodies[at]);
	}
	Check(!LedgerAdmits(full, 7, &bodies[SwingLedger::kCapacity]),
	      "a swing does not strike a ninth body");
	Check(LedgerAdmits(full, 8, &bodies[SwingLedger::kCapacity]), "the next swing does");
}

void TestWeaponTypes() {
	std::printf("Which weapons are swung\n");
	Check(WeaponIsSwung(static_cast<SInt32>(WeaponTypeCode::None)), "fists are");
	Check(WeaponIsSwung(0) && WeaponIsSwung(1) && WeaponIsSwung(2) && WeaponIsSwung(3),
	      "blades and blunt weapons, one and two handed, are");
	Check(!WeaponIsSwung(static_cast<SInt32>(WeaponTypeCode::Staff)), "a staff is not");
	Check(!WeaponIsSwung(static_cast<SInt32>(WeaponTypeCode::Bow)), "a bow is not");
	Check(!WeaponIsSwung(6) && !WeaponIsSwung(-2), "nor anything unknown");
}

void TestSweep() {
 const Blade left{{-10,-5,0},{-10,5,0}},right{{10,-5,0},{10,5,0}};
 const NiPoint3 centre{0,0,0};
 Check(!BladeStrikes(left,centre,1,1,0) && !BladeStrikes(right,centre,1,1,0),
       "discrete samples both miss the crossed body");
 auto result=SweepBlade(left,right,centre,1);
 Check(result.outcome==SweepOutcome::Hit && result.fraction>0 && result.fraction<1,
       "translation crossing between samples hits");
 Check(SweepBlade(right,left,centre,1).outcome==SweepOutcome::Hit,"reverse traversal hits");
 Check(SweepBlade(left,left,centre,1).outcome==SweepOutcome::Miss,"stationary separated blade misses");
 Check(SweepBlade(left,right,left.base,1).fraction==0,"initial overlap is a contact witness");
 Check(SweepBlade(left,right,right.tip,1).fraction==1,"final overlap is a contact witness");
 Check(SweepBlade(left,right,NiPoint3{0,0,30},1).outcome==SweepOutcome::Miss,"separated path misses");
 Check(SweepBlade(left,right,centre,0,0).outcome==SweepOutcome::Unresolved,
       "exhausted work budget is distinct from miss and hit");
 const Blade pointA{{-5,0,0},{-5,0,0}},pointB{{5,0,0},{5,0,0}};
 Check(SweepBlade(pointA,pointB,centre,0).outcome==SweepOutcome::Hit,"zero-length blade crossing a point");
 Check(SweepBlade(pointA,pointB,NiPoint3{0,1,0},1).outcome==SweepOutcome::Hit,"tangent contact within tolerance");
 const Blade up{{0,0,0},{10,10,0}},down{{0,0,0},{10,-10,0}};
 Check(SweepBlade(up,down,NiPoint3{8,0,0},0.1f).outcome==SweepOutcome::Hit,
       "changing segment direction crosses a target between samples");
 for(int flags=0;flags<8;++flags) {
  const auto target=(flags&1)?right.base:centre;
  const auto query=MotionBladeContact(right,(flags&2)?&left:nullptr,flags&4,target,1,1,0);
  Check((query.outcome==SweepOutcome::Hit)==(bool(flags&1) || (flags&6)==6),
        "current contact is independent of history; crossing requires continuous history");
 }
 for(int flags=0;flags<8;++flags) {
  const auto query=MotionBladeContact(right,&left,true,centre,
                                     (flags&1)?-1:0,(flags&2)?-1:0,(flags&4)?-1:0);
  Check(query.outcome==SweepOutcome::Hit,"negative hit-bound controls clamp to zero on the swept path");
 }
 SwingLedger ledger; int targetId=0;
 const auto first=MotionBladeContact(right,&left,true,centre,1,1,0);
 const auto again=MotionBladeContact(left,&right,true,centre,1,1,0);
 Check(first.outcome==SweepOutcome::Hit && LedgerAdmits(ledger,42,&targetId),"first swept contact enters ledger");
 Check(again.outcome==SweepOutcome::Hit && !LedgerAdmits(ledger,42,&targetId),"returning through same target cannot damage twice");
 Check(LedgerAdmits(ledger,43,&targetId),"next deliberate swing can damage again");
 // Near-tangent motion can exhaust the bounded solver; it must not become a hit.
 const Blade nearA{{-100,1.002f,0},{-100,1.002f,0}},nearB{{100,1.002f,0},{100,1.002f,0}};
 result=SweepBlade(nearA,nearB,centre,1,1000);
 Check(result.outcome==SweepOutcome::Unresolved && result.iterations==64,"hard cap refuses unresolved near miss");
 for(int offset=-8;offset<=8;++offset) for(int z=-4;z<=4;++z) {
  NiPoint3 target{static_cast<float>(offset),0,static_cast<float>(z)};
  const bool expected=z>=-1 && z<=1;
  const auto query=SweepBlade(left,right,target,1.25f);
  Check((query.outcome==SweepOutcome::Hit)==expected,"analytic translation grid has no false hits or missed crossings");
 }
 const NiPoint3 shift{1000000,-2000000,3000000};
 const Blade shiftedLeft{left.base+shift,left.tip+shift},shiftedRight{right.base+shift,right.tip+shift};
 Check(SweepBlade(shiftedLeft,shiftedRight,shift,1).outcome==SweepOutcome::Hit,
       "large world translation preserves the crossing");
 Check(SweepBlade(left,right,centre,10000000).outcome==SweepOutcome::Invalid,"radius upper bound refused");
 const float bad[]={-1,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()};
 for(float r:bad) Check(SweepBlade(left,right,centre,r).outcome==SweepOutcome::Invalid,"invalid radius refused");
 for(int part=0;part<5;++part) for(int axis=0;axis<3;++axis) {
  auto a=left,b=right; auto c=centre;
  NiPoint3* p=part==0?&a.base:part==1?&a.tip:part==2?&b.base:part==3?&b.tip:&c;
  const float nan=std::numeric_limits<float>::quiet_NaN();
  if(axis==0)p->x=nan; if(axis==1)p->y=nan; if(axis==2)p->z=nan;
  Check(SweepBlade(a,b,c,1).outcome==SweepOutcome::Invalid,"every invalid coordinate refused");
 }
 int ids[5]{}; MotionPoseSource source{ids,ids+1,ids+2,ids+3},changed=source; changed.cell=ids+4;
 for(int bits=0;bits<8;++bits) {
  Check(CanSweepMotion(source,1,(bits&1)?changed:source,(bits&2)?2:1,(bits&4)?0.2f:0.01f)==(bits==0),
        "source, swing and frame discontinuities never bridge");
 }
 Check(CanSweepMotion(source,1,source,1,0.1f),"maximum continuous interval accepted");
 const float gaps[]={0,-1,0.10001f,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()};
 for(float dt:gaps) Check(!CanSweepMotion(source,1,source,1,dt),"invalid or long interval rejected");
}

void TestRenderedPose() {
 using namespace obvr::game;
 BonePose pose;
 pose.pos = NiPoint3{10,20,30};
 Blade blade;
 Check(BladeFromPlacedHand(pose,50,blade),"placed pose produces blade");
 Check(blade.base.x==10 && blade.tip.x==60 && blade.tip.y==20,"blade follows calibrated bone X");
 // Rotate the bone X onto Y, as the default calibration does.
 pose.rot.data[0][0]=0; pose.rot.data[1][0]=1; pose.rot.data[0][1]=-1; pose.rot.data[1][1]=0;
 Check(BladeFromPlacedHand(pose,50,blade) && blade.tip.x==10 && blade.tip.y==70,
       "changing visible hand calibration also changes collision direction");
 const float bad[]={0,-1,4096,std::numeric_limits<float>::infinity(),std::numeric_limits<float>::quiet_NaN()};
 for(float reach:bad) Check(!BladeFromPlacedHand(pose,reach,blade),"invalid reach refused");
 for(int axis=0;axis<3;++axis) {
  auto invalid=pose;
  if(axis==0) invalid.pos.x=std::numeric_limits<float>::quiet_NaN();
  if(axis==1) invalid.pos.y=std::numeric_limits<float>::infinity();
  if(axis==2) invalid.pos.z=10000000;
  Check(!BladeFromPlacedHand(invalid,50,blade),"invalid origin refused");
 }
 pose.rot.data[1][0]=0;
 Check(!BladeFromPlacedHand(pose,50,blade),"zero direction refused");
 pose.rot.data[1][0]=2;
 Check(!BladeFromPlacedHand(pose,50,blade),"scaled direction refused");
 pose.rot.data[1][0]=std::numeric_limits<float>::quiet_NaN();
 Check(!BladeFromPlacedHand(pose,50,blade),"nan direction refused");
 RenderPoseSlot<int> slot; int output=42;
 Check(!slot.Take(true,output) && output==0,"no render means no strike");
 slot.Publish(1); Check(slot.Take(true,output) && output==1,"successful placement consumed");
 Check(!slot.Take(true,output),"pose cannot strike twice");
 slot.Publish(2); slot.Clear(); Check(!slot.Take(true,output),"failed/new render clears old pose");
 slot.Publish(3); Check(!slot.Take(false,output) && !slot.Take(true,output),"context veto permanently discards pose");
 slot.Publish(4); slot.Publish(5); Check(slot.Take(true,output) && output==5,"latest placement supersedes prior pass");
 int ids[8]{};
 MotionPoseSource source{&ids[0],&ids[1],&ids[2],&ids[3]};
 for(int mask=0;mask<16;++mask) {
  MotionPoseSource now{&ids[(mask&1)?4:0],&ids[(mask&2)?5:1],&ids[(mask&4)?6:2],&ids[(mask&8)?7:3]};
  Check(SameMotionSource(source,now)==(mask==0),"equipment/root/player/cell changes veto captured pose");
 }
 source.weapon=nullptr; Check(SameMotionSource(source,source),"fists remain valid");
 for(int part=0;part<3;++part) {
  auto invalid=source;
  if(part==0) invalid.player=nullptr;
  if(part==1) invalid.root=nullptr;
  if(part==2) invalid.cell=nullptr;
  Check(!SameMotionSource(invalid,invalid),"missing source refused");
 }
}

}  // namespace

int main() {
	TestSweep();
	TestRenderedPose();
	TestBladeInWorld();
	TestSegmentDistance();
	TestStrike();
	TestLedger();
	TestWeaponTypes();

	if (g_failures != 0) {
		std::printf("%d check(s) FAILED\n", g_failures);
		return 1;
	}
	std::printf("all checks passed\n");
	return 0;
}
