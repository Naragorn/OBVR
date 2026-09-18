#pragma once
#include "test/VRTestPlan.h"
namespace obvr::vr {struct HandModeFrame;}
namespace obvr::obse { struct Interface; }
namespace obvr::test {
void PrepareMenuRay(vr::HandModeFrame& frame);
void ObserveSuccessfulLoad();
void InstallVRTest(const obse::Interface* api);
void SetReplay(bool enabled,UInt32 stage,UInt32 frame=0);
bool ReplayActive();
void SetControlReplay(bool active,UInt32 frame);
void SetStartupReplay(bool active,UInt32 frame);
ReplayPose CurrentReplay();
vr::HandPose ReplayHand(bool right);
void ObserveControllerBindings(bool right,bool complete);
bool ControllerBindingsComplete();
void BeginRenderObservation();
void ObserveMenuCursor(bool hit,float x,float y,float targetX,float targetY);
void ObserveHand(bool right,const game::BonePose& hand,const game::BonePose& camera);
void ObserveEye(bool left,void* device);
void ObserveSubmits(int left,int right);
void FinishFrame(bool world,bool firstPerson,bool activeControls,bool readyIntent,bool menuOnWrist,int overlayType,float overlayWidth);
}
