#pragma once
#include "vr/OpenVRTypes.h"
#include "vr/HandInput.h"
namespace obvr::vr {
// The legacy Axis0 mask is ambiguous on Index. A missing/inactive/failed
// digital action must never manufacture a stick press.
inline UInt64 WithPhysicalStickClick(UInt64 mask,bool success,bool active,bool pressed) {
 const UInt64 bit=1ull<<openvr::kButtonIndexJoystick;
 return (mask & ~bit) | ((success && active && pressed)?bit:0);
}
namespace input {
// openvr_capi.h IVRInput_011, natural Windows alignment (not pack(4)).
struct DigitalData {bool active;UInt64 origin;bool state,changed;float time;};
struct AnalogData {bool active;UInt64 origin;float x,y,z,dx,dy,dz,time;};
static_assert(sizeof(AnalogData)==48,"OpenVR analog action ABI");
struct PoseData {bool active;UInt64 origin;openvr::TrackedDevicePose pose;};
struct SkeletalData {bool active;UInt64 origin;};
struct BoneTransform {float position[4];float orientation[4];};
static_assert(sizeof(SkeletalData)==16 && sizeof(BoneTransform)==32,"OpenVR skeleton ABI");
inline bool ApplySkeletalWrist(HandPose& hand,bool success,const PoseData& base,const BoneTransform& wrist) {
 hand.wristValid=false;
 if(!success || !hand.valid || !hand.indexController || !base.active || !base.pose.poseIsValid || !base.pose.deviceIsConnected) return false;
 const auto& m=base.pose.deviceToAbsoluteTracking.m;
 for(int r=0;r<3;++r) {
  if(!(wrist.position[r]>-1 && wrist.position[r]<1)) return false;
  for(int c=0;c<4;++c) if(!(m[r][c]>-10000 && m[r][c]<10000)) return false;
 }
 NiPoint3 point{
  m[0][3]+m[0][0]*wrist.position[0]+m[0][1]*wrist.position[1]+m[0][2]*wrist.position[2],
  m[1][3]+m[1][0]*wrist.position[0]+m[1][1]*wrist.position[1]+m[1][2]*wrist.position[2],
  m[2][3]+m[2][0]*wrist.position[0]+m[2][1]*wrist.position[1]+m[2][2]*wrist.position[2]};
 if(!((point-hand.position).LengthSquared()<.25f)) return false;
 hand.wristPosition=point;hand.wristValid=true;return true;
}

static_assert(sizeof(PoseData)==96,"OpenVR pose action ABI");
inline void ApplyAimPose(HandPose& out,bool success,const PoseData& aim) {
 out.aimValid=false;
 if(!success || !out.valid || !aim.active || !aim.pose.poseIsValid || !aim.pose.deviceIsConnected) return;
 out.aimValid=true;out.aimOrientation=FromOpenVRMatrix(aim.pose.deviceToAbsoluteTracking.m);
 out.aimPosition=PositionFromOpenVRMatrix(aim.pose.deviceToAbsoluteTracking.m);
 const auto rotation=ToMatrix(out.orientation.Conjugate()*out.aimOrientation);
 const auto offset=Rotate(out.orientation.Conjugate(),out.aimPosition-out.position);
 for(int r=0;r<3;++r) for(int c=0;c<3;++c) out.aimRelative.m[r][c]=rotation.data[r][c];
 out.aimRelative.m[0][3]=offset.x;out.aimRelative.m[1][3]=offset.y;out.aimRelative.m[2][3]=offset.z;
}
// Attach directly to the runtime's controller-local tip, avoiding a relative
// offset reconstructed from two absolute pose samples taken at different times.
inline bool ApplyComponentTip(HandPose& hand,bool success,const openvr::HmdMatrix34& local) {
 if(!success || !hand.valid || !hand.indexController) return false;
 for(int r=0;r<3;++r) for(int c=0;c<4;++c)
  if(!(local.m[r][c]>-100 && local.m[r][c]<100)) return false;
 for(int a=0;a<3;++a) for(int b=0;b<3;++b) {
  float dot=0;for(int r=0;r<3;++r) dot+=local.m[r][a]*local.m[r][b];
  const float expected=a==b?1.f:0.f;
  if(!(dot>expected-.01f && dot<expected+.01f)) return false;
 }
 const float determinant=local.m[0][0]*(local.m[1][1]*local.m[2][2]-local.m[1][2]*local.m[2][1])-
  local.m[0][1]*(local.m[1][0]*local.m[2][2]-local.m[1][2]*local.m[2][0])+
  local.m[0][2]*(local.m[1][0]*local.m[2][1]-local.m[1][1]*local.m[2][0]);
 if(!(determinant>.99f && determinant<1.01f)) return false;
 hand.aimPosition=hand.position+Rotate(hand.orientation,PositionFromOpenVRMatrix(local.m));
 hand.aimOrientation=hand.orientation*FromOpenVRMatrix(local.m);
 hand.aimRelative=local;hand.aimValid=true;return true;
}
struct ComponentState {openvr::HmdMatrix34 renderModel,local;UInt32 properties;};
struct ComponentMode {bool scrollWheelVisible;};
struct RenderModelsTable {
 void* preceding[13];
 bool(__stdcall* GetComponentStateForDevicePath)(const char*,const char*,UInt64,ComponentMode*,ComponentState*);
};
static_assert(sizeof(ComponentState)==100,"OpenVR render component ABI");
// Keep the interaction ray and compositor-relative transform in agreement.
// Never rotate the raw grip/skeleton pose. Negative pitch points lower in OpenVR.
inline void CalibrateIndexPointer(HandPose& hand,float degrees) {
 if(!hand.valid || !hand.indexController || !(degrees>=-90 && degrees<=90)) return;
 hand.aimOrientation=PointerOrientation(hand)*FromAxisAngle(1,0,0,degrees);
 hand.aimPosition=PointerOrigin(hand);hand.aimValid=true;
 const auto rotation=ToMatrix(hand.orientation.Conjugate()*hand.aimOrientation);
 const auto offset=Rotate(hand.orientation.Conjugate(),hand.aimPosition-hand.position);
 for(int r=0;r<3;++r) for(int c=0;c<3;++c) hand.aimRelative.m[r][c]=rotation.data[r][c];
 hand.aimRelative.m[0][3]=offset.x;hand.aimRelative.m[1][3]=offset.y;hand.aimRelative.m[2][3]=offset.z;
}
inline bool IsIndexController(const char* type,bool success) {
 if(!success || !type) return false;
 const char* name="knuckles";
 for(unsigned i=0;i<9;++i) if(type[i]!=name[i]) return false;
 return true;
}
struct ActionSet {UInt64 set,device,secondary;UInt32 padding;SInt32 priority;};
static_assert(sizeof(DigitalData)==24,"OpenVR digital action ABI");
static_assert(sizeof(ActionSet)==32,"OpenVR active set ABI");
struct Table {
 int(__stdcall* SetManifest)(const char*);
 int(__stdcall* GetSet)(const char*,UInt64*);
 int(__stdcall* GetAction)(const char*,UInt64*);
 int(__stdcall* GetSource)(const char*,UInt64*);
 int(__stdcall* Update)(ActionSet*,UInt32,UInt32);
 int(__stdcall* Digital)(UInt64,DigitalData*,UInt32,UInt64);
 int(__stdcall* Analog)(UInt64,AnalogData*,UInt32,UInt64);
 int(__stdcall* Pose)(UInt64,int,float,PoseData*,UInt32,UInt64);
 void* nextFramePose;
 int(__stdcall* Skeleton)(UInt64,SkeletalData*,UInt32);
 void* slots10to18[9];
 int(__stdcall* Bones)(UInt64,int,int,BoneTransform*,UInt32);
};
enum Action {StickClick,A,B,Grip,Trackpad,Trigger,Stick,Count};
inline const char* ActionName(unsigned i) {
 const char* names[]={"stick_click","a","b","grip","trackpad","trigger","stick"};
 return i<Count?names[i]:"";
}
// Same reader used by runtime and fake-table tests. Every failed/inactive action
// is neutral; pose is independent and must remain usable when buttons fail.
inline int ReadControls(Table* table,const UInt64* handles,bool updated,HandPose& out,UInt32* activeMask=nullptr) {
 if(activeMask) *activeMask=0;
 out.buttonsPressed=0;out.trigger=0;out.thumbX=out.thumbY=0;out.gripForce=0;
 if(!table || !updated || !table->Digital || !table->Analog) return -1;
 int firstError=0;
 const unsigned bits[]={openvr::kButtonIndexJoystick,openvr::kButtonIndexA,
  openvr::kButtonIndexB,openvr::kButtonIndexGrip,openvr::kButtonIndexTrackpad};
 for(unsigned i=0;i<Trigger;++i) {
  DigitalData data{};const int error=table->Digital(handles[i],&data,sizeof(data),0);
  if(error && !firstError) firstError=error;
  if(!error && data.active && activeMask) *activeMask|=1u<<i;
  if(!error && data.active && data.state) out.buttonsPressed|=1ull<<bits[i];
 }
 for(unsigned i=Trigger;i<Count;++i) {
  AnalogData data{};const int error=table->Analog(handles[i],&data,sizeof(data),0);
  if(error && !firstError) firstError=error;
  if(!error && data.active && activeMask) *activeMask|=1u<<i;
  if(!error && data.active) {
   if(i==Trigger) out.trigger=(data.x>=0 && data.x<=1)?data.x:0;
   else {out.thumbX=(data.x>=-1 && data.x<=1)?data.x:0;out.thumbY=(data.y>=-1 && data.y<=1)?data.y:0;}
  }
 }
 out.thumbFromJoystickAxis=true;
 return firstError;
}

}
}
