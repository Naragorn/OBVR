#include <cmath>
#include <cstdio>
#include <initializer_list>
#include "vr/HandMode.h"
#include "game/MenuType.h"
#include "render/OverlayPlacement.h"
using namespace obvr;
using namespace obvr::vr;
int main() {
 unsigned checks=0, failures=0;
 // Every vanilla menu ID, both modes, both menu hands, wrist/classic,
 // different aspects and rotations. A 7x5 grid includes tabs and list edges.
 for(unsigned id=0x3E9;id<=0x41B;++id)
 for(bool full:{false,true}) for(bool wrist:{false,true}) for(bool rightWrist:{false,true})
 for(float aspect:{4.f/3,16.f/9}) for(float yaw:{0.f,45.f}) {
  HandSettings s;s.enabled=full;s.wristMenu=wrist;s.menuOnRight=rightWrist;
  HandModeFrame f;f.headValid=f.cursorValid=f.menuMode=true;f.menusOnly=!full;
  f.inWorld=id!=game::kMenuIdMain && id!=game::kMenuIdLoading;
  f.worldMenu=!game::MenuAllowsWrist(id);f.layerPixelsWidth=1920;f.layerPixelsHeight=1920/aspect;
  f.right.valid=f.left.valid=true;f.right.position={.3f,1.3f,-.4f};f.left.position={-.3f,1.3f,-.4f};
  auto rotation=FromAxisAngle(0,1,0,yaw);f.right.orientation=f.left.orientation=rotation;
  openvr::HmdMatrix34 pose{};auto matrix=ToMatrix(rotation);
  for(int r=0;r<3;++r) for(int c=0;c<3;++c) pose.m[r][c]=matrix.data[r][c];
  pose.m[1][3]=1.4f;pose.m[2][3]=-1.6f;
  const bool onWrist=full&&wrist&&f.inWorld&&!f.worldMenu;
  if(onWrist) {
   auto& hand=rightWrist?f.right:f.left;
   pose.m[0][3]=hand.position.x;pose.m[1][3]=hand.position.y;pose.m[2][3]=hand.position.z;
   pose=ComposePose(pose,WristOverlayTransform(s.wristUp,s.wristBack,s.wristTiltDegrees));
  }
  const auto quad=QuadFromPose(pose,render::OverlayWidth(onWrist,s.wristMenuWidth,1.6f),f.layerPixelsWidth,f.layerPixelsHeight);
  f.menuQuad=quad;
  for(int row=0;row<5;++row) for(int col=0;col<7;++col) {
   auto test=f;HandMode mode;
   const float u=.02f+.96f*col/6,v=.02f+.96f*row/4;
   auto& hand=onWrist&&rightWrist?test.left:test.right;
   const NiPoint3 normal{pose.m[0][2],pose.m[1][2],pose.m[2][2]};
   hand.position=quad.centre+quad.right*((u-.5f)*quad.width)+quad.up*((.5f-v)*quad.height)+normal*.5f;
   hand.orientation=FromOpenVRMatrix(pose.m);
   mode.Update(test,s);auto result=mode.Update(test,s);
   ++checks;
   if(!result.laserHit || std::fabs(result.laserPixelX-u*f.layerPixelsWidth)>.02f || std::fabs(result.laserPixelY-v*f.layerPixelsHeight)>.02f) {if(failures<8) std::printf("miss id=%u full=%u wrist=%u right=%u row=%d col=%d hit=%u pixel=%.1f %.1f wanted=%.1f %.1f\n",id,full,wrist,rightWrist,row,col,result.laserHit,result.laserPixelX,result.laserPixelY,u*f.layerPixelsWidth,v*f.layerPixelsHeight);++failures;}
   hand.trigger=1;result=mode.Update(test,s);++checks;
   if(!result.controls.menuClick || !result.laserHit) {if(failures<8) std::printf("click id=%u full=%u wrist=%u right=%u aspect=%.2f yaw=%.0f row=%d col=%d click=%u hit=%u\n",id,full,wrist,rightWrist,aspect,yaw,row,col,result.controls.menuClick,result.laserHit);++failures;}
   hand.trigger=0;result=mode.Update(test,s);++checks;if(result.controls.menuClick) ++failures;
  }
 }
 std::printf("Menu ray matrix: %u checks, %u failures (geometry/input; not engine XML acceptance)\n",checks,failures);
 return failures?1:0;
}
