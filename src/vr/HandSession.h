#pragma once
namespace obvr::vr {
// Full VR selects motion in first person and the classic controller path in third.
inline bool MotionPerspective(bool selected,bool thirdPerson) {return selected && !thirdPerson;}
// Each successfully loaded game selects POV once. Ordinary camera/cell/script
// transitions never re-arm it, and a failed load preserves the previous state.
class InitialPerspectiveGate {
 bool consumed=false;
public:
 void Loaded(bool success) { if(success) consumed=false; }
 bool Step(bool mainMenu,bool selected,bool worldReady,bool thirdPerson) {
  if(mainMenu) {consumed=false;return false;}
  if(!worldReady || consumed) return false;
  consumed=true;
  return selected && thirdPerson;
 }
};
// Releasing a stick requests draw/sheath. Stop combat from its press until
// the held trigger/block gesture is released, so it cannot undo the request.
class ReadyCombatGate {
 bool blocked=false;
public:
 bool Step(bool requested,bool combatHeld) {
  if(requested) blocked=true;
  else if(!combatHeld) blocked=false;
  return blocked;
 }
};
enum class HandSessionMode { Inactive, ControllerInput, Motion };
struct HandSessionPlan {
 HandSessionMode mode = HandSessionMode::Inactive;
};
inline HandSessionPlan PlanHandSession(bool headset, bool motionSelected,
 bool controllerInput, bool inWorld, bool anyMenu, bool thirdPerson) {
 HandSessionPlan p;
 if (!headset) return p;
 // Start menus must be usable before a mode has been chosen, even when
 // optional controller input in Keyboard/Gamepad + VR is disabled.
 p.mode = MotionPerspective(motionSelected,thirdPerson) ? HandSessionMode::Motion :
          (motionSelected || controllerInput || (!inWorld && anyMenu)) ? HandSessionMode::ControllerInput : HandSessionMode::Inactive;
 return p;
}
inline bool MenuWeaponHidden(bool motion,bool inWorld,bool firstPerson,bool menu,bool opening) {
 return motion && inWorld && firstPerson && (menu || opening);
}
inline bool MotionReticleAllowed(bool motion,bool handValid) {return !motion || handValid;}
inline bool MotionGameplayAllowed(bool inWorld, bool firstPerson, bool gameMenu, bool ownMenu, bool motionSpaceValid=true) {
 return inWorld && firstPerson && !gameMenu && !ownMenu && motionSpaceValid;
}
inline int HandInputContext(bool motion, bool ownMenu, bool gameMenu, bool inWorld, bool firstPerson) {
 return (motion ? 8 : 0) + (ownMenu ? 3 : gameMenu ? 2 :
        (inWorld && (!motion || firstPerson)) ? 1 : 0);
}
inline bool HandControlsNeutral(float trigger, unsigned long long buttons,
 float x, float y, float deadZone) {
 // Exact centre also works with a zero/invalid dead zone in a hand-edited INI.
 const bool centred = (x == 0 && y == 0) ||
     (x > -deadZone && x < deadZone && y > -deadZone && y < deadZone);
 return trigger <= 0.35f && buttons == 0 && centred;
}

// After a boundary/lost controller, held controls must be released before
// they can act in a new context. Neutral samples re-arm independently per hand.
class HandResumeGate {
public:
 void Block() { m_blocked = true; }
 bool Allow(bool tracked, bool neutral) {
  if (!tracked) { m_blocked = true; return false; }
  if (neutral) m_blocked = false;
  return !m_blocked;
 }
private:
 bool m_blocked = false;
};
} // namespace obvr::vr
