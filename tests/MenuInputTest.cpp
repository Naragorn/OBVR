#include "game/MenuInput.h"
#include <cstdio>
#include <initializer_list>
#include "vr/ControllerActions.h"
#include "vr/HandInput.h"
using namespace obvr::game;
namespace {
unsigned activeBits=127,pressedBits=31;int errorAt=-1;float analogX=0.75f,analogY=-0.5f;
int __stdcall Digital(UInt64 h,obvr::vr::input::DigitalData* d,UInt32,UInt64) {
 d->active=(activeBits&(1u<<h))!=0;d->state=(pressedBits&(1u<<h))!=0;return errorAt==static_cast<int>(h)?7:0;
}
int __stdcall Analog(UInt64 h,obvr::vr::input::AnalogData* d,UInt32,UInt64) {
 d->active=(activeBits&(1u<<h))!=0;d->x=analogX;d->y=analogY;return errorAt==static_cast<int>(h)?7:0;
}
}
int main() {
 int failures=0;auto check=[&](bool ok){if(!ok) ++failures;};
 for(int flags=0;flags<8;++flags) {
  const auto mask=(1ull<<obvr::vr::openvr::kButtonAxis0)|(1ull<<obvr::vr::openvr::kButtonIndexJoystick);
  const auto result=obvr::vr::WithPhysicalStickClick(mask,flags&1,flags&2,flags&4);
  check(obvr::vr::StickClickDown(result)==(flags==7));
  check((result & (1ull<<obvr::vr::openvr::kButtonAxis0))!=0);
 }
 for(int flags=0;flags<32;++flags) {
  MenuInput in;in.up=flags&1;in.down=flags&2;in.left=flags&4;in.right=flags&8;
  bool main=flags&16;
  const int expected=(in.up||(main&&in.left))?200:(in.down||(main&&in.right))?208:in.left?203:in.right?205:0;
  check(MenuNavigationKey(in,main)==expected);
  check(MenuNavigationDirection(in,main)==(expected==200?4:expected==208?3:expected==203?1:expected==205?2:0));
 }
 using namespace obvr::vr;
 input::Table table{};table.Digital=&Digital;table.Analog=&Analog;
 UInt64 handles[input::Count];for(unsigned i=0;i<input::Count;++i) handles[i]=i;
 const unsigned bits[]={openvr::kButtonIndexJoystick,openvr::kButtonIndexA,openvr::kButtonIndexB,openvr::kButtonIndexGrip,openvr::kButtonIndexTrackpad};
 for(activeBits=0;activeBits<128;++activeBits) for(errorAt=-1;errorAt<7;++errorAt) for(pressedBits=0;pressedBits<32;++pressedBits) {
  HandPose hand;hand.valid=true;hand.position={1,2,3};UInt32 mask=0;
  check(input::ReadControls(&table,handles,true,hand,&mask)==(errorAt<0?0:7));
  for(unsigned i=0;i<5;++i) check(ButtonDown(hand.buttonsPressed,bits[i])==((activeBits&(1u<<i)) && (pressedBits&(1u<<i)) && errorAt!=static_cast<int>(i)));
  check(hand.trigger==((activeBits&32) && errorAt!=5?analogX:0));
  check(hand.thumbX==((activeBits&64) && errorAt!=6?analogX:0));
  check(hand.thumbY==((activeBits&64) && errorAt!=6?analogY:0));
  check(mask==(activeBits & ~(errorAt<0?0u:1u<<errorAt)));
  check(hand.valid && hand.position.x==1 && hand.position.y==2 && hand.position.z==3);
 }
 for(int mode=0;mode<4;++mode) {
  auto broken=table;if(mode==2) broken.Digital=nullptr;if(mode==3) broken.Analog=nullptr;
  HandPose hand;hand.trigger=1;hand.buttonsPressed=~0ull;hand.thumbX=1;
  check(input::ReadControls(mode==0?nullptr:&broken,handles,mode!=1,hand)==-1);
  check(hand.trigger==0 && hand.buttonsPressed==0 && hand.thumbX==0);
 }
 activeBits=127;errorAt=-1;analogX=2;analogY=-2;HandPose invalid;
 input::ReadControls(&table,handles,true,invalid);check(invalid.trigger==0 && invalid.thumbX==0 && invalid.thumbY==0);
 check(LaserCursorDelta(100,150)==50);check(LaserCursorDelta(150,100)==-50);
 check(LaserCursorDelta(100,100)==0);check(LaserCursorDelta(-65,100)==0);
 check(LaserCursorDelta(100,-1)==0);check(LaserCursorDelta(100,17000)==0);
 check(LaserCursorDelta(17000,100)==0);check(LaserCursorDelta(100,100.6f)==1);
 for(unsigned bits=0;bits<8;++bits) {
  const UInt16 flags=static_cast<UInt16>(0xA0|(bits&1));const bool hide=bits&2,owned=bits&4;
  const auto result=CursorCull(flags,hide,owned);
  check(result.flags==(hide?(flags|1):owned?(flags&~1u):flags));
  check(result.owned==(hide && (owned || !(flags&1))));
 }
 for(int bits=0;bits<8;++bits) {
  MenuInput in;in.escape=bits&1;in.menuToggle=bits&2;in.accept=bits&4;
  check(MenuActionKey(in)==((bits&1)?1:(bits&2)?15:(bits&4)?28:0));
 }
 // A render frame arrives before the main loop has consumed a neutral packet.
 // B and the stick-release must survive both the old packet and later neutral frames.
 for(int field=0;field<11;++field) {
  MenuInputMailbox mailbox;MenuInput neutral;neutral.menu=1011;neutral.root=&mailbox;
  auto edge=neutral;bool* fields[]={&edge.click,&edge.accept,&edge.escape,&edge.menuToggle,&edge.up,&edge.down,&edge.left,&edge.right,&edge.readyWeapon,&edge.quickMenu,&edge.togglePov};
  *fields[field]=true;edge.dx=27;neutral.dx=99;
  check(mailbox.Publish(neutral));check(mailbox.Publish(edge));check(mailbox.Publish(neutral));
  MenuInput got;check(mailbox.Take(got));bool values[]={got.click,got.accept,got.escape,got.menuToggle,got.up,got.down,got.left,got.right,got.readyWeapon,got.quickMenu,got.togglePov};
  for(int i=0;i<11;++i) check(values[i]==(i==field));
  if(field==0) check(got.dx==27);check(!mailbox.Take(got));
 }
 for(int a:{-100,-4,0,4,100}) for(int b:{-100,-4,0,4,100}) {MenuInput old,next;old.scroll=a;next.scroll=b;check(MergeMenuInput(old,next).scroll==(a>4?4:a<-4?-4:a)+(b>4?4:b<-4?-4:b));}
 MenuInputMailbox box;MenuInput out,in;in.menu=1011;in.root=&box;in.dx=12;in.dy=-3;in.click=true;
 check(!box.Take(out));check(box.Publish(in));check(!box.Publish({}));check(box.Take(out));
 check(out.menu==in.menu && out.root==in.root && out.dx==12 && out.dy==-3 && out.click);
 check(!box.Take(out) && out.menu==0 && !out.click);
 check(box.Publish({}));check(box.Take(out) && !out.click);
 for(int bits=0;bits<8;++bits) {
  auto sample=in;sample.menu=(bits&1)?0:1011;
  check(MenuInputMatches(sample,(bits&2)?1000:1011,(bits&4)?nullptr:&box)==(bits==0));
 }
 std::printf("Menu input: %d failures\n",failures);return failures?1:0;
}
