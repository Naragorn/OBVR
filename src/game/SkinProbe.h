#pragma once
#include "core/Types.h"

namespace obvr::game {
// Read-only x86 layout from llde/xOBSE obse/obse/{NiObjects,NiGeometry}.h:
// geometry.skinData B8; instance.data 08 / bones 14; data.boneCount 40 /
// bones 44; Bone stride 4C / weights 44 / numWeights 48; Weight stride 08.
// https://raw.githubusercontent.com/llde/xOBSE/master/obse/obse/NiGeometry.h
// Correction to that header: Bone.numWeights is UInt16, NOT UInt32.
// Oblivion 1.2.0416 NiSkinData vtable A80424 -> method 72EFF0:
// 72F06F movzx eax,word ptr [esi+48h]; 72F0BF advances the bone by 4Ch.
// Save method 72F750 writes two bytes at 72F7FA..72F80C and loops on the
// same word at 72F865. The high word is padding (observed F56D005A).
enum class SkinProbeStatus { Complete, NoSkin, Unreadable, Limit, InvalidWeight };
struct SkinBoneSummary { UInt32 node=0, count=0; float total=0; };
struct SkinSummary {
 SkinProbeStatus status=SkinProbeStatus::Unreadable;
 UInt16 vertices=0;
 UInt32 count=0;
 SkinBoneSummary bones[128]{};
};
inline bool ProbeRangeFits(UInt32 address, UInt32 bytes, UInt32 base, UInt32 size) {
 return bytes && address>=base && address-base<size && bytes<=size-(address-base)
        && bytes-1<=0xFFFFFFFFu-address;
}
template<class Reader> SkinSummary ProbeSkin(UInt32 geometry,const Reader& read,UInt32 remaining=262144) {
 SkinSummary out;
 // Reader receives wide addresses so additions can never wrap into another object.
 const auto field=[&](UInt32 base,UInt32 offset,auto& value) {
  return base && read(static_cast<unsigned long long>(base)+offset,value);
 };
 UInt32 instance=0,data=0,geometryData=0,nodes=0,bones=0;
 if(!field(geometry,0xB8,instance)) return out;
 if(!instance) {out.status=SkinProbeStatus::NoSkin;return out;}
 if(!field(geometry,0xB4,geometryData) || !field(geometryData,8,out.vertices) ||
    !field(instance,8,data) || !field(instance,0x14,nodes) ||
    !field(data,0x40,out.count) || !field(data,0x44,bones)) return out;
 if(!out.vertices || !out.count || out.count>128) {out.status=SkinProbeStatus::Limit;return out;}
 for(UInt32 i=0;i<out.count;++i) {
  auto& b=out.bones[i]; UInt32 weights=0;UInt16 count=0;
  if(!field(nodes,i*4,b.node) || !b.node || !field(bones,i*0x4C+0x44,weights) ||
     !field(bones,i*0x4C+0x48,count)) return out;
  b.count=count;
  if(b.count>out.vertices || b.count>remaining) {out.status=SkinProbeStatus::Limit;return out;}
  remaining-=b.count;
  for(UInt32 j=0;j<b.count;++j) {
   UInt16 vertex=0;float weight=0;
   if(!field(weights,j*8,vertex) || !field(weights,j*8+4,weight)) return out;
   if(vertex>=out.vertices || !(weight>=0 && weight<=1)) {
    out.status=SkinProbeStatus::InvalidWeight;return out;
   }
   b.total+=weight;
  }
 }
 out.status=SkinProbeStatus::Complete;return out;
}
} // namespace obvr::game
