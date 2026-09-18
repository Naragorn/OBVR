#include "vr/ControllerActions.h"
#include "test/VRTestRuntime.h"
namespace obvr::test {
namespace { bool active=false,startup=false; UInt32 current=0,currentFrame=0,startupFrame=0; }
namespace {bool bindings[2]={};}
void ObserveControllerBindings(bool right,bool complete) {if(complete) bindings[right?0:1]=true;}
bool ControllerBindingsComplete() {return bindings[0] && bindings[1];}
void SetReplay(bool enabled,UInt32 stage,UInt32 frame) { active=enabled;current=stage<kCaseCount?stage:0;currentFrame=frame; }
bool ReplayActive() { return active; }
void SetStartupReplay(bool enabled,UInt32 frame) {startup=enabled;startupFrame=frame;}
namespace {bool controlReplay=false;UInt32 controlFrame=0;}
void SetControlReplay(bool enabled,UInt32 frame) {controlReplay=enabled;controlFrame=frame;}
ReplayPose CurrentReplay() { return controlReplay?PoseForControlRoundtrip(controlFrame):startup?PoseForStartup(startupFrame):PoseForCase(current,currentFrame); }
namespace {
vr::HandPose replaySource;
int __stdcall ReplayDigital(UInt64 handle,vr::input::DigitalData* data,UInt32,UInt64) {
 const unsigned bits[]={vr::openvr::kButtonIndexJoystick,vr::openvr::kButtonIndexA,vr::openvr::kButtonIndexB,vr::openvr::kButtonIndexGrip,vr::openvr::kButtonIndexTrackpad};
 data->active=true;data->state=vr::ButtonDown(replaySource.buttonsPressed,bits[handle]);return 0;
}
int __stdcall ReplayAnalog(UInt64 handle,vr::input::AnalogData* data,UInt32,UInt64) {
 data->active=true;data->x=handle==vr::input::Trigger?replaySource.trigger:replaySource.thumbX;data->y=replaySource.thumbY;return 0;
}
}
vr::HandPose ReplayHand(bool right) {
 const auto pose=CurrentReplay();replaySource=right?pose.right:pose.left;
 auto result=replaySource;vr::input::Table table{};table.Digital=&ReplayDigital;table.Analog=&ReplayAnalog;
 UInt64 handles[vr::input::Count];for(unsigned i=0;i<vr::input::Count;++i) handles[i]=i;
 vr::input::ReadControls(&table,handles,true,result);return result;
}
}
