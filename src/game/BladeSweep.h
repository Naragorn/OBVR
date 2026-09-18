#pragma once

#include "game/MeleeHit.h"

namespace obvr::game {

// Continuous query for linearly interpolated endpoints against a stationary sphere.
// This is not a rigid angular interpolation or a reconstruction of unobserved motion.
// Conservative advancement: distance / max endpoint travel cannot pass first contact.
// Research/derivation and limitations: docs/mode-input-review.md (swept collision).
enum class SweepOutcome { Miss, Hit, Invalid, Unresolved };
struct SweepResult {
 SweepOutcome outcome = SweepOutcome::Invalid;
 float fraction = 0;
 UInt32 iterations = 0;
};

namespace sweep {
struct Point {
 double x, y, z;
 Point operator+(const Point& b) const { return {x+b.x,y+b.y,z+b.z}; }
 Point operator-(const Point& b) const { return {x-b.x,y-b.y,z-b.z}; }
 Point operator*(double f) const { return {x*f,y*f,z*f}; }
 double Dot(const Point& b) const { return x*b.x+y*b.y+z*b.z; }
};
inline Point Of(const NiPoint3& p) { return {p.x,p.y,p.z}; }
inline bool Valid(const NiPoint3& p) {
 return p.x>-10000000 && p.x<10000000 && p.y>-10000000 && p.y<10000000 &&
        p.z>-10000000 && p.z<10000000;
}
inline double Distance(const Point& a, const Point& b) {
 const Point edge=b-a;
 const double length=edge.Dot(edge);
 double t=length>0 ? -a.Dot(edge)/length : 0;
 if(t<0) t=0;
 if(t>1) t=1;
 const Point nearest=a+edge*t;
 return sqrt(nearest.Dot(nearest));
}
} // namespace sweep

// Contact tolerance is numerical, in game units, not an enlarged gameplay hit bound.
// A returned Hit has a sampled distance <= radius + 0.001. Unresolved never means Hit.
inline SweepResult SweepBlade(const Blade& from, const Blade& to, const NiPoint3& centre,
                              float radius, UInt32 iterationLimit=64) {
 if (!sweep::Valid(from.base) || !sweep::Valid(from.tip) || !sweep::Valid(to.base) ||
     !sweep::Valid(to.tip) || !sweep::Valid(centre) || !(radius>=0 && radius<10000000))
  return {};
 const auto c=sweep::Of(centre);
 const auto a=sweep::Of(from.base)-c, b=sweep::Of(from.tip)-c;
 const auto endA=sweep::Of(to.base)-c, endB=sweep::Of(to.tip)-c;
 const auto da=endA-a, db=endB-b;
 const double tolerance=0.001;
 const double contact=radius+tolerance;
 if(sweep::Distance(a,b)<=contact) return {SweepOutcome::Hit,0,0};
 // A contact witness suffices; this query does not promise the earliest impact time.
 if(sweep::Distance(endA,endB)<=contact) return {SweepOutcome::Hit,1,0};
 const double speedA=da.Dot(da), speedB=db.Dot(db);
 const double speed=sqrt(speedA>speedB?speedA:speedB);
 if(speed==0) return {SweepOutcome::Miss,0,0};
 double t=0;
 for(UInt32 i=0;i<iterationLimit && i<64;++i) {
  const double distance=sweep::Distance(a+da*t,b+db*t);
  if(distance<=contact) return {SweepOutcome::Hit,static_cast<float>(t),i+1};
  // Use the true radius for the safe step, then accept only within tolerance.
  const double next=t+(distance-radius)/speed;
  if(next>1) return {SweepOutcome::Miss,1,i+1};
  // Valid coordinate bounds and distance > radius + tolerance keep this step
  // above double precision at t in [0,1]; no unbounded zero-step loop.
  t=next;
 }
 return {SweepOutcome::Unresolved,static_cast<float>(t),iterationLimit<64?iterationLimit:64};
}

// Prefer a witnessed current contact; attempt a sweep only with continuous history.
inline SweepResult MotionBladeContact(const Blade& current, const Blade* previous,
                                     bool continuous, const NiPoint3& centre,
                                     float radius, float factor, float pad) {
 if (BladeStrikes(current,centre,radius,factor,pad)) return {SweepOutcome::Hit,1,0};
 if (!previous || !continuous) return {SweepOutcome::Miss,1,0};
 if(radius<0) radius=0;
 if(factor<0) factor=0;
 if(pad<0) pad=0;
 return SweepBlade(*previous,current,centre,radius*factor+pad);
}

// Only adjacent samples of one swing and one source describe a continuous path.
// Long frame gaps are deliberately not interpreted as physical weapon movement.
inline bool CanSweepMotion(const MotionPoseSource& previous, UInt32 previousSerial,
                           const MotionPoseSource& current, UInt32 currentSerial,
                           float elapsedSeconds) {
 return SameMotionSource(previous,current) && previousSerial==currentSerial &&
        elapsedSeconds>0 && elapsedSeconds<=0.1f;
}

} // namespace obvr::game
