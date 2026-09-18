#pragma once
namespace obvr::render {
inline float OverlayWidth(bool wrist,float wristWidth,float classicWidth) {
 return wrist?wristWidth:classicWidth;
}
struct OverlayPlacementPlan {bool wrist=false,resetRoom=false,head=false;};
inline OverlayPlacementPlan PlanOverlayPlacement(bool wrist,bool wasWrist,bool world,bool anchorValid) {
 return {wrist,!wrist && wasWrist,!wrist && !world && (wasWrist || anchorValid)};
}
}
