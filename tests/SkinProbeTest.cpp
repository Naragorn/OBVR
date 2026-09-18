#include <cstdio>
#include <cstring>
#include <limits>
#include <initializer_list>
#include "game/SkinProbe.h"
using namespace obvr; using namespace obvr::game;
namespace {
int failures=0;
void Check(bool ok,const char* message) {if(!ok){++failures;std::printf("FAIL %s\n",message);}}
struct Memory {
 unsigned char bytes[65536]{}; mutable unsigned reads=0; unsigned failAt=0;
 template<class T> void Put(unsigned at,T value){std::memcpy(bytes+at,&value,sizeof(value));}
 template<class T> bool operator()(unsigned long long at,T& value) const {
  ++reads; if(reads==failAt || at>sizeof(bytes)-sizeof(value))return false;
  std::memcpy(&value,bytes+at,sizeof(value));return true;
 }
 Memory() {
  Put(0x1B8,0x200u);Put(0x1B4,0x300u);Put(0x308,UInt16{2});
  Put(0x208,0x400u);Put(0x214,0x500u);Put(0x440,2u);Put(0x444,0x600u);
  Put(0x500,0x900u);Put(0x504,0xA00u);
  Put(0x644,0x800u);Put(0x648,2u);
  Put(0x800,UInt16{0});Put(0x804,0.25f);Put(0x808,UInt16{1});Put(0x80C,1.f);
 }
};
}
int main(){
 Memory m;auto s=ProbeSkin(0x100,m);const auto readCount=m.reads;
 Check(s.status==SkinProbeStatus::Complete && s.count==2 && s.vertices==2 &&
       s.bones[0].total==1.25f && s.bones[1].count==0,"two bones including empty weights");
 for(unsigned i=1;i<=readCount;++i){Memory bad;bad.failAt=i;Check(ProbeSkin(0x100,bad).status==SkinProbeStatus::Unreadable,"each failed read refuses complete");}
 for(unsigned at: {0x1B4u,0x208u,0x214u,0x444u,0x500u,0x644u}){
  Memory bad;bad.Put(at,0u);Check(ProbeSkin(0x100,bad).status==SkinProbeStatus::Unreadable,"null required pointer refused");
 }
 Memory none;none.Put(0x1B8,0u);Check(ProbeSkin(0x100,none).status==SkinProbeStatus::NoSkin,"unskinned geometry");
 Check(ProbeSkin(0,m).status==SkinProbeStatus::Unreadable,"null geometry");
 Memory overflow;Check(ProbeSkin(0xFFFFFFF0u,overflow).status==SkinProbeStatus::Unreadable,"address addition cannot wrap");
 for(unsigned count: {0u,129u}){Memory bad;bad.Put(0x440,count);Check(ProbeSkin(0x100,bad).status==SkinProbeStatus::Limit,"bone count bounded");}
 Memory empty;empty.Put(0x308,UInt16{0});Check(ProbeSkin(0x100,empty).status==SkinProbeStatus::Limit,"zero vertices refused");
 Memory many;many.Put(0x648,3u);Check(ProbeSkin(0x100,many).status==SkinProbeStatus::Limit,"weights bounded by vertex count");
 for(float weight: {-0.1f,1.1f,std::numeric_limits<float>::quiet_NaN(),std::numeric_limits<float>::infinity()}){
  Memory bad;bad.Put(0x804,weight);Check(ProbeSkin(0x100,bad).status==SkinProbeStatus::InvalidWeight,"invalid weight");
 }
 Memory idx;idx.Put(0x800,UInt16{2});Check(ProbeSkin(0x100,idx).status==SkinProbeStatus::InvalidWeight,"vertex index boundary");
 Memory zero;zero.Put(0x804,0.f);Check(ProbeSkin(0x100,zero).status==SkinProbeStatus::Complete,"zero weight valid");
 Memory padding;padding.Put(0x648,0xF56D0002u);
 Check(ProbeSkin(0x100,padding).status==SkinProbeStatus::Complete,"16-bit count ignores nonzero padding measured in real hand mesh");
 Check(ProbeSkin(0x100,m,1).status==SkinProbeStatus::Limit &&
       ProbeSkin(0x100,m,2).status==SkinProbeStatus::Complete,"total weight work budget boundary");
 Memory limit;limit.Put(0x440,128u);limit.Put(0x214,0x3000u);
 for(unsigned i=0;i<128;++i){limit.Put(0x3000+i*4,0x900u);limit.Put(0x600+i*0x4C+0x48,UInt16{0});}
 Check(ProbeSkin(0x100,limit).status==SkinProbeStatus::Complete,"maximum bone count accepted");
 Check(ProbeRangeFits(100,10,100,10) && ProbeRangeFits(109,1,100,10),"range boundaries");
 Check(!ProbeRangeFits(99,1,100,10) && !ProbeRangeFits(110,1,100,10) &&
       !ProbeRangeFits(109,2,100,10) && !ProbeRangeFits(100,0,100,10) &&
       !ProbeRangeFits(0xFFFFFFFFu,2,0xFFFFFFFEu,10),"invalid ranges and overflow");
 return failures?1:0;
}
