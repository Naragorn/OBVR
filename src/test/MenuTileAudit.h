#pragma once
#include "core/AddressSpace.h"
#include "core/Log.h"
#include "game/GameAddresses.h"
#include "game/GameTypes.h"
namespace obvr::test {
// Read-only Tile/NiTListBase layouts from llde/xOBSE GameTiles.h / NiTypes.h.
inline UInt32 TileWord(UInt32 base,unsigned offset) {return *reinterpret_cast<const UInt32*>(base+offset);}
inline float TileNumber(UInt32 tile,unsigned trait,float fallback=0) {
 if(!mem::LooksLikeObjectAddress(tile)) return fallback;
 unsigned budget=256;
 for(UInt32 list=TileWord(tile,0x18);mem::LooksLikeObjectAddress(list)&&budget--;list=TileWord(list,0)) {
  const UInt32 value=TileWord(list,8);
  if(mem::LooksLikeObjectAddress(value) && *reinterpret_cast<const UInt16*>(value+0x18)==trait)
   return *reinterpret_cast<const float*>(value+4);
 }
 return fallback;
}
struct MenuTarget {UInt32 tile=0,root=0;float u=0,v=0;};
inline bool TileContains(UInt32 selected,UInt32 target) {
 for(unsigned i=0;i<64 && mem::LooksLikeObjectAddress(selected);++i) {
  if(selected==target) return true;selected=TileWord(selected,0x10);
 }
 return false;
}
inline bool TabName(const char* name) {
 if(!name) return false;
 for(unsigned i=0;i<96 && name[i];++i)
  if(name[i]=='t' && name[i+1]=='a' && name[i+2]=='b') return true;
 return false;
}
inline MenuTarget FindMenuTarget(UInt32 menu,unsigned id,bool entry=false,bool rowsOnly=false) {
 unsigned entryIndex=0;
 MenuTarget result;
 const auto* data=*reinterpret_cast<const UInt32* const*>(addr::kTileMenuArrayData);
 const unsigned count=*reinterpret_cast<const UInt16*>(addr::kTileMenuArrayCount);
 if(!data || menu<0x3E9 || menu-0x3E9>=count) return result;
 const UInt32 root=data[menu-0x3E9];if(!mem::LooksLikeObjectAddress(root)) return result;
 const auto* rootNode=reinterpret_cast<const NiAVObject*>(TileWord(root,0x24));
 if(!rootNode || !(rootNode->worldTransform.pos.x<0 && rootNode->worldTransform.pos.z>0)) return result;
 UInt32 stack[1024]{};unsigned size=0,visited=0;stack[size++]=root;
 while(size && ++visited<=2048) {
  const UInt32 tile=stack[--size];if(!mem::LooksLikeObjectAddress(tile)) continue;
  const float w=TileNumber(tile,0xFCB),h=TileNumber(tile,0xFCA);
  const char* name=reinterpret_cast<const char*>(TileWord(tile,8));
  const auto* shownNode=reinterpret_cast<const NiAVObject*>(TileWord(tile,0x24));
  if(entry && (TileNumber(tile,0xFA1,2)==1 || (shownNode && (shownNode->flags&1)))) continue;
  const bool candidate=entry ? (TileNumber(tile,0xFC9)==2 && TileNumber(tile,0xFA8,-1)>=0 && !TabName(name) && w>(rowsOnly?200:50) && h>10 && h<150) :
   (TileNumber(tile,0xFA8,-1)==id && w>2 && h>2 && TabName(name));
  if(candidate && (!entry || entryIndex++==id)) {
   const auto* node=reinterpret_cast<const NiAVObject*>(TileWord(tile,0x24));
   if(node) {
    result.tile=tile;result.root=root;
    const auto type=reinterpret_cast<UInt32(__thiscall*)(const void*)>(TileWord(TileWord(tile,0),12))(reinterpret_cast<const void*>(tile));
    const float cx=type==0x387?node->worldBound.center.x:node->worldTransform.pos.x+w*.5f;
    const float cy=type==0x387?node->worldBound.center.z:node->worldTransform.pos.z-h*.5f;
    result.u=(cx-rootNode->worldTransform.pos.x)/(-2*rootNode->worldTransform.pos.x);
    result.v=(rootNode->worldTransform.pos.z-cy)/(2*rootNode->worldTransform.pos.z);
    return result;
   }
  }
  unsigned budget=1024;
  for(UInt32 list=TileWord(tile,0x34);mem::LooksLikeObjectAddress(list)&&budget--;list=TileWord(list,0))
   if(size<1024) stack[size++]=TileWord(list,8);
 }
 return result;
}
inline void DumpMenuTiles(UInt32 menu) {
 const auto* data=*reinterpret_cast<const UInt32* const*>(addr::kTileMenuArrayData);
 const unsigned count=*reinterpret_cast<const UInt16*>(addr::kTileMenuArrayCount);
 if(!data || menu<0x3E9 || menu-0x3E9>=count) return;
 const UInt32 root=data[menu-0x3E9];
 if(mem::LooksLikeObjectAddress(root)) {
  const auto* node=reinterpret_cast<const NiAVObject*>(TileWord(root,0x24));
  if(node) OBVR_LOG("VRTEST menu-root menu=%u wh=(%.2f,%.2f) node=(%.2f,%.2f,%.2f)",menu,TileNumber(root,0xFCB),TileNumber(root,0xFCA),node->worldTransform.pos.x,node->worldTransform.pos.y,node->worldTransform.pos.z);
 }
 UInt32 stack[1024]{};unsigned size=0,visited=0;stack[size++]=data[menu-0x3E9];
 while(size && ++visited<=2048) {
  const UInt32 tile=stack[--size];if(!mem::LooksLikeObjectAddress(tile)) continue;
  if(TileNumber(tile,0xFA1,2)==1) continue;
  if(TileNumber(tile,0xFC9)==2) {
   const auto* node=reinterpret_cast<const NiAVObject*>(TileWord(tile,0x24));
   if(node) OBVR_LOG("VRTEST tile menu=%u ptr=%08X name=%s id=%.0f xy=(%.2f,%.2f) wh=(%.2f,%.2f) node=(%.2f,%.2f,%.2f) scale=%.3f",menu,tile,
    reinterpret_cast<const char*>(TileWord(tile,8)),TileNumber(tile,0xFA8,-1),TileNumber(tile,0xFAD),TileNumber(tile,0xFAC),
    TileNumber(tile,0xFCB),TileNumber(tile,0xFCA),node->worldTransform.pos.x,node->worldTransform.pos.y,node->worldTransform.pos.z,node->worldTransform.scale);
  }
  unsigned budget=1024;
  for(UInt32 list=TileWord(tile,0x34);mem::LooksLikeObjectAddress(list)&&budget--;list=TileWord(list,0))
   if(size<1024) stack[size++]=TileWord(list,8);
 }
}
}
