#pragma once
#include "core/Types.h"
#include "core/AtomicFlag.h"
namespace obvr::game {
struct MenuInput {
 UInt32 menu=0; const void* root=nullptr;
 int dx=0,dy=0,scroll=0;
 bool readyWeapon=false,quickMenu=false,togglePov=false;
 bool click=false,accept=false,up=false,down=false,left=false,right=false,escape=false,menuToggle=false;
};
struct CursorCullResult {UInt16 flags;bool owned;};
inline CursorCullResult CursorCull(UInt16 flags,bool hide,bool owned) {
 if(hide) return {static_cast<UInt16>(flags|1),owned || !(flags&1)};
 return {static_cast<UInt16>(owned?flags & ~1u:flags),false};
}
inline int LaserCursorDelta(float current,float target) {
 if(!(current>=-64 && current<=16384 && target>=0 && target<=16384)) return 0;
 const float delta=target-current;return static_cast<int>(delta+(delta>=0?0.5f:-0.5f));
}
inline bool MenuInputMatches(const MenuInput& in,UInt32 menu,const void* root) {
 return menu!=0 && in.menu==menu && in.root==root;
}
inline int MenuActionKey(const MenuInput& in) { return in.escape?1:in.menuToggle?15:in.accept?28:0; }
inline int MenuNavigationKey(const MenuInput& in,bool mainMenu) {
 if(in.up || (mainMenu && in.left)) return 200;
 if(in.down || (mainMenu && in.right)) return 208;
 if(in.left) return 203;
 if(in.right) return 205;
 return 0;
}
// Engine XML direction values differ from the buffered keyboard codes.
inline int MenuNavigationDirection(const MenuInput& in,bool mainMenu) {
 const int key=MenuNavigationKey(in,mainMenu);
 return key==200?4:key==208?3:key==203?1:key==205?2:0;
}
inline MenuInput MergeMenuInput(const MenuInput& old,const MenuInput& next) {
 MenuInput out=next;
 if(old.click) {out.dx=old.dx;out.dy=old.dy;}
 out.click|=old.click;out.accept|=old.accept;out.escape|=old.escape;out.menuToggle|=old.menuToggle;
 out.up|=old.up;out.down|=old.down;out.left|=old.left;out.right|=old.right;
 out.togglePov|=old.togglePov;out.readyWeapon|=old.readyWeapon;out.quickMenu|=old.quickMenu;
 const int a=old.scroll>4?4:old.scroll<-4?-4:old.scroll;
 const int b=next.scroll>4?4:next.scroll<-4?-4:next.scroll;
 out.scroll=a+b;return out;
}
// Render may run more often than input consumption. Preserve pending edges.
class MenuInputMailbox {
public:
 bool Publish(const MenuInput& in) {
  while(!Lock()) {} // Only plain-value copies occur under the lock; no callbacks or waits.
  const bool accepted=!pending || (value.menu==in.menu && value.root==in.root);
  if(accepted) {value=pending?MergeMenuInput(value,in):in;pending=true;}
  Unlock();return accepted;
 }
 bool Take(MenuInput& out) {
  while(!Lock()) {} // Only plain-value copies occur under the lock; no callbacks or waits.
  const bool accepted=pending;out=accepted?value:MenuInput{};pending=false;
  Unlock();return accepted;
 }
private:
 bool Lock() {
#if defined(_MSC_VER)
  return _InterlockedCompareExchange(&locked,1,0)==0;
#else
  long expected=0;return __atomic_compare_exchange_n(&locked,&expected,1,false,__ATOMIC_ACQUIRE,__ATOMIC_RELAXED);
#endif
 }
 void Unlock() {
#if defined(_MSC_VER)
  _InterlockedExchange(&locked,0);
#else
  __atomic_store_n(&locked,0,__ATOMIC_RELEASE);
#endif
 }
 volatile long locked=0;bool pending=false;MenuInput value;
};
} // namespace obvr::game
