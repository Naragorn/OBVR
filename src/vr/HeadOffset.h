#pragma once

#include "game/NiMath.h"
#include "vr/Quaternion.h"

namespace obvr::vr {

// The arithmetic that turns a tracked head position into a camera offset.
//
// Kept apart from HeadTracker for the same reason camera/FrameLogic is kept
// apart from the camera hook: HeadTracker owns a connection to SteamVR and can
// only be exercised in the state where that connection is missing, while every
// decision made on the way here is arithmetic over plain values.

// Expresses a head position as an offset from a reference, in Oblivion units
// and in the recentered frame.
//
// Three steps, and each of them is a place a sign can go wrong:
//
//   1. the difference against the reference position, still in metres and
//      still in the tracking universe
//   2. rotated by the conjugate of the reference orientation, which turns
//      "forward in the room" into "forward as the user was facing when they
//      recentered"
//   3. the change of basis into Oblivion axes, and metres into units
//
// Step 2 is the one that is easy to leave out and hard to notice: without it
// leaning forward moves the camera along whatever direction SteamVR's seated
// zero happens to point, which is right only if the user set that zero facing
// exactly the same way.
NiPoint3 OffsetFromPose(const Quaternion& reference, const NiPoint3& rawPosition,
                        const NiPoint3& referencePosition, float unitsPerMetre);

// Keeps the camera within a sphere around where the game put it. 0 removes the
// limit.
//
// Direction is preserved and only the length is cut, so a lean that runs into
// the limit stops rather than veering sideways. Without this a tracking glitch
// - or someone simply standing up and walking off - would drag the camera
// through the nearest wall, and Oblivion's occlusion does not survive that.
NiPoint3 ClampOffset(const NiPoint3& offset, float maxUnits);

struct HeadTranslationPlan {
 bool enabled = false;
 float unitsPerMetre = 0;
 float maxUnits = 0;
};
inline HeadTranslationPlan PlanHeadTranslation(bool fullVR, bool classicEnabled,
                                               float unitsPerMetre, float classicScale,
                                               float maxUnits) {
 return {fullVR || classicEnabled, unitsPerMetre * (fullVR ? 1.0f : classicScale), maxUnits};
}
inline bool HeadTranslationLimited(float rawLength, float maxUnits) {
 return maxUnits>0 && rawLength>maxUnits;
}

// A mode change re-bases translation on the next valid sample, even if tracking
// was missing when the mode changed. Heading recentering remains a separate action.
class TranslationProfileState {
public:
 bool RebaseDue(bool fullVR,bool validPosition) {
  if(fullVR!=m_fullVR) m_pending=true;
  m_fullVR=fullVR;
  if(!validPosition || !m_pending) return false;
  m_pending=false; return true;
 }
private:
 bool m_fullVR=false;
 bool m_pending=false;
};

}  // namespace obvr::vr
