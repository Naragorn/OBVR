#include <cstdio>
#include <limits>
#include <initializer_list>
#include "test/VRTestRuntime.h"
using namespace obvr;using namespace obvr::test;
namespace {int failures=0;void Check(bool ok,const char* message){if(!ok){++failures;std::printf("FAIL %s\n",message);}}}
int main(){
 UInt32 waterMask=0;
 Check(WaterSweepYaw(kWaterSweepStart-1)==-60.0f &&
       WaterSweepYaw(kWaterSweepStart)==-60.0f &&
       WaterSweepYaw(kWaterSweepEnd-1)==60.0f &&
       WaterSweepYaw(kWaterSweepEnd)==60.0f,
       "water sweep clamps to its two yaw endpoints");
 float previous=WaterSweepYaw(kWaterSweepStart);
 for(UInt32 frame=kWaterSweepStart+1;frame<kWaterSweepEnd;++frame) {
  const float yaw=WaterSweepYaw(frame);
  Check(yaw>previous && yaw-previous<1.0f,
        "water sweep rotates continuously without a reset-sized jump");
  previous=yaw;
 }
 for(unsigned view=0;view<kWaterSweepViews;++view) {
  const UInt32 start=kWaterSweepStart+view*kWaterSweepViewFrames;
  const auto first=PoseForControlRoundtrip(start),last=PoseForControlRoundtrip(start+kWaterSweepViewFrames-1);
  const auto firstExpected=vr::FromAxisAngle(0,1,0,WaterSweepYaw(start)) * vr::FromAxisAngle(1,0,0,-35.0f);
  const auto lastExpected=vr::FromAxisAngle(0,1,0,WaterSweepYaw(start+kWaterSweepViewFrames-1)) * vr::FromAxisAngle(1,0,0,-35.0f);
  Check(first.head.w==firstExpected.w && first.head.y==firstExpected.y &&
        last.head.w==lastExpected.w && last.head.y==lastExpected.y,
        "water replay follows continuous yaw at both edges of every view");
  for(unsigned step=0;step<kWaterSweepViewFrames;++step) {
   const UInt32 frame=start+step;
   const bool capture=step==10 || step==30;
   Check((WaterCapturePhase(frame)>=0)==capture,"only two moving frames per water view capture");
   for(unsigned left=0;left<2;++left) {
    const UInt32 bit=WaterCaptureBit(frame,left!=0);
    Check((bit!=0)==capture,"water capture bit follows capture phase for both eyes");
    waterMask|=bit;
   }
  }
 }
 Check(waterMask==kWaterExpectedMask && kWaterCaptureCount==20,"five water views require twenty unique eye images and matrices");
 Check(WaterCapturePhase(kWaterSweepStart-1)<0 && WaterCapturePhase(kWaterSweepEnd)<0 &&
       WaterCaptureBit(kWaterSweepStart-1,false)==0 && WaterCaptureBit(kWaterSweepEnd,true)==0,
       "water capture refuses both range boundaries"); for(unsigned f=1000;f<1200;++f) {
  const auto p=PoseForControlRoundtrip(f);
  const bool chord=(f>=1020&&f<1026)||(f>=1120&&f<1126);
  Check(vr::StickClickDown(p.left.buttonsPressed)==chord && vr::StickClickDown(p.right.buttonsPressed)==chord,"OBVR same-chord open/close windows");
 }

 for(unsigned view=0;view<kLeafSweepViews;++view) {
  const auto a=PoseForControlRoundtrip(kLeafSweepStart+kLeafSweepViewFrames*view),b=PoseForControlRoundtrip(kLeafSweepStart+kLeafSweepViewFrames*(view+1)-1);
  Check(a.position.x==static_cast<float>(view%2) && a.position.x==b.position.x,"leaf paired translation windows");
  Check(a.head.w==b.head.w && a.head.y==b.head.y,"leaf heading stays fixed per capture");
  if(view%2) {const auto prev=PoseForControlRoundtrip(kLeafSweepStart+kLeafSweepViewFrames*(view-1));Check(prev.head.w==a.head.w && prev.head.y==a.head.y,"leaf eye-edge sweep compares equal headings");}
 }
 Check(PoseForControlRoundtrip(kLeafSweepStart-1).head.y==0 && PoseForControlRoundtrip(kLeafSweepEnd).head.y==0,"sweep ends before reload and leaves default pose outside");
 Check(kWaterSweepEnd<kLeafSweepStart && kLeafSweepEnd<1760,"water and leaf captures are disjoint and precede reload");
 for(unsigned view=0;view<kLeafSweepViews;++view) {
  const auto actual=PoseForControlRoundtrip(kLeafSweepStart+kLeafSweepViewFrames*view);
  const auto expected=vr::FromAxisAngle(0,1,0,static_cast<float>(view/2)*45.f);
  Check(actual.head.w==expected.w && actual.head.y==expected.y,"eight distinct full-circle headings");
 }
 for(unsigned f=0;f<1000;++f) {
  auto pose=PoseForControlRoundtrip(f);
  Check(vr::ButtonBDown(pose.left.buttonsPressed)==((f>=20&&f<26)||(f>=120&&f<126)),"inventory B open/close windows");
  Check(vr::StickClickDown(pose.left.buttonsPressed)==((f>=220&&f<226)||(f>=320&&f<326)),"same left stick opens/closes inventory");
  Check(vr::ButtonBDown(pose.right.buttonsPressed)==((f>=420&&f<426)||(f>=520&&f<526)),"pause B roundtrip windows");
  Check(vr::StickClickDown(pose.right.buttonsPressed)==((f>=620&&f<626)||(f>=820&&f<826)),"weapon toggle windows");
 }
 for(unsigned f=0;f<580;++f) {
  auto pose=PoseForStartup(f);
  Check(pose.left.thumbX==(((f>=190 && f<196)||(f>=450 && f<456))?-1.f:0.f),"startup left selection range");
  Check(pose.right.thumbX==(((f>=220 && f<226)||(f>=390 && f<396)||(f>=420 && f<426))?1.f:0.f),"startup right selection range");
  Check(pose.right.trigger==(((f>=250 && f<256)||(f>=360 && f<366)||(f>=510 && f<516))?1.f:0.f),"startup confirmation range");
 }

 const NiBound bound{{0,0,0},10};
 Check(FixtureHandBoundValid(bound,{11,0,0},{-11,0,0}),"bound accepts one-unit edge tolerance");
 Check(!FixtureHandBoundValid(bound,{11.1f,0,0},{0,0,0}) &&
       !FixtureHandBoundValid(bound,{0,0,0},{-11.1f,0,0}),"either wrist outside bound fails");
 for(float radius: {0.f,-1.f,100.f,std::numeric_limits<float>::quiet_NaN()})
  Check(!FixtureHandBoundValid({{0,0,0},radius},{0,0,0},{0,0,0}),"empty or unbounded sphere refused");
 Check(!FixtureHandBoundValid({{std::numeric_limits<float>::quiet_NaN(),0,0},10},{0,0,0},{0,0,0}),"nonfinite center refused");
 Observation base;base.world=base.firstPerson=base.rendered=base.right=base.left=true;base.eyes=base.submits=3;
 base.player={100,200,300};base.hand.pos={121,235,279};base.camera.pos={100,200,300};
 Check(CasePasses(0,base,base,70),"valid baseline");
 for(unsigned flags=0;flags<128;++flags){
  auto now=base;now.world=flags&1;now.firstPerson=flags&2;now.rendered=flags&4;
  now.right=flags&8;now.left=flags&16;now.eyes=(flags&32)?3:1;now.submits=(flags&64)?3:1;
  Check(CasePasses(0,now,base,70)==(flags==127),"no missing prerequisite can pass baseline");
 }
 auto lean=base;lean.camera.pos.x+=14;
 Check(CasePasses(1,lean,base,70),"actual 20 cm camera shift with stationary hand passes");
 lean.hand.pos.x+=3.5f;Check(!CasePasses(1,lean,base,70),"known amplified-head drift fails");
 lean=base;Check(!CasePasses(1,lean,base,70),"disabled head translation fails");
 auto yaw=base;yaw.hand.rot.data[0][0]=0;yaw.hand.rot.data[1][0]=1;
 Check(CasePasses(2,yaw,base,70),"actual hand axis rotates ninety degrees");
 Check(!CasePasses(2,base,base,70),"unchanged hand orientation fails yaw case");
 auto lost=base;lost.right=false;lost.left=false;
 Check(CasePasses(3,lost,base,70),"loss without placement or actions passes");
 lost.controls=true;Check(!CasePasses(3,lost,base,70),"actions during tracking loss fail");
 Check(!CasePasses(3,base,base,70),"continued hand placement during loss fails");
 Check(CasePasses(4,base,base,70),"restored hand passes recovery");
 auto missing=base;missing.right=false;
 Check(!CasePasses(4,base,missing,70),"missing baseline cannot validate recovery");
 auto moving=base;moving.player.x+=50;moving.hand.pos.x+=50;moving.camera.pos.x+=50;
 Check(CasePasses(4,moving,base,70),"player translation is removed from relative hand comparison");
 auto nan=base;nan.hand.pos.x=std::numeric_limits<float>::quiet_NaN();
 Check(!CasePasses(0,nan,base,70),"invalid numeric observation never passes");
 Check(!CasePasses(kCaseCount,base,base,70),"unknown case rejected");
 Check(!CasePasses(0,base,base,0),"invalid scale rejected");
 auto origin=base;origin.camera.pos={0,0,0};origin.hand.pos={21,35,-21};
 Check(!CasePasses(0,origin,origin,70),"real-run regression: skeleton parent at origin is not the camera");
 auto wrong=base;wrong.hand.pos.x+=1;
 Check(!CasePasses(0,wrong,base,70),"baseline also checks controller offset, not just placement flags");
 auto ready=base;ready.weaponDrawn=true;ready.rightWrist=ready.leftWrist=14.776f;ready.handBoundsContainWrists=true;
 Check(CasePasses(5,ready,base,70),"readied weapon uses measured engine state");
 for(float length: {-1.f,0.f,14.5f,15.f,100.f,std::numeric_limits<float>::quiet_NaN()}) {
  auto bad=ready;bad.rightWrist=length;Check(!CasePasses(5,bad,base,70),"right wrist length must match fixture");
  bad=ready;bad.leftWrist=length;Check(!CasePasses(5,bad,base,70),"left wrist length must match fixture");
 }
 Check(!CasePasses(5,base,base,70),"sheathed weapon fails ready case");
 ready.controls=true;Check(!CasePasses(5,ready,base,70),"ready must not fire combat controls");
 for(unsigned phase=6;phase<=9;++phase) {
  auto now=base;now.weaponDrawn=true;now.rightWrist=now.leftWrist=14.776f;now.handBoundsContainWrists=true;
  if(phase==6) now.hand.rot=yaw.hand.rot;
  if(phase==7) now.camera.pos.x+=14;
  if(phase==8) now.right=now.left=false;
  Check(CasePasses(phase,now,base,70),"drawn-hand movement, loss and recovery");
  auto bad=now;bad.weaponDrawn=false;Check(!CasePasses(phase,bad,base,70),"drawn phases cannot pass with hidden hands");
  bad=now;bad.handBoundsContainWrists=false;Check(!CasePasses(phase,bad,base,70),"stale skin bounds cannot pass");
  bad=now;bad.leftWrist=40;Check(!CasePasses(phase,bad,base,70),"drawn movement and loss preserve wrist length");
  bad=now;bad.controls=true;Check(!CasePasses(phase,bad,base,70),"drawn phases keep combat controls released");
  if(phase==8){bad=now;bad.left=true;Check(!CasePasses(phase,bad,base,70),"loss must release both placements");}
 }
 for(unsigned phase=0;phase<kCaseCount;++phase) {
  Check(CaseFrames(phase)-SettleFrames(phase)==30,"each phase observes thirty frames");
  for(unsigned frame=0;frame<200;++frame) {
   const auto pose=PoseForCase(phase,frame);
   Check(vr::StickClickDown(pose.right.buttonsPressed)==(phase==5 && frame>=10 && frame<16),
         "only ready phase emits one bounded stick-click pulse");
  }
 }
 SetReplay(false,0);Check(!ReplayActive(),"replay defaults off");
 for(unsigned i=0;i<kCaseCount;++i){SetReplay(true,i);const auto pose=CurrentReplay();
  Check(ReplayActive() && pose.right.valid==(i!=3 && i!=8) && pose.left.valid,"each replay tracking state");
  Check(pose.position.x==((i==1 || i==7)?0.2f:0.0f),"only translation phases move head");
  Check(pose.right.position.x==0.3f && pose.right.trigger==0 && pose.right.buttonsPressed==0,
        "stationary unpressed controller across phases");
 }
 SetReplay(true,999);Check(CurrentReplay().right.valid && CurrentReplay().position.x==0,"invalid stage resets pose");
 SetReplay(false,0);
 if(!failures)std::puts("all VR test-plan checks passed");return failures?1:0;
}
