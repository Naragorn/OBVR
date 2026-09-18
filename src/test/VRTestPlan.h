#pragma once
#include "game/BonePin.h"
#include "vr/HandInput.h"
namespace obvr::test {
constexpr UInt32 kMenuProbeStart=1940,kMenuSectionFrames=1700,kMenuTabFrames=300;
constexpr UInt32 kMenuProbeEnd=kMenuProbeStart+4*kMenuSectionFrames;
constexpr UInt32 kCaseCount=10;
constexpr UInt32 kWaterSweepStart=1200, kWaterSweepViews=5, kWaterSweepViewFrames=36;
constexpr UInt32 kWaterSweepEnd=kWaterSweepStart+kWaterSweepViews*kWaterSweepViewFrames;
constexpr UInt32 kWaterCaptureCount=kWaterSweepViews*2*2;
constexpr UInt32 kWaterExpectedMask=(1u<<kWaterCaptureCount)-1u;
inline float WaterSweepYaw(UInt32 frame) {
 if(frame<=kWaterSweepStart) return -60.0f;
 if(frame>=kWaterSweepEnd-1) return 60.0f;
 const float phase=static_cast<float>(frame-kWaterSweepStart) /
                   static_cast<float>(kWaterSweepEnd-kWaterSweepStart-1);
 return -60.0f+120.0f*phase;
}
inline int WaterCapturePhase(UInt32 frame) {
 if(frame<kWaterSweepStart || frame>=kWaterSweepEnd) return -1;
 const UInt32 step=(frame-kWaterSweepStart)%kWaterSweepViewFrames;
 return step==10?0:step==30?1:-1;
}
inline UInt32 WaterCaptureBit(UInt32 frame,bool left) {
 const int phase=WaterCapturePhase(frame);
 if(phase<0) return 0;
 const UInt32 view=(frame-kWaterSweepStart)/kWaterSweepViewFrames;
 return 1u<<(view*4+static_cast<UInt32>(phase)*2+(left?0:1));
}
constexpr UInt32 kLeafSweepStart=1400, kLeafSweepViews=16, kLeafSweepViewFrames=22;
constexpr UInt32 kLeafSweepEnd=kLeafSweepStart+kLeafSweepViews*kLeafSweepViewFrames;
constexpr UInt32 kCaseFrames=90;
inline bool IsLeanCase(UInt32 index) { return index==1 || index==7; }
inline bool IsYawCase(UInt32 index) { return index==2 || index==6; }
inline bool IsLossCase(UInt32 index) { return index==3 || index==8; }
inline UInt32 CaseFrames(UInt32 index) { return index==5?180:kCaseFrames; }
inline UInt32 SettleFrames(UInt32 index) { return CaseFrames(index)-30; }
struct ReplayPose {
 vr::Quaternion head=vr::Quaternion::Identity();
 NiPoint3 position{0,1.6f,0};
 vr::HandPose right, left;
};
inline ReplayPose PoseForCase(UInt32 index, UInt32 frame=0) {
 ReplayPose pose;
 pose.right.valid=true; pose.left.valid=true;
 pose.right.position={0.3f,1.3f,-0.5f}; pose.left.position={-0.3f,1.3f,-0.5f};
 if(IsLeanCase(index)) pose.position.x=0.2f;
 if(IsYawCase(index)) pose.right.orientation=vr::FromAxisAngle(0,1,0,90);
 if(IsLossCase(index)) pose.right.valid=false;
 // A real right-stick click/release goes through the production input path.
 if(index==5 && frame>=10 && frame<16)
  pose.right.buttonsPressed=1ull<<vr::openvr::kButtonIndexJoystick;
 return pose;
}
inline ReplayPose PoseForStartup(UInt32 frame) {
 auto pose=PoseForCase(0);pose.right.position.y=1.45f;
 if(frame>=190 && frame<196) pose.left.thumbX=-1;
 if(frame>=220 && frame<226) pose.right.thumbX=1;
 if((frame>=250 && frame<256) || (frame>=360 && frame<366) || (frame>=510 && frame<516)) pose.right.trigger=1;
 if(frame>=310) pose.right.position.x=0.5f;
 if((frame>=390 && frame<396) || (frame>=420 && frame<426)) pose.right.thumbX=1;
 if(frame>=450 && frame<456) pose.left.thumbX=-1;
 // Main-menu Load tile: independently aim and trigger after stick navigation.
 if(frame>=480) {pose.right.position.x=-0.147f;pose.right.position.y=1.142f;}
 return pose;
}
inline ReplayPose PoseForControlRoundtrip(UInt32 frame) {
 auto pose=PoseForCase(0);
 if(frame>=kWaterSweepStart && frame<kWaterSweepEnd) {
  pose.head=vr::FromAxisAngle(0,1,0,WaterSweepYaw(frame)) *
            vr::FromAxisAngle(1,0,0,-35.0f);
 }
 // Raised left-hand blocking must not prevent sheathing or drawing.
 if(frame>=600 && frame<990) pose.left.position={-.3f,1.65f,-.4f};
 if(frame>=kLeafSweepStart && frame<kLeafSweepEnd) {
  const unsigned view=(frame-kLeafSweepStart)/kLeafSweepViewFrames;
  pose.position.x=(view%2)?1.0f:0.0f;
  pose.head=vr::FromAxisAngle(0,1,0,static_cast<float>(view/2)*45.0f);
 }

 if(frame>=kMenuProbeStart && frame<kMenuProbeEnd && (frame-kMenuProbeStart)%kMenuSectionFrames>=1600 && (frame-kMenuProbeStart)%kMenuSectionFrames<1606)
  pose.left.buttonsPressed=1ull<<vr::openvr::kButtonIndexB;
 if((frame>=20 && frame<26)||(frame>=120 && frame<126)) pose.left.buttonsPressed=1ull<<vr::openvr::kButtonIndexB;
 if((frame>=220 && frame<226)||(frame>=320 && frame<326)) pose.left.buttonsPressed=1ull<<vr::openvr::kButtonIndexJoystick;
 if((frame>=420 && frame<426)||(frame>=520 && frame<526)) pose.right.buttonsPressed=1ull<<vr::openvr::kButtonIndexB;
 if((frame>=620 && frame<626)||(frame>=820 && frame<826)) pose.right.buttonsPressed=1ull<<vr::openvr::kButtonIndexJoystick;
 if((frame>=1020 && frame<1026)||(frame>=1120 && frame<1126))
  pose.left.buttonsPressed=pose.right.buttonsPressed=1ull<<vr::openvr::kButtonIndexJoystick;
 return pose;
}
struct Observation {
 bool world=false,firstPerson=false,rendered=false,right=false,left=false,controls=false,weaponDrawn=false;
 UInt32 eyes=0,submits=0;
 game::BonePose hand,camera;
 NiPoint3 player{0,0,0};
 float rightWrist=-1,leftWrist=-1;
 bool handBoundsContainWrists=false;
};
inline float Distance(const NiPoint3& a,const NiPoint3& b) { return math::Sqrt((a-b).LengthSquared()); }
inline bool FixtureHandBoundValid(const NiBound& bound,const NiPoint3& right,const NiPoint3& left) {
 // Fixture-specific guard against stale skin bounds and unbounded culling bypasses.
 return bound.radius>0 && bound.radius<100 && Distance(bound.center,right)<=bound.radius+1 &&
        Distance(bound.center,left)<=bound.radius+1;
}
inline bool CasePasses(UInt32 index,const Observation& now,const Observation& baseline,float units) {
 const auto finitePoint=[](const NiPoint3& p) {
  return p.x>-10000000 && p.x<10000000 && p.y>-10000000 && p.y<10000000 && p.z>-10000000 && p.z<10000000;
 };
 if(!finitePoint(now.player) || !finitePoint(now.hand.pos) || !finitePoint(now.camera.pos) ||
    !finitePoint(baseline.player) || !finitePoint(baseline.hand.pos) || !finitePoint(baseline.camera.pos) ||
    !(units>0 && units<1000000)) return false;
 if(index>=kCaseCount || !now.world || !now.firstPerson || !now.rendered || now.eyes!=3 || now.submits!=3)
  return false;
 // All drawn-hand phases also require the independent engine joint readback,
 // including tracking loss, where the prior override must have been released.
 if(index>=5 && (!now.weaponDrawn || !now.handBoundsContainWrists || !(now.rightWrist>14.5f && now.rightWrist<15.0f &&
                                      now.leftWrist>14.5f && now.leftWrist<15.0f))) return false;
 if(IsLossCase(index)) return !now.right && !now.left && !now.controls;
 if(!now.right || !now.left || now.controls) return false;
 // Independent fixed replay expectation: don't accept a bone and an alleged
 // camera near the origin simply because they agree with one another.
 if(!(Distance(now.camera.pos,now.player)<300)) return false;
 const NiPoint3 offset{(IsLeanCase(index)?0.1f:0.3f)*units,0.5f*units,-0.3f*units};
 if(!(Distance(now.hand.pos,now.camera.pos+now.camera.rot*offset)<=0.2f)) return false;
 // Hawkhaven fixture's hand-to-forearm joint length is 14.776 model units.
 // Checking the live hierarchy catches a correct hand pose with stretched skin.
 if(index==5) return true;
 if(index==0) return true;
 if(!baseline.right || !baseline.left) return false;
 const auto hand=now.hand.pos-now.player;
 const auto baseHand=baseline.hand.pos-baseline.player;
 if(!(Distance(hand,baseHand)<=0.5f)) return false;
 if(IsLeanCase(index)) {
  const auto moved=(now.camera.pos-now.player)-(baseline.camera.pos-baseline.player);
  return Distance(moved,baseline.camera.rot*NiPoint3{0.2f*units,0,0})<=0.5f;
 }
 if(IsYawCase(index)) {
  const auto before=baseline.hand.rot*NiPoint3{1,0,0},after=now.hand.rot*NiPoint3{1,0,0};
  const float dot=before.x*after.x+before.y*after.y+before.z*after.z;
  return dot>=-0.02f && dot<=0.02f;
 }
 return true;
}
} // namespace obvr::test
