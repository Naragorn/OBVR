#include "vr/HandMode.h"
#include "test/MenuTileAudit.h"
#include "render/GameDevice.h"
#include "test/VRTestRuntime.h"
#include "core/Config.h"
#include "core/Log.h"
#include "core/AddressSpace.h"
#include "obse/PluginInterface.h"
#include "obse/NativeMenuApi.h"
#include "platform/PluginPath.h"
#include "platform/Win32Min.h"
#include "game/GameAddresses.h"
#include "game/MenuType.h"
#include "game/CrosshairTarget.h"
#include "game/NativeMenuPrototype.h"
#include "game/PlayerAim.h"
#include "game/FirstPersonHide.h"
#include "game/GameTypes.h"
#include "render/LayoutProbe.h"
#include "render/InterfaceRenderHook.h"
#include "render/WaterReprojection.h"
#include "render/WaterReflectionBlend.h"
namespace obvr::test {
namespace {
obse::ConsoleApi* console=nullptr;
bool enabled=false,loadRequested=false,started=false,finished=false,allPassed=true;
bool reloadPending=false,reloadDone=false;
unsigned loadedGames=0;
unsigned sectionRequest=0;

UInt32 stage=0,frame=0,checks=0,failures=0,captureMask=0;
UInt32 waterImageMask=0,waterMatrixMask=0,waterReuseMask=0,waterTargetMask[3]{};
UInt32 waterFixedCaptureMask=0,waterNormalProjectionMask=0,waterBlendDrawMask=0,waterDiagnosticDrawMask=0,lastWaterSerial=0;
NiMatrix33 waterCaptureRotation{};bool waterCaptureRotationValid=false;
bool SameRotation(const NiMatrix33& a,const NiMatrix33& b) {
 float error=0;
 for(unsigned row=0;row<3;++row) for(unsigned column=0;column<3;++column) {
  const float delta=a.data[row][column]-b.data[row][column];error+=delta*delta;
 }
 return error<1.0e-6f;
}
UInt32 waterCaptureProjectionSerial[kWaterSweepViews][2]{};
UInt32 waterReflectionRenderSerial[kWaterSweepViews][2]{};
UInt32 waterReflectionReuseSerial[kWaterSweepViews][2]{};
bool waterReported=false;
UInt32 mainNavFirst=0,mainNavSecond=0;
UInt32 menuFrames=0; bool menuCursorPassed=false,menuReopened=false;
Observation sample,baseline;
const char* const names[kCaseCount]={"baseline","head_translation","hand_yaw","tracking_loss","tracking_recovery","ready_weapon",
 "drawn_yaw","drawn_head_translation","drawn_tracking_loss","drawn_recovery"};
const char* const shots[kCaseCount][2]={
 {"OBVR-VRTest-0-L.bmp","OBVR-VRTest-0-R.bmp"},
 {"OBVR-VRTest-1-L.bmp","OBVR-VRTest-1-R.bmp"},
 {"OBVR-VRTest-2-L.bmp","OBVR-VRTest-2-R.bmp"},
 {"OBVR-VRTest-3-L.bmp","OBVR-VRTest-3-R.bmp"},
 {"OBVR-VRTest-4-L.bmp","OBVR-VRTest-4-R.bmp"},
 {"OBVR-VRTest-5-L.bmp","OBVR-VRTest-5-R.bmp"},
 {"OBVR-VRTest-6-L.bmp","OBVR-VRTest-6-R.bmp"},
 {"OBVR-VRTest-7-L.bmp","OBVR-VRTest-7-R.bmp"},
 {"OBVR-VRTest-8-L.bmp","OBVR-VRTest-8-R.bmp"},
 {"OBVR-VRTest-9-L.bmp","OBVR-VRTest-9-R.bmp"}};
void Tick() {
 if(sectionRequest) {
  char command[40];_snprintf(command,sizeof(command),"TapKey %u",58+sectionRequest);sectionRequest=0;
  console->RunScriptLine2(command,nullptr,true);return;
 }

 if(reloadPending) {
  reloadPending=false;
  const bool accepted=console->RunScriptLine2("load OBVR_TestFixture",nullptr,true);
  void* player=*reinterpret_cast<void**>(addr::kPlayerPointer);
  // Reproduce a third-person camera left by death/load; production listener
  // must restore first on the next controllable tick, not test code.
  if(accepted && player) reinterpret_cast<void(__thiscall*)(void*,UInt8)>(addr::kToggleCamera)(player,0);
  reloadDone=accepted;allPassed&=accepted;
  OBVR_LOG("VRTEST reload-request accepted=%u third-person seeded=%u",accepted,accepted&&player);
  return;
 }

 static bool first=true;
 if(first) {first=false;OBVR_LOG("VRTEST main-loop task entered");}
 if(!enabled || finished || loadRequested) return;
 void* manager=*reinterpret_cast<void**>(addr::kInterfaceManagerPointer);
 if(!mem::LooksLikeObjectAddress(reinterpret_cast<UInt32>(manager))) return;
 using Fn=UInt32(__fastcall*)(void*,void*);
 const UInt32 topMenu=reinterpret_cast<Fn>(addr::kGetTopVisibleMenuId)(manager,nullptr);
 if(GetConfig().onboardingShowAtStart && menuFrames>=550) {
  const bool accepted=topMenu==game::kMenuIdLoad;
  allPassed=allPassed && accepted;OBVR_LOG("VRTEST main-menu-accept status=%s",accepted?"pass":"fail");
 } else if(topMenu!=game::kMenuIdMain) return;
 if(GetConfig().onboardingShowAtStart && menuFrames>=300 && !menuReopened) {
  const bool selected=GetConfig().handTracking;
  allPassed=allPassed && selected;
  OBVR_LOG("VRTEST onboarding-choice status=%s",selected?"pass":"fail");
  menuReopened=true;
  const bool opened=console->RunScriptLine2("ShowGenericMenu \"OBVR_Onboarding.xml\"",nullptr,true);
  OBVR_LOG("VRTEST laser-click menu-reopen accepted=%u",opened);
  return;
 }
 if(menuFrames<(GetConfig().onboardingShowAtStart?550u:180u)) return;
 if(GetConfig().onboardingShowAtStart) {
  const bool selected=GetConfig().handTracking;
  allPassed=allPassed && selected;
  OBVR_LOG("VRTEST onboarding-laser status=%s",menuReopened && selected?"pass":"fail");
 }
 SetStartupReplay(false,0);
 loadRequested=true;
 OBVR_LOG("VRTEST main menu confirmed; invoking fixture load");
 const bool accepted=console->RunScriptLine2("load OBVR_TestFixture",nullptr,true);
 OBVR_LOG("VRTEST load requested accepted=%u",accepted?1:0);
}
}
void PrepareMenuRay(vr::HandModeFrame& f) {
 if(!enabled || finished || stage!=kCaseCount || frame<kMenuProbeStart || frame>=kMenuProbeEnd) return;
 const unsigned phase=(frame-kMenuProbeStart)%kMenuSectionFrames,section=(frame-kMenuProbeStart)/kMenuSectionFrames;
 if(phase<60 || phase>=60+5*kMenuTabFrames || !f.menuMode) return;
 const unsigned menus[]={1003,1002,1022,1023};const unsigned tab=(phase-60)/kMenuTabFrames+1;
 const unsigned part=(phase-60)%kMenuTabFrames;
 const bool entry=(part>=100 && part<187) || (part>=210 && part<290);
 const unsigned ordinal=part>=180 && part<187?0:part<180?(part-100)/8:(part-210)/8;
 const auto target=FindMenuTarget(menus[section],entry?ordinal:tab,entry,part>=180 && part<187);if(!target.tile) return;
 const auto& s=GetConfig().hands;
 auto quad=f.menuQuad;vr::openvr::HmdMatrix34 pose{};
 const bool wrist=s.wristMenu && !f.worldMenu && f.inWorld;
 if(wrist) {
  const auto& hand=s.menuOnRight?f.right:f.left;const auto rot=vr::ToMatrix(hand.orientation);
  for(int r=0;r<3;++r) for(int c=0;c<3;++c) pose.m[r][c]=rot.data[r][c];
  pose.m[0][3]=hand.position.x;pose.m[1][3]=hand.position.y;pose.m[2][3]=hand.position.z;
  pose=vr::ComposePose(pose,vr::WristOverlayTransform(s.wristUp,s.wristBack,s.wristTiltDegrees));
  quad=vr::QuadFromPose(pose,s.wristMenuWidth,f.layerPixelsWidth,f.layerPixelsHeight);
 } else {
  const NiPoint3 n{quad.right.y*quad.up.z-quad.right.z*quad.up.y,quad.right.z*quad.up.x-quad.right.x*quad.up.z,quad.right.x*quad.up.y-quad.right.y*quad.up.x};
  pose.m[0][0]=quad.right.x;pose.m[1][0]=quad.right.y;pose.m[2][0]=quad.right.z;
  pose.m[0][1]=quad.up.x;pose.m[1][1]=quad.up.y;pose.m[2][1]=quad.up.z;
  pose.m[0][2]=n.x;pose.m[1][2]=n.y;pose.m[2][2]=n.z;
 }
 if(!quad.valid) return;
 auto& hand=wrist && s.menuOnRight?f.left:f.right;
 const NiPoint3 n{pose.m[0][2],pose.m[1][2],pose.m[2][2]};
 hand.aimPosition=quad.centre+quad.right*((target.u-.5f)*quad.width)+quad.up*((.5f-target.v)*quad.height)+n*.5f;
 hand.aimOrientation=vr::FromOpenVRMatrix(pose.m);hand.aimValid=true;
 const auto relativeRotation=vr::ToMatrix(hand.orientation.Conjugate()*hand.aimOrientation);
 const auto relativePosition=vr::Rotate(hand.orientation.Conjugate(),hand.aimPosition-hand.position);
 for(int r=0;r<3;++r) for(int c=0;c<3;++c) hand.aimRelative.m[r][c]=relativeRotation.data[r][c];
 hand.aimRelative.m[0][3]=relativePosition.x;hand.aimRelative.m[1][3]=relativePosition.y;hand.aimRelative.m[2][3]=relativePosition.z;
 const unsigned t=(phase-60)%kMenuTabFrames;hand.trigger=t>=50 && t<56?1.f:0.f;
 if(t>=180 && t<187) hand.thumbY=-1.f;
}
void ObserveSuccessfulLoad() {if(enabled) ++loadedGames;}
void InstallVRTest(const obse::Interface* api) {
 if(!GetConfig().vrTestSuite) return;
 if(!api->QueryInterface) return;
 console=static_cast<obse::ConsoleApi*>(api->QueryInterface(0));
 auto* tasks=static_cast<obse::TasksApi*>(api->QueryInterface(8));
 if(!console || console->version<2 || !console->RunScriptLine2 || !tasks || !tasks->EnqueueTask ||
    !tasks->EnqueueTask(&Tick)) { OBVR_LOG("VRTEST blocked interfaces"); return; }
 enabled=true;
 OBVR_LOG("VRTEST startup=%s",GetConfig().onboardingShowAtStart?"onboarding":"main-menu");
 SetReplay(true,0);
 SetStartupReplay(GetConfig().onboardingShowAtStart,0);
 OBVR_LOG("VRTEST enabled schema=20 synthetic poses, real engine/render/runtime; fixture=OBVR_TestFixture mode=%s", GetConfig().vrTestWaterOnly?"water":"full");
}
void ObserveMenuCursor(bool hit,float x,float y,float targetX,float targetY) {
 if(!enabled || loadRequested || finished || !hit || !game::NativeSettingsAvailable()) return;
 ++menuFrames;
 if(GetConfig().onboardingShowAtStart) SetStartupReplay(true,menuFrames);
 if(menuFrames==210 || menuFrames==240 || menuFrames==280 || menuFrames==340 || menuFrames==380 || menuFrames==410 || menuFrames==440 || menuFrames==470) {
  const auto* manager=*reinterpret_cast<const UInt8* const*>(addr::kInterfaceManagerPointer);
  if(manager) OBVR_LOG("VRTEST menu-nav frame=%u active=%08X alt=%08X mode=%u",menuFrames,
   *reinterpret_cast<const UInt32*>(manager+addr::kInterfaceActiveTileOffset),
   *reinterpret_cast<const UInt32*>(manager+addr::kInterfaceAltActiveTileOffset),GetConfig().handTracking);
 }
 if(menuFrames==340 || menuFrames==500) {
  char path[512];
  if(platform::BuildGamePath(menuFrames==340?"OBVR-VRTest-onboarding.bmp":"OBVR-VRTest-mainmenu.bmp",path,sizeof(path)))
   OBVR_LOG("VRTEST menu-image frame=%u ok=%u",menuFrames,render::DumpBackBufferBmp(render::GetGameDevice(),path));
 }
 const float dx=x-targetX,dy=y-targetY;
 if(menuFrames>120 && dx*dx+dy*dy<400) menuCursorPassed=true;
 if(menuFrames==410 || menuFrames==440 || menuFrames==470) {
  const auto* manager=*reinterpret_cast<const UInt8* const*>(addr::kInterfaceManagerPointer);
  const UInt32 selected=manager?*reinterpret_cast<const UInt32*>(manager+addr::kInterfaceAltActiveTileOffset):0;
  if(menuFrames==410) mainNavFirst=selected;
  if(menuFrames==440) mainNavSecond=selected;
  if(menuFrames==470 && GetConfig().onboardingShowAtStart) {
   const bool passed=mainNavFirst && mainNavSecond && mainNavFirst!=mainNavSecond && selected==mainNavFirst;
   allPassed=allPassed && passed;OBVR_LOG("VRTEST main-menu-navigation status=%s",passed?"pass":"fail");
  }
 }
 if(menuFrames%30==0) OBVR_LOG("VRTEST menu-cursor frame=%u actual=(%.1f,%.1f) target=(%.1f,%.1f) converged=%u",menuFrames,x,y,targetX,targetY,menuCursorPassed);
 if(menuFrames==180) {
  const int visible=game::HudReticleSourceVisibility();
  allPassed&=visible==0 || visible==-2;
  OBVR_LOG("VRTEST startup-reticle status=%s sourceVisible=%d",(visible==0 || visible==-2)?"pass":"fail",visible);
 }
 if(menuFrames==180) {allPassed=allPassed && menuCursorPassed;OBVR_LOG("VRTEST startup-cursor status=%s",menuCursorPassed?"pass":"fail");}
}
void BeginRenderObservation() { if(enabled && !finished) sample.rendered=true; }
void ObserveHand(bool right,const game::BonePose& hand,const game::BonePose& camera) {
 if(!enabled || finished) return;
 if(right) { sample.right=true;sample.hand=hand;sample.camera=camera; }
 else sample.left=true;
}
void ObserveEye(bool left,void* device) {
 if(!enabled || finished) return;
 sample.eyes|=left?1:2;
 const UInt32 waterBit=started && stage==kCaseCount?WaterCaptureBit(frame,left):0;
 if(waterBit) {
  const UInt32 view=(frame-kWaterSweepStart)/kWaterSweepViewFrames;
  const UInt32 step=(frame-kWaterSweepStart)%kWaterSweepViewFrames;
  char path[512],name[96];
  _snprintf(name,sizeof(name),"OBVR-VRTest-water-view-%u-step-%u-%s.bmp",view,step,left?"L":"R");
  const bool imageOk=platform::BuildGamePath(name,path,sizeof(path)) && render::DumpBackBufferBmp(device,path);
  if(imageOk) waterImageMask|=waterBit;
  render::WaterReflectionTargetSnapshot target{};
  bool targetOk=false;
  if(left) {
   targetOk=render::GetWaterReflectionTargetSnapshot(target);
   for(unsigned slot=0;slot<3;++slot) {
    _snprintf(name,sizeof(name),"OBVR-VRTest-water-target-view-%u-step-%u-slot-%u.bmp",view,step,slot);
    const bool slotOk=targetOk && platform::BuildGamePath(name,path,sizeof(path)) &&
     render::DumpStoredWaterReflectionTarget(device,slot,path);
    if(slotOk) waterTargetMask[slot]|=waterBit;
    targetOk=targetOk && slotOk;
   }
   OBVR_LOG("VRTEST water-target view=%u step=%u ok=%u serial=%u candidates=%u size=%ux%u format=%u viewport=%u,%u,%u,%u textures=%u blend=%u",
    view,step,targetOk,target.serial,target.candidates,target.width,target.height,
    target.format,target.viewportX,target.viewportY,target.viewportWidth,target.viewportHeight,
    render::WaterReflectionTexturesReady(),render::WaterReflectionBlendReady());
  }
  render::WaterReprojectionSnapshot snapshot{};
  const bool expectsMatrix=render::UsesWaterReprojectionShader(GetConfig().waterReflectionMode);
  const bool matrixOk=expectsMatrix && render::GetWaterReprojectionSnapshot(snapshot) && snapshot.serial>lastWaterSerial;
  if(matrixOk) {
   waterMatrixMask|=waterBit;lastWaterSerial=snapshot.serial;
   if(!waterCaptureRotationValid) {waterCaptureRotation=snapshot.capture.rot;waterCaptureRotationValid=true;}
   if(SameRotation(snapshot.capture.rot,waterCaptureRotation)) waterFixedCaptureMask|=waterBit;
   if(std::fabs(snapshot.captureHorizontalScale-1.0f)<0.001f &&
      std::fabs(snapshot.captureVerticalScale-1.0f)<0.001f) waterNormalProjectionMask|=waterBit;
   if(render::WaterReflectionTexturesReady() && render::WaterReflectionBlendReady() &&
      render::WaterReflectionBlendDrawSerial()>0)
    waterBlendDrawMask|=waterBit;
   if(render::WaterReflectionDiagnosticDrawSerial()>0) waterDiagnosticDrawMask|=waterBit;
   const unsigned sampleIndex=step==30?1:0;
   bool reuseOk=false;
   if(left) {
    waterCaptureProjectionSerial[view][sampleIndex]=snapshot.captureProjectionSerial;
    waterReflectionRenderSerial[view][sampleIndex]=snapshot.reflectionRenderSerial;
    waterReflectionReuseSerial[view][sampleIndex]=snapshot.reflectionReuseSerial;
    reuseOk=snapshot.pass==render::WaterStereoPass::First &&
     !snapshot.reusedCaptureProjection && !snapshot.fallback &&
     snapshot.captureProjectionSerial!=0 && snapshot.reflectionRenderSerial!=0 &&
     snapshot.storedWaterDrawCount>0;
   } else {
    reuseOk=snapshot.pass==render::WaterStereoPass::Second &&
     snapshot.reusedCaptureProjection && !snapshot.fallback &&
     snapshot.replayedWaterDrawCount>0 &&
     snapshot.captureProjectionSerial==waterCaptureProjectionSerial[view][sampleIndex] &&
     snapshot.reflectionRenderSerial==waterReflectionRenderSerial[view][sampleIndex] &&
     snapshot.reflectionReuseSerial>waterReflectionReuseSerial[view][sampleIndex];
   }
   if(reuseOk) waterReuseMask|=waterBit;
  }
  OBVR_LOG("VRTEST water-image view=%u step=%u eye=%s image=%u matrix=%u serial=%u captureProjection=%u reflectionRender=%u reflectionReuse=%u pass=%u reused=%u fallback=%u storedDraws=%u replayedDraws=%u live=(%.3f,%.3f,%.3f) capture=(%.3f,%.3f,%.3f)",
   view,step,left?"left":"right",imageOk,matrixOk,snapshot.serial,
   snapshot.captureProjectionSerial,snapshot.reflectionRenderSerial,
   snapshot.reflectionReuseSerial,static_cast<unsigned>(snapshot.pass),
   snapshot.reusedCaptureProjection,snapshot.fallback,
   snapshot.storedWaterDrawCount,snapshot.replayedWaterDrawCount,
   snapshot.live.pos.x,snapshot.live.pos.y,snapshot.live.pos.z,
   snapshot.capture.pos.x,snapshot.capture.pos.y,snapshot.capture.pos.z);
  if(matrixOk) for(unsigned row=0;row<4;++row)
   OBVR_LOG("VRTEST water-matrix view=%u step=%u eye=%s row=%u live=%.6g,%.6g,%.6g,%.6g capture=%.6g,%.6g,%.6g,%.6g",
    view,step,left?"left":"right",row,snapshot.current.m[row][0],snapshot.current.m[row][1],snapshot.current.m[row][2],snapshot.current.m[row][3],
    snapshot.reprojected.m[row][0],snapshot.reprojected.m[row][1],snapshot.reprojected.m[row][2],snapshot.reprojected.m[row][3]);
 } if(started && stage==kCaseCount && frame>=kLeafSweepStart && frame<kLeafSweepEnd && ((frame-kLeafSweepStart)%kLeafSweepViewFrames==0 || (frame-kLeafSweepStart)%kLeafSweepViewFrames==1 || (frame-kLeafSweepStart)%kLeafSweepViewFrames==5 || (frame-kLeafSweepStart)%kLeafSweepViewFrames==20)) {
  char path[512],name[80];_snprintf(name,sizeof(name),"OBVR-VRTest-leaf-view-%u-step-%u-%s.bmp",(frame-kLeafSweepStart)/kLeafSweepViewFrames,(frame-kLeafSweepStart)%kLeafSweepViewFrames,left?"L":"R");
  const bool ok=platform::BuildGamePath(name,path,sizeof(path)) && render::DumpBackBufferBmp(device,path);
  OBVR_LOG("VRTEST leaf-image view=%u step=%u eye=%s ok=%u",(frame-kLeafSweepStart)/kLeafSweepViewFrames,(frame-kLeafSweepStart)%kLeafSweepViewFrames,left?"left":"right",ok);
 }
 if(started && stage<kCaseCount && frame==SettleFrames(stage)) {
  char path[512];
  const bool ok=platform::BuildGamePath(shots[stage][left?0:1],path,sizeof(path)) &&
                render::DumpBackBufferBmp(device,path);
  if(ok) captureMask|=left?1:2;
  OBVR_LOG("VRTEST image case=%s eye=%s ok=%u",names[stage],left?"left":"right",ok?1:0);
 }
}
void ObserveSubmits(int left,int right) {
 if(enabled && !finished) sample.submits=(left==0?1:0)|(right==0?2:0);
}
void FinishFrame(bool world,bool firstPerson,bool activeControls,bool readyIntent,bool menuOnWrist,int overlayType,float overlayWidth) {
 if(!enabled || finished) return;
 if(stage==kCaseCount) {
  const auto* manager=*reinterpret_cast<void* const*>(addr::kInterfaceManagerPointer);
  const UInt32 menu=manager?reinterpret_cast<UInt32(__thiscall*)(const void*)>(addr::kGetTopVisibleMenuId)(manager):0;
  const auto weapon=game::ReadPlayerWeaponState();
  const auto* weaponNode=game::FindFirstPersonNode("Weapon");
  const auto* handNode=game::FindFirstPersonNode("Hand");
  const bool handHidden=handNode && (handNode->flags&1)!=0;
  const bool weaponHidden=weaponNode && (weaponNode->flags&1)!=0;
  const char* check=nullptr;bool ok=false;
  if(frame==80) {check="inventory-b-open";ok=(menu==game::kMenuIdBigFour || menu==game::kMenuIdInventory) && menuOnWrist && overlayType==1 && handHidden && weaponHidden && Distance({overlayWidth,0,0},{GetConfig().hands.wristMenuWidth,0,0})<.001f;}
  if(frame==180) {check="inventory-b-close";ok=world && firstPerson && handNode && !handHidden && !weaponHidden;}
  if(frame==280) {check="inventory-open";ok=(menu==game::kMenuIdBigFour || menu==game::kMenuIdInventory) && menuOnWrist && overlayType==1 && handHidden && weaponHidden && Distance({overlayWidth,0,0},{GetConfig().hands.wristMenuWidth,0,0})<.001f;}
  if(frame==380) {check="inventory-close";ok=world;}
  if(frame==480) {check="pause-open";ok=menu==game::kMenuIdPause && !menuOnWrist && overlayType==0 && handHidden && weaponHidden;}
  if(frame==580) {check="pause-close";ok=world;}
  if(frame==780) {check="weapon-sheath";ok=world && weapon==game::WeaponState::Sheathed;}
  if(frame==980) {check="weapon-draw";ok=world && weapon==game::WeaponState::Drawn;}
  if(frame==1080) {check="obvr-open";ok=game::NativeSettingsOpen();}
  if(frame==1180) {check="obvr-close";ok=!game::NativeSettingsOpen() && world;}
  if(frame==80) {DumpMenuTiles(1002);DumpMenuTiles(1003);DumpMenuTiles(1022);DumpMenuTiles(1023);}
  if(frame==480) DumpMenuTiles(menu);
  if(check) {allPassed&=ok;OBVR_LOG("VRTEST control=%s status=%s menu=%u world=%u weapon=%u overlayType=%d weaponHidden=%u handHidden=%u overlayWidth=%.3f",check,ok?"pass":"fail",menu,world,static_cast<unsigned>(weapon),overlayType,weaponHidden,handHidden,overlayWidth);}
  if(frame>=kLeafSweepStart && frame<kLeafSweepEnd && (frame-kLeafSweepStart)%kLeafSweepViewFrames==0) OBVR_LOG("VRTEST leaf-sweep frame=%u headX=%.2f",frame,CurrentReplay().position.x);
  if(frame==kWaterSweepEnd && !waterReported) {
   waterReported=true;
   const render::WaterReflectionMode waterMode=GetConfig().waterReflectionMode;
   const bool shader=render::UsesWaterReprojectionShader(waterMode);
   const bool reuse=waterMode==render::WaterReflectionMode::CyclopeanCapture;
   const UInt32 expectedMatrixMask=shader?kWaterExpectedMask:0;
   const UInt32 expectedDiagnosticMask=GetConfig().vrTestWaterCoverageDiagnostic?expectedMatrixMask:0;
   const UInt32 expectedReuseMask=reuse?kWaterExpectedMask:0;
   const UInt32 expectedTargetMask=shader?(kWaterExpectedMask & 0x55555555u):0;
   const bool waterOk=waterImageMask==kWaterExpectedMask &&
    waterMatrixMask==expectedMatrixMask && waterReuseMask==expectedReuseMask &&
    waterFixedCaptureMask==expectedMatrixMask &&
    waterNormalProjectionMask==expectedMatrixMask && waterBlendDrawMask==expectedMatrixMask &&
    waterDiagnosticDrawMask==expectedDiagnosticMask;
   const bool targetOk=waterTargetMask[0]==expectedTargetMask &&
    waterTargetMask[1]==expectedTargetMask && waterTargetMask[2]==expectedTargetMask;
   const char* projection=reuse?"capture-reuse":
    (shader?"reprojected":"engine");
   allPassed&=waterOk && targetOk;
   OBVR_LOG("VRTEST water-sweep status=%s projection=%s diagnostic=%u views=%u images=%u matrices=%u imageMask=%08X matrixMask=%08X reuseMask=%08X fixedCaptureMask=%08X normalProjectionMask=%08X blendDrawMask=%08X diagnosticDrawMask=%08X targetMasks=%08X,%08X,%08X targetStatus=%s",
    waterOk?"pass":"fail",projection,GetConfig().vrTestWaterCoverageDiagnostic,kWaterSweepViews,kWaterCaptureCount,
    shader?kWaterCaptureCount:0,waterImageMask,waterMatrixMask,waterReuseMask,
    waterFixedCaptureMask,waterNormalProjectionMask,waterBlendDrawMask,waterDiagnosticDrawMask,
    waterTargetMask[0],waterTargetMask[1],waterTargetMask[2],targetOk?"pass":"fail");
   if(GetConfig().vrTestWaterOnly) {
    finished=true;SetControlReplay(false,0);
    OBVR_LOG("VRTEST finished status=%s cases=0",allPassed?"pass":"fail");
    sample={};return;
   }
  }
  if(frame==1760) reloadPending=true;
  if(frame>1760 && frame<1880 && (loadedGames<2 || !world)) {sample={};return;}
  if(frame==1850) {
   const bool ok=reloadDone && world && firstPerson;allPassed&=ok;
   OBVR_LOG("VRTEST reload-perspective status=%s",ok?"pass":"fail");
  }
  if(frame>=kMenuProbeStart && frame<kMenuProbeEnd) {
   const unsigned phase=(frame-kMenuProbeStart)%kMenuSectionFrames,section=(frame-kMenuProbeStart)/kMenuSectionFrames;
   const unsigned menus[]={1003,1002,1022,1023};
   if(phase==0) sectionRequest=section+1;
   if(phase==40) DumpMenuTiles(menus[section]);
   if(phase>=60 && phase<60+5*kMenuTabFrames && ((phase-60)%kMenuTabFrames==40 || (phase-60)%kMenuTabFrames==80)) {
    const unsigned tab=(phase-60)/kMenuTabFrames+1;const auto target=FindMenuTarget(menus[section],tab);
    const UInt32 selected=manager?*reinterpret_cast<const UInt32*>(static_cast<const UInt8*>(manager)+addr::kInterfaceActiveTileOffset):0;
    const bool alreadySelected=target.tile && (TileNumber(target.tile,0xFA1,2)==1 || TileNumber(target.tile,0xFC9)==1);
    const bool click=(phase-60)%kMenuTabFrames==80;
    const bool ok=menu==1 && target.tile && (click?alreadySelected:(alreadySelected || TileContains(selected,target.tile)));allPassed&=ok;
    OBVR_LOG("VRTEST menu-tab menu=%u tab=%u phase=%s status=%s selected=%u target=%08X hover=%08X uv=(%.3f,%.3f)",menus[section],tab,click?"click":"hover",ok?"pass":"fail",alreadySelected,target.tile,selected,target.u,target.v);
   }
   if(phase>=60 && phase<60+5*kMenuTabFrames) {
    const unsigned part=(phase-60)%kMenuTabFrames;
    if(part==99 || part==209) {
     unsigned count=0;while(count<11 && FindMenuTarget(menus[section],count,true).tile) ++count;
     allPassed&=count<=10;
     OBVR_LOG("VRTEST menu-page menu=%u tab=%u page=%u count=%u",menus[section],(phase-60)/kMenuTabFrames+1,part==99?0:1,count);
    }
    if((part>=100 && part<180 && (part-100)%8==7) || (part>=210 && part<290 && (part-210)%8==7)) {
     const unsigned ordinal=part<180?(part-100)/8:(part-210)/8;
     const auto target=FindMenuTarget(menus[section],ordinal,true);
     if(target.tile) {
      const UInt32 selected=manager?*reinterpret_cast<const UInt32*>(static_cast<const UInt8*>(manager)+addr::kInterfaceActiveTileOffset):0;
      const bool ok=menu==1 && TileContains(selected,target.tile);allPassed&=ok;
      OBVR_LOG("VRTEST menu-entry menu=%u tab=%u page=%u ordinal=%u status=%s target=%08X hover=%08X uv=(%.3f,%.3f)",menus[section],(phase-60)/kMenuTabFrames+1,part<180?0:1,ordinal,ok?"pass":"fail",target.tile,selected,target.u,target.v);
     }
    }
   }
  }
  if(++frame>=kMenuProbeEnd+20) {
   OBVR_LOG("VRTEST live-bindings status=%s",ControllerBindingsComplete()?"pass":"unavailable");
   allPassed&=ControllerBindingsComplete();finished=true;SetControlReplay(false,0);
   OBVR_LOG("VRTEST finished status=%s cases=%u",allPassed?"pass":"fail",kCaseCount);
  } else SetControlReplay(true,frame);
  sample={};return;
 }
 if(stage==5 && frame>=9 && frame<=20)
  OBVR_LOG("VRTEST ready-input frame=%u stick=%u intent=%u keyDown=%u",frame,
   vr::StickClickDown(CurrentReplay().right.buttonsPressed),readyIntent,
   (GetAsyncKeyState(static_cast<int>(GetConfig().handKeys.readyWeapon))&0x8000)!=0);
 sample.world=world;sample.firstPerson=firstPerson;sample.controls=activeControls;
 sample.weaponDrawn=game::ReadPlayerWeaponState()==game::WeaponState::Drawn;
 const auto wrist=[](const char* handName,const char* forearmName) {
  const auto* hand=game::FindFirstPersonNode(handName);
  const auto* arm=game::FindFirstPersonNode(forearmName);
  if(!hand || !arm || hand->parent!=arm || !(arm->worldTransform.scale>0)) return -1.f;
  return Distance(hand->worldTransform.pos,arm->worldTransform.pos)/arm->worldTransform.scale;
 };
 if(stage>=5) {
  sample.rightWrist=wrist("Bip01 R Hand","Bip01 R Forearm");
  sample.leftWrist=wrist("Bip01 L Hand","Bip01 L Forearm");
  const auto* mesh=game::FindFirstPersonNode("Hand");
  const auto* right=game::FindFirstPersonNode("Bip01 R Hand");
  const auto* left=game::FindFirstPersonNode("Bip01 L Hand");
  if(mesh && right && left) {
   sample.handBoundsContainWrists=FixtureHandBoundValid(mesh->worldBound,right->worldTransform.pos,left->worldTransform.pos);
  }
 }
 if(!game::PlayerWorldPosition(sample.player)) sample.world=false;
 if(!started && sample.world) {
  // Production startup policy must establish first person; replay cannot fix it.
  if(!firstPerson) {sample={};return;}
  started=true;OBVR_LOG("VRTEST world ready");
  if(GetConfig().vrTestWaterOnly) {
   stage=kCaseCount;frame=kWaterSweepStart;SetControlReplay(true,frame);
   OBVR_LOG("VRTEST water-only sweep started frame=%u",frame);
   sample={};return;
  }
  SetControlReplay(false,0);
 }
 if(!started) {sample={};return;}
 if(stage==0 && frame==59) baseline=sample;
 if(frame>=SettleFrames(stage)) {
  ++checks;
  if(!CasePasses(stage,sample,baseline,GetConfig().tracker.unitsPerMetre)) ++failures;
 }
 if(++frame>=CaseFrames(stage)) {
  const bool passed=checks==30 && failures==0 && captureMask==3;
  allPassed=allPassed && passed;
  OBVR_LOG("VRTEST case=%s status=%s checks=%u failures=%u images=%u world=%u first=%u right=%u left=%u eyes=%u submits=%u controls=%u drawn=%u",
   names[stage],passed?"pass":"fail",checks,failures,captureMask,sample.world,sample.firstPerson,
   sample.right,sample.left,sample.eyes,sample.submits,sample.controls,sample.weaponDrawn);
  OBVR_LOG("VRTEST measured hand=(%.4f,%.4f,%.4f) camera=(%.4f,%.4f,%.4f) player=(%.4f,%.4f,%.4f)",
   sample.hand.pos.x,sample.hand.pos.y,sample.hand.pos.z,sample.camera.pos.x,sample.camera.pos.y,
   sample.camera.pos.z,sample.player.x,sample.player.y,sample.player.z);
  if(stage>=5) OBVR_LOG("VRTEST wrist case=%s right=%.4f left=%.4f expected=14.776 bounds=%u",names[stage],sample.rightWrist,sample.leftWrist,sample.handBoundsContainWrists);
  const char* meshNames[]={"Hand","Bip01 R Hand","Bip01 L Hand"};
  if(stage>=5) for(const char* nodeName : meshNames) {
   const auto* node=game::FindFirstPersonNode(nodeName);
   if(node) OBVR_LOG("VRTEST mesh case=%s node=%s flags=%u pos=(%.3f,%.3f,%.3f) bound=(%.3f,%.3f,%.3f;%.3f)",
    names[stage],nodeName,node->flags,node->worldTransform.pos.x,node->worldTransform.pos.y,node->worldTransform.pos.z,
    node->worldBound.center.x,node->worldBound.center.y,node->worldBound.center.z,node->worldBound.radius);
  }
  ++stage;frame=0;checks=0;failures=0;captureMask=0;
  SetReplay(true,stage);
  if(stage==kCaseCount) {SetControlReplay(true,0);OBVR_LOG("VRTEST control roundtrip started");}
 }
 SetReplay(true,stage,frame);
 sample={};
}
} // namespace obvr::test
