#pragma once
#include "ui/SettingsList.h"

namespace obvr::ui {
constexpr UInt32 kNativeSettingsRows = 7;
constexpr int kNativePrevious = 9201;
constexpr int kNativeNext = 9202;
constexpr int kNativeReset = 9203;
constexpr int kNativeClose = 9299;
constexpr int kNativeBack = 9204;  // from a section back to the list of sections
constexpr int kNativeUndo = 9205;  // the last change put back (NativeUndoQueue)
constexpr int kNativeRowBase = 9300; // three IDs per slot: help, minus, plus

// A generic menu belongs to one mod at a time. Never process keyboard or
// click input while another menu owns the foreground or generic root.
enum class NativeSettingsStep { Wait, Release, Handle, Close, Open };
inline NativeSettingsStep SettingsStep(bool opened, bool root, bool foreign,
 bool foreground, bool toggle, bool escape, bool closeButton,
 bool loading, bool ready) {
 if (opened) {
  if (foreign || !root || closeButton) return NativeSettingsStep::Release;
  if (!foreground) return NativeSettingsStep::Wait;
  return toggle || escape ? NativeSettingsStep::Close : NativeSettingsStep::Handle;
 }
 return toggle && !root && !loading && ready ? NativeSettingsStep::Open : NativeSettingsStep::Wait;
}

// The comfort page after Full VR is chosen. The choice's own generic menu
// closes after the click, and until any generic menu is gone the page waits;
// then it opens over the main menu, or is dropped when something else is in
// front by then - a page nobody asked for never opens inside the game.
enum class ComfortPageStep { None, Wait, Open, Skip };
inline ComfortPageStep StepComfortPage(bool pending, bool genericRoot, bool mainMenuOnTop) {
 if (!pending) return ComfortPageStep::None;
 if (genericRoot) return ComfortPageStep::Wait;
 return mainMenuOnTop ? ComfortPageStep::Open : ComfortPageStep::Skip;
}

// The update notice, a small native window in the main menu with an OK that
// closes it. Once per session: it waits for the answer from GitHub, for the
// main menu to be in front and for the walkthrough, its comfort page and
// the settings to be done with - any generic menu up means wait - and once
// it has been up and is gone it never comes back. Never in the game.
enum class UpdateWindowStep { None, Wait, Open };
struct UpdateWindowState {
 bool shown=false;
 bool done=false;
};
inline UpdateWindowStep StepUpdateWindow(UpdateWindowState& s,bool updateKnown,bool mainMenuOnTop,
                                         bool genericRoot,bool busy) {
 if (s.done || !updateKnown) return UpdateWindowStep::None;
 if (s.shown) {
  if (!genericRoot) s.done=true;  // OK clicked, or closed some other way
  return s.done ? UpdateWindowStep::None : UpdateWindowStep::Wait;
 }
 if (!mainMenuOnTop) return UpdateWindowStep::None;
 if (genericRoot || busy) return UpdateWindowStep::Wait;
 s.shown=true;
 return UpdateWindowStep::Open;
}
constexpr int kNativeUpdateOk = 9401;

// Oblivion's XML booleans: &false; is 1 and &true; is 2, and any number
// other than 2 reads as false (UESP, Oblivion Mod:Oblivion XML/Entities;
// CS wiki, Operator Element). Index by the bool.
constexpr int kXmlBool[2] = {1, 2};

// Previous and Next only when there is another page to turn to.
inline bool NativePagingShown(UInt32 pages) { return pages > 1; }

struct NativeSettingEdit {
 const SettingDefinition* definition = nullptr;
 float value = 0;
 bool action = false;
 bool repaint = false;
 bool close = false;
 bool undo = false;  // the Undo button's: puts the queue's last change back
};

// The changes made in this menu, newest last, each as the row and the value
// it had before (the tester, 2026-10-07: "return to last changed value
// button ... mit menuque"). Undo takes the newest: the row goes back to
// that value, and that change is dropped from the queue - an undo is not
// itself remembered, so undo, undo, undo walks back through the changes.
// Full, the oldest is forgotten. A reset to default is a change like any
// other, so it can be undone too. Pure; the host tells the queue what was
// saved (NativeSettings::NoteSaved), so a save that failed leaves it as it
// was.
constexpr UInt32 kNativeUndoDepth = 32;
struct NativeUndoQueue {
 UInt32 rows[kNativeUndoDepth]{};
 float values[kNativeUndoDepth]{};
 UInt32 count = 0;
 void Push(UInt32 row, float previous) {
  if (count == kNativeUndoDepth) {
   for (UInt32 i = 1; i < count; ++i) { rows[i - 1] = rows[i]; values[i - 1] = values[i]; }
   --count;
  }
  rows[count] = row; values[count] = previous; ++count;
 }
 bool Top(UInt32& row, float& previous) const {
  if (count == 0) return false;
  row = rows[count - 1]; previous = values[count - 1]; return true;
 }
 void Pop() { if (count > 0) --count; }
};

// Which rows the menu offers. All is every row on one long list of pages.
// Comfort is the onboarding's second page after Full VR is chosen:
// left-handed and the snap turn with its vignette, each follow-up only while
// the row it refines is on. Sections is the Insert menu: first the sections
// (the rows' categories, in table order), and a click on one shows only its
// rows, with Back to return (the tester, 2026-09-27: the menu had grown to
// pages and pages; MenuQue shows one generic menu at a time, so the
// sections live inside the one menu rather than as menus of their own).
// Combat is the guide's page after Comfort, Full VR only (Nadi, 2026-11-20:
// "mach eine eigene Kampf-Seite im Startguide"): the kick, how the foes fight
// and the cuts - every row on it is Full VR's, so Vanilla VR has no such page.
// Riding follows Combat, Full VR only (Nadi, 2026-12-11: "mach im onboarding
// für das reiten mit reins oder stick eine eigene seite"): the reins or the
// stick, and the saddle's bob.
enum class SettingsView { All, Comfort, Sections, Combat, Riding };
// The start guide's own pages of settings, which close with Continue.
inline bool GuideView(SettingsView view) {
 return view==SettingsView::Comfort || view==SettingsView::Combat || view==SettingsView::Riding;
}
// Their titles in the window; none for the menu's own views.
inline const char* GuideViewTitle(SettingsView view) {
 return view==SettingsView::Comfort ? "Comfort (OBVR)" : view==SettingsView::Combat ? "Combat (OBVR)" :
        view==SettingsView::Riding ? "Riding (OBVR)" : nullptr;
}
// The guide's page after the one closed: in Full VR comfort, combat, riding; All when none follows.
inline SettingsView GuidePageAfter(SettingsView closed, bool fullVr) {
 if (!fullVr) return SettingsView::All;
 return closed==SettingsView::Comfort ? SettingsView::Combat : closed==SettingsView::Combat ? SettingsView::Riding : SettingsView::All;
}
// The guide's page asked for, taken by the step that opens or skips it: what
// asks for a guide page after that gets the comfort page again.
inline SettingsView TakeGuideView(SettingsView& next) {
 const SettingsView view=next;
 next=SettingsView::Comfort;
 return view;
}
// The page's name in the log.
inline const char* GuideViewName(SettingsView view) {
 return view==SettingsView::Comfort ? "comfort" : view==SettingsView::Combat ? "combat" :
        view==SettingsView::Riding ? "riding" : "settings";
}

// The two menus the Sections view shows, by the mode that is on (the tester,
// 2026-09-27): VR View - the head-tracked mod, keyboard or gamepad - and the
// Full VR Port. Each shows only the rows that matter to it; rows that matter
// to both (comfort, screen, this menu, the mode switch itself) are in both.
enum class SettingsMode { VrView, FullVr };
bool SettingRelevantIn(SettingsMode mode, const SettingDefinition& definition);
const char* SettingsModeName(SettingsMode mode);
constexpr UInt32 kNativeMaxSections = 32;
bool SettingShownIn(SettingsView view, const SettingDefinition& definition, const Config& config);
constexpr UInt32 kNativeMaxRows = 448;  // as SettingsMenu::kRowCapacity

// The native presentation uses the SAME definitions, bounds and formatters
// as the original menu. Decisions propose edits; the host saves before applying.
class NativeSettings {
public:
 NativeSettings();
 SettingsView View() const { return m_view; }
 // Switches the view and starts it at its first row.
 void SetView(SettingsView view, const Config& config);
 // Which mode's menu the Sections view shows. Changing it starts the menu
 // over at the list of sections.
 void SetMode(SettingsMode mode, const Config& config);
 SettingsMode Mode() const { return m_mode; }
 // Insert's menu (Nadi, 2026-11-15): the Sections view of the mode that is
 // on, the first time in a session on the list's first page, after that
 // where Leave last found it - the section, its page and its row, or the
 // list's page. The other mode's menu has other sections and starts on its
 // list. True when it opened where it was left.
 bool OpenSections(SettingsMode mode, const Config& config);
 // The menu closes: in the Sections view, where it stands is kept for the
 // next OpenSections. The comfort page is no place to come back to - the
 // place kept before stays.
 void Leave();
 // Ticks spent waiting for OBVR's own close of the window to be taken (StepOwnClose in NativeHandOver.h).
 UInt32 closeWaited=0;
 // Re-reads which rows the view offers - after an edit, or an INI reload,
 // turned a row that others depend on. Keeps the page and the selection
 // where they can stay, moves them where they cannot.
 void Sync(const Config& config);
 UInt32 First() const { return m_first; }
 // An index into SettingDefinitions(), always one of the offered rows.
 UInt32 Selected() const { return m_selected; }
 UInt32 Pages() const {
  const UInt32 n=InOverview() ? m_sectionCount : m_count;
  return n==0 ? 1 : (n+kNativeSettingsRows-1)/kNativeSettingsRows;
 }
 const SettingDefinition* Row(UInt32 slot) const;
 bool CanResetSelected(const Config& config) const;
 NativeSettingEdit Click(int id, const Config& config);
 // The Undo button: whether a change is left to put back, and which row
 // and value the newest one would restore (for the button's own label).
 bool CanUndo() const { return m_undo.count > 0; }
 const SettingDefinition* UndoRow(float& previous) const;
 // Told by the host once an edit was SAVED (not on a failed or refused
 // one): a change is remembered with the value the row had before it, an
 // undo drops the change it put back.
 void NoteSaved(const NativeSettingEdit& edit, float previous);
 // The Sections view's list of sections is up (no rows, no selection).
 bool InOverview() const { return m_view==SettingsView::Sections && m_section<0; }
 // In the list of sections: the section on a slot of this page and how many
 // rows it has, null / 0 past the last. Otherwise null.
 const char* SectionAt(UInt32 slot) const;
 UInt32 SectionSize(UInt32 slot) const;
 // The section whose rows are shown, null in the list or the other views.
 const char* OpenSection() const { return m_section>=0 ? m_sectionNames[m_section] : nullptr; }
 UInt32 SectionCount() const { return m_sectionCount; }
private:
 SettingsView m_view=SettingsView::All;
 SettingsMode m_mode=SettingsMode::VrView;
 const char* m_sectionNames[kNativeMaxSections]{};
 UInt32 m_sectionSizes[kNativeMaxSections]{};
 UInt32 m_sectionCount=0;
 int m_section=-1;
 UInt32 m_rows[kNativeMaxRows]{};
 UInt32 m_count=0;
 UInt32 m_first=0;
 UInt32 m_selected=0;
 NativeUndoQueue m_undo;
 struct Place {
  bool kept=false;
  SettingsMode mode=SettingsMode::VrView;
  int section=-1;
  UInt32 first=0;
  UInt32 selected=0;
 };
 Place m_left;
};

struct NativeSettingWriter {
 virtual ~NativeSettingWriter() = default;
 virtual bool Save(const SettingDefinition&, const char* value) = 0;
 virtual void Recenter() = 0;
 // The "Adjust hands" row: the settings menu closes and the guide opens.
 virtual void AdjustHands() {}
 // The "Place your weapons" row: the settings menu closes and the places' circles
 // come up in the world (vr/HolsterPlace.h; the trigger fit before 2026-11-09).
 virtual void FitHolsters() {}
 virtual void PlaceStowSpot() {}
 // The "Show the controls" row: the settings menu closes and the card opens.
 virtual void ShowControls() {}
 // The "Save a bug replay" row: the pose recording written to a file.
 virtual void SavePoseRecording() {}
 // The "Show the hints again" row: OBVR_Hints.ini cleared, every hint new.
 virtual void ShowHintsAgain() {}
 // The "Back to first person" row: the view put into first person, or the reason it cannot be.
 virtual void BackToFirstPerson() {}
};
enum class NativeEditResult { None, Saved, Action, SaveFailed, Refused };
NativeEditResult CommitNativeEdit(const NativeSettingEdit&, Config&, NativeSettingWriter&);

// RunScriptLine2 uses console separators. Text is a format-string operand,
// so quotes/percent signs must be escaped, and command/trait injection refused.
bool NativeTextCommand(const char* trait, const char* text, char* out, UInt32 capacity);
bool NativeFloatCommand(const char* trait, int value, char* out, UInt32 capacity);
bool NativeRowTrait(UInt32 slot, const char* suffix, char* out, UInt32 capacity);
} // namespace obvr::ui
