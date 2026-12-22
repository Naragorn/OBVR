#include <cstdio>
#include <cstring>
#include <cstdlib>
#include <initializer_list>
#include <string>
#include "ui/FirstStart.h"
#include "ui/PracticeMessage.h"
#include "ui/GuideRevision.h"
#include "ui/NativeControlsCard.h"
#include "ui/NativeHandAdjust.h"
#include "ui/NativeSettings.h"
#include "core/AtomicFlag.h"
using namespace obvr::ui;
using obvr::Config;
int failures=0;
void Check(bool b,const char* s) { if(!b) { ++failures; std::printf("FAIL %s\n",s); } }
struct Writer:NativeSettingWriter {
 bool success=true; int saves=0,recenters=0; char last[32]{};
 Config* live=nullptr; float expectedOld=0.0f; bool inspectOld=false; bool sawExpectedOld=false;
 bool Save(const SettingDefinition& definition,const char* s) override {
  ++saves;
  if (inspectOld && live != nullptr && definition.Read != nullptr &&
      definition.Read(*live) == expectedOld) {
   sawExpectedOld=true;
  }
  std::strcpy(last,s); return success;
 }
 void Recenter() override { ++recenters; }
 void AdjustHands() override { ++adjusts; }
 void FitHolsters() override { ++fits; }
 void PlaceStowSpot() override { ++places; }
 void ShowControls() override { ++shows; }
 void SavePoseRecording() override { ++recordings; }
 void ShowHintsAgain() override { ++hintResets; }
 void BackToFirstPerson() override { ++firstPersons; }
 int firstPersons=0;
 int hintResets=0;
 int adjusts=0;
 int fits=0;
 int places=0;
 int shows=0;
 int recordings=0;
};

float ChangedFromDefault(const SettingDefinition& definition, float canonical) {
 if (definition.kind == ItemKind::Toggle) {
  return canonical == 0.0f ? 1.0f : 0.0f;
 }
 return canonical != definition.maximum ? definition.maximum : definition.minimum;
}

void CheckSerializedCanonical(const SettingDefinition& definition, float canonical,
                              const Writer& writer) {
 if (definition.kind == ItemKind::Toggle && definition.falseWord[0] != '\0' &&
     definition.trueWord[0] != '\0') {
  const char* expected = canonical == 0.0f ? definition.falseWord : definition.trueWord;
  Check(std::strcmp(writer.last, expected) == 0, "reset writes the canonical word literal");
  return;
 }

 if (definition.kind == ItemKind::Toggle) {
  Check(std::strcmp(writer.last, canonical == 0.0f ? "0" : "1") == 0,
        "reset writes a numeric toggle literal");
  return;
 }

 if (definition.valueNames != nullptr) {
  const int index = static_cast<int>(canonical - definition.minimum + 0.5f);
  Check(index >= 0 && static_cast<UInt32>(index) < definition.valueNameCount &&
            std::strcmp(writer.last, definition.valueNames[index]) == 0,
        "reset writes the canonical choice's name");
  return;
 }

 char* end = nullptr;
 const float parsed = std::strtof(writer.last, &end);
 Check(end != writer.last && end != nullptr && *end == '\0' && parsed == canonical,
       "reset numeric text parses back to the canonical default");
}

void CheckOtherSettingsPreserved(const Config& before, const Config& after,
                                 const SettingDefinition& changed, const char* what) {
 const SettingDefinition* settings=SettingDefinitions();
 const UInt32 count=SettingDefinitionCount();
 bool preserved=true;
 for(UInt32 at=0;at<count;++at) {
  const SettingDefinition& definition=settings[at];
  if(&definition==&changed || definition.Read==nullptr) continue;
  if(definition.Read(before)!=definition.Read(after)) {
   preserved=false;
   std::printf("        reset of \"%s\" changed \"%s\"\n",changed.label,definition.label);
  }
 }
 Check(preserved,what);
}

void TestResetSelected() {
 std::printf("Selected reset proposals and transactional commits\n");
 NativeSettings menu;
 Writer writer;
 unsigned visited=0;
 unsigned editable=0;
 unsigned refusedAtDefault=0;

 for(unsigned page=0;page<menu.Pages();++page) {
  for(unsigned slot=0;slot<kNativeSettingsRows;++slot) {
   const auto* definition=menu.Row(slot);
   const int labelId=kNativeRowBase+static_cast<int>(slot)*3;
   if(!definition) {
    Config empty;
    const UInt32 selectedBefore=menu.Selected();
    Check(!menu.Click(labelId,empty).repaint && menu.Selected()==selectedBefore,
          "an empty page row cannot change selection");
    continue;
   }
   ++visited;

   Config config;
   float canonical=0.0f;
   Check(CanonicalDefaultValue(*definition,canonical),"every visible row has a canonical default");
   menu.Click(labelId,config);
   const UInt32 selectedBefore=menu.Selected();
   const int oldSaves=writer.saves;
   const int oldRecenters=writer.recenters;

   if(definition->kind==ItemKind::Action || definition->kind==ItemKind::Text) {
    Check(!menu.CanResetSelected(config),"actions and text rows disable reset");
    const auto proposal=menu.Click(kNativeReset,config);
    const int savesBeforeCommit=writer.saves;
    const int recentersBeforeCommit=writer.recenters;
    Check(proposal.definition==nullptr && menu.Selected()==selectedBefore &&
          CommitNativeEdit(proposal,config,writer)==NativeEditResult::None &&
          writer.saves==savesBeforeCommit && writer.recenters==recentersBeforeCommit &&
          writer.saves==oldSaves && writer.recenters==oldRecenters,
          "refused action reset changes no selection and performs no operation");
    continue;
   }

   ++editable;
   Check(!menu.CanResetSelected(config),"a value already at default disables reset");
   const auto atDefault=menu.Click(kNativeReset,config);
   const int savesBeforeDefault=writer.saves;
   const int recentersBeforeDefault=writer.recenters;
   Check(atDefault.definition==nullptr && menu.Selected()==selectedBefore,
         "reset at default is refused without changing selection");
   Check(CommitNativeEdit(atDefault,config,writer)==NativeEditResult::None &&
         writer.saves==savesBeforeDefault && writer.recenters==recentersBeforeDefault,
         "refused default reset performs no save or action");
   ++refusedAtDefault;

   const float changed=ChangedFromDefault(*definition,canonical);
   ApplySetting(*definition,config,changed);
   Check(ItemFor(*definition,config).value==changed,"test value differs from canonical default");
   Check(ItemFor(*definition,config).needsRestart==definition->needsRestart,
         "restart-required metadata remains attached to the selected row");
   const SettingDefinition* settings=SettingDefinitions();
   const UInt32 settingCount=SettingDefinitionCount();
   for(UInt32 other=0;other<settingCount;++other) {
    const SettingDefinition& otherDefinition=settings[other];
    if(&otherDefinition==definition || otherDefinition.kind==ItemKind::Action ||
       otherDefinition.kind==ItemKind::Text || otherDefinition.Write==nullptr) continue;
    float otherDefault=0.0f;
    if(CanonicalDefaultValue(otherDefinition,otherDefault)) {
     ApplySetting(otherDefinition,config,ChangedFromDefault(otherDefinition,otherDefault));
    }
   }
   const Config beforeFailure=config;
   Check(menu.CanResetSelected(config),"a changed editable value enables reset");
   const auto proposal=menu.Click(kNativeReset,config);
   Check(proposal.definition==definition && proposal.value==canonical &&
         menu.Selected()==selectedBefore && proposal.repaint,
         "reset proposes the selected row canonical value");

   writer.live=&config;
   writer.expectedOld=changed;
   writer.inspectOld=true;
   writer.sawExpectedOld=false;
   writer.success=false;
   Check(CommitNativeEdit(proposal,config,writer)==NativeEditResult::SaveFailed &&
         ItemFor(*definition,config).value==changed && writer.sawExpectedOld,
         "save failure preserves live value and observes it before apply");
   CheckOtherSettingsPreserved(beforeFailure,config,*definition,
                               "save failure preserves unrelated settings");
   Check(menu.Selected()==selectedBefore,"save failure preserves selection");

   writer.success=true;
   writer.sawExpectedOld=false;
   Check(CommitNativeEdit(proposal,config,writer)==NativeEditResult::Saved &&
         ItemFor(*definition,config).value==canonical && writer.sawExpectedOld,
         "retry saves before applying the canonical value");
   CheckOtherSettingsPreserved(beforeFailure,config,*definition,
                               "successful reset changes only the selected setting");
   CheckSerializedCanonical(*definition,canonical,writer);
   Check(!menu.CanResetSelected(config),"successful reset disables the default-valued row");
   const int savesAfter=writer.saves;
   const auto repeated=menu.Click(kNativeReset,config);
   const int recentersAfter=writer.recenters;
   Check(repeated.definition==nullptr &&
         CommitNativeEdit(repeated,config,writer)==NativeEditResult::None &&
         writer.saves==savesAfter && writer.recenters==recentersAfter &&
         menu.Selected()==selectedBefore,"repeating reset at default is inert");
  }
  Config pageConfig;
  menu.Click(kNativeNext,pageConfig);
 }

 Check(visited==SettingDefinitionCount(),"reset test visits every definition across pages");
 Check(editable+8==visited,"reset test includes the eight action rows' refusal paths");
 Check(refusedAtDefault==editable,"every editable definition refuses reset at default");
}

const char* Key(const SettingDefinition* d) { return d ? d->iniKey : "(none)"; }
bool SameKeys(NativeSettings& menu,const Config& c,std::initializer_list<const char*> keys) {
 (void)c;
 unsigned index=0; bool same=true;
 for(unsigned page=0;page<menu.Pages();++page) {
  for(unsigned slot=0;slot<kNativeSettingsRows;++slot) {
   const auto* d=menu.Row(slot);
   if(!d) continue;
   if(index>=keys.size() || std::strcmp(d->iniKey,keys.begin()[index])!=0) {
    std::printf("        row %u is %s\n",index,Key(d)); same=false;
   }
   ++index;
  }
  menu.Click(kNativeNext,c);
 }
 return same && index==keys.size();
}

void TestComfortView() {
 std::printf("Comfort page view\n");
 // Every combination of the rows the others follow: the snap's three, the
 // mode, the teleport and its instant fade (Nadi, 2026-11-14: the walk
 // direction, instant or gliding teleport and no knockdown on the page too).
 // And the exhaustion (Nadi, 2026-11-15): its breath, and in Full VR its heavy weapon, while it is on.
 // The combat rows are on their own page (TestCombatView) and never here.
 for(unsigned mask=0;mask<256;++mask) {
  Config c;
  c.look.snapTurning=mask&1; c.look.snapTurnInstant=mask&2; c.look.snapTurnVignette=mask&4;
  c.fullVrMode=(mask&8)!=0;
  c.hands.teleport.enabled=(mask&16)==0; c.hands.teleport.instant=(mask&32)!=0;
  c.look.exhaustion.enabled=(mask&64)==0;
  c.hands.dismember.enabled=(mask&128)==0;
  const bool snap=mask&1, instant=mask&2, vignette=mask&4, full=(mask&8)!=0;
  const bool teleport=(mask&16)==0, blink=(mask&32)!=0, tired=(mask&64)==0;
  unsigned shown=0;
  for(UInt32 i=0;i<SettingDefinitionCount();++i) {
   const auto& d=SettingDefinitions()[i];
   const bool all=SettingShownIn(SettingsView::All,d,c);
   const bool comfort=SettingShownIn(SettingsView::Comfort,d,c);
   Check(all,"the whole menu shows every row");
   bool expected=false;
   if(!std::strcmp(d.iniKey,"LeftHanded") || !std::strcmp(d.iniKey,"SnapTurning")) expected=true;
   else if(!std::strcmp(d.iniSection,"Onboarding") && !std::strcmp(d.iniKey,"StartGuide")) expected=true;  // the guide ends here
   else if(!std::strcmp(d.iniKey,"SnapTurnAngle") || !std::strcmp(d.iniKey,"SnapTurnInstant") ||
           !std::strcmp(d.iniKey,"SnapTurnVignette")) expected=snap;
   else if(!std::strcmp(d.iniKey,"SnapTurnSpeed")) expected=snap && !instant;
   else if(!std::strcmp(d.iniSection,"Hands") && !std::strcmp(d.iniKey,"TurnSpeed")) expected=!snap && full;  // the smooth turn's speed
   else if(!std::strcmp(d.iniSection,"Hands") && !std::strcmp(d.iniKey,"SneakIndicator")) expected=full;  // Full VR: how sneaking shows (2026-10-28)
   else if(!std::strcmp(d.iniKey,"SnapTurnVignetteRadius") ||
           !std::strcmp(d.iniKey,"SnapTurnVignetteStrength")) expected=snap && vignette;
   else if(!std::strcmp(d.iniSection,"Hands") && !std::strcmp(d.iniKey,"WalkDirection")) expected=full;
   else if(!std::strcmp(d.iniSection,"Tablet") && !std::strcmp(d.iniKey,"Enabled")) expected=full;  // the traditional inventory (2026-11-17)
   else if(!std::strcmp(d.iniSection,"Tablet") && !std::strcmp(d.iniKey,"Figure")) expected=full;  // the figure on it (2026-11-18), the tablet on by default
   else if(!std::strcmp(d.iniSection,"Tablet") && !std::strcmp(d.iniKey,"Unroll")) expected=full;  // how it unrolls (2026-11-18)
   else if(!std::strcmp(d.iniSection,"Hands") && !std::strcmp(d.iniKey,"TakeOnlyByHand")) expected=full;  // A on items or only the hand (2026-11-25), the inventory ring on by default
   else if(!std::strcmp(d.iniSection,"Locomotion") && !std::strcmp(d.iniKey,"TeleportInstant")) expected=full && teleport;
   else if(!std::strcmp(d.iniSection,"Locomotion") && !std::strcmp(d.iniKey,"TeleportVignette")) expected=full && teleport && !blink;
   else if(!std::strcmp(d.iniSection,"Look") && !std::strcmp(d.iniKey,"NoPlayerKnockdown")) expected=true;  // both modes
   else if(!std::strcmp(d.iniSection,"Look") && !std::strcmp(d.iniKey,"ExhaustionSounds")) expected=tired;
   else if(!std::strcmp(d.iniSection,"Look") && !std::strcmp(d.iniKey,"ExhaustionHeavyWeapon")) expected=tired && full;
   else if(!std::strcmp(d.iniSection,"Onboarding") && !std::strcmp(d.iniKey,"Hints")) expected=full;
   Check(comfort==expected,"a comfort row shows exactly when the row it follows is on");
   shown+=comfort;
  }
  const unsigned want=4+(full?1:0)+(snap ? 3+(instant?0:1)+(vignette?2:0) : (full?1:0))+
                      (full ? 5+(teleport ? 1+(blink?0:1) : 0) : 0)+(tired ? 1+(full?1:0) : 0)+
                      (full ? 1 : 0);
  Check(shown==want,"the comfort page's row count for each combination");
 }
 // "Take only by hand" needs the inventory ring: without it the row is not offered, nor in Vanilla VR.
 for(unsigned mask=0;mask<4;++mask) {
  Config c;
  c.fullVrMode=(mask&1)!=0; c.hands.stow.enabled=(mask&2)!=0;
  bool found=false, shown=false;
  for(UInt32 i=0;i<SettingDefinitionCount();++i) {
   const auto& d=SettingDefinitions()[i];
   if(std::strcmp(d.iniSection,"Hands") || std::strcmp(d.iniKey,"TakeOnlyByHand")) continue;
   found=true; shown=SettingShownIn(SettingsView::Comfort,d,c);
  }
  Check(found && shown==(mask==3),"Take only by hand is on the comfort page in Full VR with the inventory ring on, and only then");
 }
 Check(!Config().hands.stow.takeOnlyByHand,"and it is off by default: A picks up what the hand reaches");
 // A section that matches but a key that does not, and the other way round.
 SettingDefinition fake; fake.iniSection="Hands"; fake.iniKey="LeftHande";
 Config c;
 Check(!SettingShownIn(SettingsView::Comfort,fake,c),"a key prefix is not the key");
 fake.iniSection="Look"; fake.iniKey="LeftHanded";
 Check(!SettingShownIn(SettingsView::Comfort,fake,c),"the right key in the wrong section is not it");

 // Snap off: three rows, one page - snap turning, left-handed and the start
 // guide's switch in table order.
 Config off; off.look.snapTurning=false;
 NativeSettings menu; menu.SetView(SettingsView::Comfort,off);
 Check(menu.View()==SettingsView::Comfort && menu.Pages()==1 && menu.First()==0,"snap off is one page");
 Check(SameKeys(menu,off,{"SnapTurning","LeftHanded","NoPlayerKnockdown","ExhaustionSounds","StartGuide"}),"snap off offers snap turning, left-handed, no knockdown, the exhaustion's breath and the start guide");
 {
  // In Full VR the stick turns smoothly with snap off, and its speed is offered
  // (2026-10-21); with snap on it goes again - the snap's own rows take over.
  Config full; full.fullVrMode=true; full.look.snapTurning=false;
  NativeSettings fullMenu; fullMenu.SetView(SettingsView::Comfort,full);
  const SettingDefinition* speed=fullMenu.Row(3);
  Check(speed && !std::strcmp(speed->iniSection,"Hands") && !std::strcmp(speed->label,"Stick turn speed"),
        "the row offered is the Full VR stick's, not VR View's eased mouse turn");
  Check(SameKeys(fullMenu,full,{"SnapTurning","LeftHanded","SneakIndicator","TurnSpeed","WalkDirection","Enabled","Figure","Unroll",
                                "TakeOnlyByHand","TeleportInstant","TeleportVignette","NoPlayerKnockdown","ExhaustionSounds",
                                "ExhaustionHeavyWeapon","Hints","StartGuide"}),
        "Full VR, snap off: the sneak indicator, the stick turn speed, the walk direction, the traditional inventory, the figure on the tablet, A on items or only the hand, the teleport's instant and glide vignette, no knockdown, the hints, the start guide");
  const SettingDefinition* figure=FindSetting("Tablet","Figure");
  Check(figure && SettingShownIn(SettingsView::Comfort,*figure,full),"Full VR with the menus in the hand: where the figure is");
  full.hands.tablet.enabled=false;
  Check(figure && !SettingShownIn(SettingsView::Comfort,*figure,full),"the traditional inventory: the figure's row goes");
  full.hands.tablet.enabled=true;
  full.look.snapTurning=true;
  Check(speed && !SettingShownIn(SettingsView::Comfort,*speed,full),"Full VR, snap on: the smooth turn's speed is gone");
 }
 Check(std::strcmp(SettingDefinitions()[menu.Selected()].iniKey,"SnapTurning")==0,"the first row starts selected");
 Check(!NativePagingShown(menu.Pages()) && NativePagingShown(2) && !NativePagingShown(0),
       "one page hides Previous and Next; two show them");
 Check(kXmlBool[0]==1 && kXmlBool[1]==2,"XML booleans are &false; 1 and &true; 2, never 0 and 1");

 // Turning snap on through the page itself: the follow-up rows appear.
 Writer writer;
 const int snapPlus=kNativeRowBase+2;
 const auto edit=menu.Click(snapPlus,off);
 Check(edit.definition && !std::strcmp(edit.definition->iniKey,"SnapTurning") && edit.value==1.0f,"plus on snap turning proposes on");
 Check(CommitNativeEdit(edit,off,writer)==NativeEditResult::Saved && off.look.snapTurning,"saved and applied");
 menu.Sync(off);
 // The defaults: instant on, vignette on - no speed row.
 Check(SameKeys(menu,off,{"SnapTurning","SnapTurnAngle","SnapTurnInstant","SnapTurnVignette",
                          "SnapTurnVignetteRadius","SnapTurnVignetteStrength","LeftHanded","NoPlayerKnockdown","ExhaustionSounds",
                          "StartGuide"}),
       "snap on offers the follow-ups in table order");
 Check(!std::strcmp(SettingDefinitions()[menu.Selected()].iniKey,"SnapTurning"),"the edited row stays selected");

 // Everything on and eased: ten rows, two pages; the last three rows on page two.
 Config full; full.look.snapTurning=true; full.look.snapTurnInstant=false; full.look.snapTurnVignette=true;
 NativeSettings paged; paged.SetView(SettingsView::Comfort,full);
 Check(paged.Pages()==2,"eleven rows need two pages");
 paged.Click(kNativeNext,full);
 Check(paged.First()==7 && paged.Row(0) && !std::strcmp(paged.Row(0)->iniKey,"LeftHanded") &&
       paged.Row(1) && !std::strcmp(paged.Row(1)->iniKey,"NoPlayerKnockdown") &&
       paged.Row(2) && !std::strcmp(paged.Row(2)->iniKey,"ExhaustionSounds") &&
       paged.Row(3) && !std::strcmp(paged.Row(3)->iniKey,"StartGuide") && !paged.Row(4),
       "the second page holds the last four rows");
 Check(!std::strcmp(SettingDefinitions()[paged.Selected()].iniKey,"LeftHanded"),"paging selects the page's first row");
 // On page two when snap goes off: the page vanishes, the menu comes back
 // to the last page there is, and the still-shown selection stays.
 full.look.snapTurning=false;
 paged.Sync(full);
 Check(paged.Pages()==1 && paged.First()==0,"a vanished page is left for the last one");
 Check(!std::strcmp(SettingDefinitions()[paged.Selected()].iniKey,"LeftHanded"),"its shown selection stays");
 // Selecting a follow-up row, then switching its parent off: the selection
 // moves to the page's first row.
 full.look.snapTurning=true;
 paged.Sync(full);
 paged.Click(kNativeRowBase+6*3,full); // the vignette darkness row
 Check(!std::strcmp(SettingDefinitions()[paged.Selected()].iniKey,"SnapTurnVignetteStrength"),"a follow-up row selected");
 full.look.snapTurnVignette=false;
 paged.Sync(full);
 Check(!std::strcmp(SettingDefinitions()[paged.Selected()].iniKey,"SnapTurning"),"a hidden selection moves to the page's first row");
 full.look.snapTurning=false;
 paged.Sync(full);
 // A selection that stays shown stays selected.
 paged.Click(kNativeRowBase+1*3,full);
 const UInt32 kept=paged.Selected();
 paged.Sync(full);
 Check(paged.Selected()==kept && !std::strcmp(SettingDefinitions()[kept].iniKey,"LeftHanded"),"a shown selection survives a sync");
 Check(paged.CanResetSelected(full)==CanResetSetting(SettingDefinitions()[kept],full),"reset follows the selected row");

 // Back to the whole menu: every row, from the first.
 paged.SetView(SettingsView::All,full);
 Check(paged.View()==SettingsView::All && paged.First()==0 && paged.Selected()==0 &&
       paged.Pages()==(SettingDefinitionCount()+kNativeSettingsRows-1)/kNativeSettingsRows,"the whole menu again");
}

void TestFirstStart() {
 std::printf("The first start's chain: when, the pages, their buttons and words\n");
 using namespace obvr::ui;
 for(unsigned mask=0;mask<64;++mask) {
  const bool full=mask&1, guide=mask&2, place=mask&4, rootUp=mask&8, busy=mask&16, ran=mask&32;
  Check(FirstStartDue(full,guide,place,rootUp,busy,ran)==(full && guide && place && !rootUp && !busy && !ran),
        "the chain begins with Full VR and the guide on, its place in front, no generic menu, nothing busy, not yet this start");
  Check(FirstStartDue(full,guide,place,rootUp,busy,ran,false)==FirstStartDue(full,guide,place,rootUp,busy,ran),
        "not asked for: the same");
  Check(FirstStartDue(full,guide,place,rootUp,busy,ran,true)==(place && !rootUp && !busy),
        "asked for by the main menu's VR button: whatever the mode, the setting and this start's run - but its place in front, no generic menu, nothing busy");
 }
 Check(FirstStartNext(FirstStartPage::Mode)==FirstStartPage::Measure &&
       FirstStartNext(FirstStartPage::Measure)==FirstStartPage::Places &&
       FirstStartNext(FirstStartPage::Places)==FirstStartPage::Stow &&
       FirstStartNext(FirstStartPage::Stow)==FirstStartPage::Practice &&
       FirstStartNext(FirstStartPage::Practice)==FirstStartPage::WhichHand &&
       FirstStartNext(FirstStartPage::Seated)==FirstStartPage::Done &&
       FirstStartNext(FirstStartPage::WhichHand)==FirstStartPage::RunBy &&
       FirstStartNext(FirstStartPage::RunBy)==FirstStartPage::Controls &&
       FirstStartNext(FirstStartPage::Controls)==FirstStartPage::Comfort &&
       FirstStartNext(FirstStartPage::Comfort)==FirstStartPage::Done &&
       FirstStartNext(FirstStartPage::Done)==FirstStartPage::Done,"the choice, measure (with the recenter), the weapon places, which hand, how to run, the controls, comfort, done");
 // The weapon places as gold circles after the T-pose (Nadi, 2026-11-09):
 // Done keeps them, Reset puts them where the T-pose did and stays - no Skip
 // (Nadi, 2026-10-28: no Skip buttons in the guide); Done untouched keeps
 // the T-pose's places.
 Check(ChooseFirstStart(FirstStartPage::Places,kAdjustHandsPrimary)==FirstStartChoice::PlacesKeep &&
       ChooseFirstStart(FirstStartPage::Places,kAdjustHandsReset)==FirstStartChoice::PlacesReset &&
       ChooseFirstStart(FirstStartPage::Places,kAdjustHandsSecondary)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Places,kControlsCardPrimary)==FirstStartChoice::None,
       "the weapon places: Done keeps, Reset resets, nothing else");
 {
  const FirstStartText places=FirstStartTextFor(FirstStartPage::Places);
  Check(std::strcmp(places.title,"Where your weapons hang")==0 && std::strcmp(places.primary,"Done")==0 &&
        std::strcmp(places.reset,"Reset")==0 && places.resetShown && places.secondary[0]==' ' && !places.picture &&
        std::strstr(places.message,"Grab a circle")!=nullptr && std::strstr(places.message,"hips")!=nullptr &&
        !std::strstr(places.message,"Done keeps"),
        "the weapon places: where they hang, grab to move; Done and Reset, not explained (Nadi's words, 2026-11-15)");
  // The circles are on the body, under the eyes (Nadi, 2026-11-10): both
  // windows that show them start by saying where to look.
  Check(std::strncmp(places.message,"Look down",9)==0,"the weapon places' page: it starts with Look down");
  Check(std::strncmp(obvr::ui::kWeaponPlacesWindowMessage,"Look down",9)==0 &&
        std::strstr(obvr::ui::kWeaponPlacesWindowMessage,"Grab a circle")!=nullptr &&
        std::strstr(obvr::ui::kWeaponPlacesWindowMessage,"Done keeps")!=nullptr,
        "the weapon places' window from the settings: it starts with Look down, and says what Done does");
  Check(FirstStartWindow(FirstStartPage::Places)!=nullptr &&
        std::strcmp(FirstStartWindow(FirstStartPage::Places),FirstStartWindow(FirstStartPage::WhichHand))==0,
        "the weapon places: on the adjust-hands window");
  Check(!FirstStartSwitchesOff(FirstStartPage::Places),"Esc on the weapon places: the guide stays on");
 }
 // The stow spot after the weapon places (Nadi, 2026-11-13): the same kind
 // of page - Look down, the gold ring on the body, a grip moves it - with
 // Done and Reset; Reset puts it back and stays, no Skip.
 using Page=FirstStartPage;
 for (Page page : {Page::Mode,Page::Places,Page::Stow,Page::Practice,Page::Seated,Page::WhichHand,Page::RunBy,Page::Tutorial}) {
  for (bool full : {false,true}) {
   const char* words=FirstStartTextFor(page,nullptr,full).message;
   char lines[6][80]{};
   Check(GuideLines(words,lines),"two complete guide sections");
   if (page==Page::Practice) {
    Check(std::strstr(lines[4],"Comfort") && std::strstr(lines[4],"Traditional inventory") &&
          std::strstr(lines[5],"gesture"),"practice explains how to turn the gesture off");
   }
  }
 }
 char invalid[6][80]{};
 Check(!GuideLines("missing",invalid) && !GuideLines("1\n2\n3\n4\n5\n6\n7",invalid) &&
       !GuideLines("1\n2\n\n4\n5\n6",invalid) && !GuideLines("12345678901234567890123456789012345678901234567890123456789012345678901234567890\n2\n3\n4\n5\n6",invalid),
       "refuse missing, extra, empty or oversized lines");
 using Step=obvr::vr::PracticeStep;
 char command[1024];
 for (Step step : {Step::Ready,Step::Retry,Step::Pull,Step::Open,Step::Done}) {
  const auto words=PracticeMessage(step);
  Check(NativeTextCommand("user1",words.action,command,sizeof(command)) &&
        NativeTextCommand("user7",words.heading,command,sizeof(command)) &&
        NativeTextCommand("user8",words.hint,command,sizeof(command)),"all three practice lines reach the menu");
  Check(!std::strchr(words.action,'\n') && !std::strchr(words.hint,'\n'),"one line per instruction");

 }
 Check(ChooseFirstStart(FirstStartPage::Practice,kAdjustHandsPrimary)==FirstStartChoice::Next &&
       ChooseFirstStart(FirstStartPage::Practice,kAdjustHandsSecondary)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Practice,kAdjustHandsReset)==FirstStartChoice::None &&
       FirstStartPlacingOf(FirstStartPage::Practice)==FirstStartPlacing::None &&
       std::strcmp(FirstStartTextFor(FirstStartPage::Practice).primary,"Skip")==0,
       "practice has a single skip button and never moves the ring");
 Check(ChooseFirstStart(FirstStartPage::Stow,kAdjustHandsPrimary)==FirstStartChoice::PlacesKeep &&
       ChooseFirstStart(FirstStartPage::Stow,kAdjustHandsReset)==FirstStartChoice::PlacesReset &&
       ChooseFirstStart(FirstStartPage::Stow,kAdjustHandsSecondary)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Stow,kAdjustHandsClose)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Stow,kControlsCardPrimary)==FirstStartChoice::None,
       "the stow spot: Done keeps, Reset resets, nothing else");
 {
  const FirstStartText stow=FirstStartTextFor(FirstStartPage::Stow);
  Check(std::strcmp(stow.title,"Your inventory ring")==0 && std::strcmp(stow.primary,"Done")==0 &&
        std::strcmp(stow.reset,"Reset")==0 && stow.resetShown && stow.secondary[0]==' ' && !stow.picture &&
        std::strncmp(stow.message,"Look down",9)==0 && std::strstr(stow.message,"ring")!=nullptr &&
        std::strstr(stow.message,"Grab the ring")!=nullptr && std::strstr(stow.message,"inventory")!=nullptr &&
        !std::strstr(stow.message,"pack"),
        "the inventory ring: Look down, the ring, what it is for, grab to move; Done and Reset");
  Check(std::strstr(obvr::ui::kStowWindowMessage,"Grab the ring") && std::strstr(obvr::ui::kStowWindowMessage,"pull them apart") &&
        std::strstr(obvr::ui::kStowWindowMessage,"Done keeps it there")!=nullptr,
        "the inventory ring's window from the settings: move, pull and keep the ring");
  Check(FirstStartWindow(FirstStartPage::Stow)!=nullptr &&
        std::strcmp(FirstStartWindow(FirstStartPage::Stow),FirstStartWindow(FirstStartPage::Places))==0,
        "the stow spot: on the adjust-hands window");
  Check(!FirstStartSwitchesOff(FirstStartPage::Stow),"Esc on the stow spot: the guide stays on");
 }
 // Which placing a page drives: the circles on the weapon places, the ring
 // on the stow spot, nothing on the others.
 Check(FirstStartPlacingOf(FirstStartPage::Places)==FirstStartPlacing::WeaponPlaces &&
       FirstStartPlacingOf(FirstStartPage::Stow)==FirstStartPlacing::StowSpot &&
       FirstStartPlacingOf(FirstStartPage::Mode)==FirstStartPlacing::None &&
       FirstStartPlacingOf(FirstStartPage::Measure)==FirstStartPlacing::None &&
       FirstStartPlacingOf(FirstStartPage::WhichHand)==FirstStartPlacing::None &&
       FirstStartPlacingOf(FirstStartPage::Controls)==FirstStartPlacing::None &&
       FirstStartPlacingOf(FirstStartPage::Done)==FirstStartPlacing::None,
       "the placing pages: the weapon places' circles, the stow ring");
 Check(FirstStartSwitchesOff(FirstStartPage::Comfort),"the chain come through to the comfort page: the guide switches itself off");
 Check(!FirstStartSwitchesOff(FirstStartPage::Mode) && !FirstStartSwitchesOff(FirstStartPage::Measure) &&
       !FirstStartSwitchesOff(FirstStartPage::Seated) && !FirstStartSwitchesOff(FirstStartPage::WhichHand) &&
       !FirstStartSwitchesOff(FirstStartPage::RunBy) && !FirstStartSwitchesOff(FirstStartPage::Controls) &&
       !FirstStartSwitchesOff(FirstStartPage::Done),
       "on any page before it (Esc ended the chain there), kept seated or done: the guide stays on");
 // How to run (Nadi, 2026-10-28: arm swing "default off und es kommt ins
 // onboarding user können dort entscheiden").
 Check(ChooseFirstStart(FirstStartPage::RunBy,kAdjustHandsPrimary)==FirstStartChoice::RunBySwing &&
       ChooseFirstStart(FirstStartPage::RunBy,kAdjustHandsSecondary)==FirstStartChoice::RunByStick &&
       ChooseFirstStart(FirstStartPage::RunBy,kAdjustHandsReset)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::RunBy,kAdjustHandsClose)==FirstStartChoice::None,
       "how to run: Swing arms or Left stick - no Skip (Nadi, 2026-10-28); the hidden buttons are nothing");
 {
  const FirstStartText run=FirstStartTextFor(FirstStartPage::RunBy);
  Check(std::strcmp(run.primary,"Swing arms")==0 && std::strcmp(run.secondary,"Left stick")==0 &&
        !run.resetShown && !run.picture && std::strstr(run.message,"Swing arms")!=nullptr && std::strstr(run.message,"Left stick")!=nullptr,
        "how to run: the two ways, no Skip");
  Check(std::strcmp(run.title,"How do you sprint?")==0 && std::strstr(run.message,"all the way to run")!=nullptr,
        "since the analog walk the push runs: the page asks how to sprint");
  Check(FirstStartWindow(FirstStartPage::RunBy)!=nullptr &&
        std::strcmp(FirstStartWindow(FirstStartPage::RunBy),FirstStartWindow(FirstStartPage::WhichHand))==0,
        "how to run: on the adjust-hands window");
 }
 // The first page explains the two ways and asks (Nadi, 2026-10-29: "der full
 // vr button führt zur T pose. nicht direkt dort. den anderen non full vr
 // button kürzen. statt tpose dort dann erklärungstext").
 Check(ChooseFirstStart(FirstStartPage::Mode,kAdjustHandsPrimary)==FirstStartChoice::Next &&
       ChooseFirstStart(FirstStartPage::Mode,kAdjustHandsSecondary)==FirstStartChoice::Seated &&
       ChooseFirstStart(FirstStartPage::Mode,kAdjustHandsReset)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Mode,kControlsCardPrimary)==FirstStartChoice::None,
       "the choice: Full VR on to the T-pose, Vanilla VR to the vanilla page, nothing else");
 Check(ChooseFirstStart(FirstStartPage::Measure,kAdjustHandsPrimary)==FirstStartChoice::Back &&
       ChooseFirstStart(FirstStartPage::Measure,kAdjustHandsSecondary)==FirstStartChoice::Seated &&
       ChooseFirstStart(FirstStartPage::Measure,kAdjustHandsReset)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Measure,kControlsCardPrimary)==FirstStartChoice::None,
       "measure: Back to the choice, Vanilla VR to the vanilla page - the pose itself goes on, nothing else");
 Check(ChooseFirstStart(FirstStartPage::Seated,kAdjustHandsPrimary)==FirstStartChoice::KeepSeated &&
       ChooseFirstStart(FirstStartPage::Seated,kAdjustHandsSecondary)==FirstStartChoice::Back &&
       ChooseFirstStart(FirstStartPage::Seated,kAdjustHandsReset)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Seated,kControlsCardPrimary)==FirstStartChoice::None,
       "vanilla page: Vanilla VR ends the guide, Back to the choice, nothing else");
 Check(BackPageFrom(FirstStartPage::Measure)==FirstStartPage::Mode && BackPageFrom(FirstStartPage::Seated)==FirstStartPage::Mode,
       "Back from the T-pose and from the vanilla page: the choice");
 // The welcome before the choice and the tutorial's place after the comfort page (Nadi, 2026-11-15).
 {
  Check(FirstStartFirstPage(false)==FirstStartPage::Welcome && FirstStartFirstPage(true)==FirstStartPage::Mode,
        "in front of the main menu the chain begins with the welcome; a hand script's chain in the world with the choice");
  Check(FirstStartNext(FirstStartPage::Welcome)==FirstStartPage::Mode,"the welcome goes on to the choice");
  Check(FirstStartAfterComfort(false)==FirstStartPage::Tutorial && FirstStartAfterComfort(true)==FirstStartPage::Done,
        "the comfort page closed: the tutorial's page in front of the main menu, nothing more in the world");
  Check(FirstStartNext(FirstStartPage::Tutorial)==FirstStartPage::Done,"the tutorial's page ends the guide");
  Check(ChooseFirstStart(FirstStartPage::Welcome,kAdjustHandsPrimary)==FirstStartChoice::Next &&
        ChooseFirstStart(FirstStartPage::Welcome,kAdjustHandsSecondary)==FirstStartChoice::None &&
        ChooseFirstStart(FirstStartPage::Welcome,kAdjustHandsReset)==FirstStartChoice::None,
        "the welcome: its one button goes on, nothing else");
  Check(ChooseFirstStart(FirstStartPage::Tutorial,kAdjustHandsPrimary)==FirstStartChoice::Next &&
        ChooseFirstStart(FirstStartPage::Tutorial,kAdjustHandsSecondary)==FirstStartChoice::None &&
        ChooseFirstStart(FirstStartPage::Tutorial,kControlsCardPrimary)==FirstStartChoice::None,
        "the tutorial's page: its one button goes on to the main menu, nothing else");
  const FirstStartText welcome=FirstStartTextFor(FirstStartPage::Welcome);
  Check(std::strcmp(welcome.title," ")==0 && std::strcmp(welcome.message," ")==0 && std::strcmp(welcome.primary,"Start")==0 &&
        std::strcmp(welcome.secondary," ")==0 && !welcome.resetShown && !welcome.picture && welcome.logo,"the welcome: the mark alone - no title, no text - and Start (2026-11-15)");
  {
   bool other=false;
   for (FirstStartPage page : {FirstStartPage::Mode,FirstStartPage::Measure,FirstStartPage::Places,FirstStartPage::Stow,FirstStartPage::Seated,
                               FirstStartPage::WhichHand,FirstStartPage::RunBy,FirstStartPage::Controls,FirstStartPage::Tutorial}) {
    other=other || FirstStartTextFor(page).logo;
   }
   Check(!other,"no other page shows the mark");
  }
  const FirstStartText tutorial=FirstStartTextFor(FirstStartPage::Tutorial);
  // How the settings open, by the way of playing (Nadi, 2026-11-16): the sticks in Full VR, the keyboard's
  // keys in Vanilla VR - Insert for the settings, Delete for what it does, the recenter.
  const FirstStartText readyFull=FirstStartTextFor(FirstStartPage::Tutorial,nullptr,true);
  const FirstStartText readyVanilla=FirstStartTextFor(FirstStartPage::Tutorial,nullptr,false);
  Check(std::strstr(readyFull.message,"Click both sticks at once to open the OBVR settings.")!=nullptr &&
        std::strstr(readyFull.message,"Insert")==nullptr && std::strstr(readyFull.message,"Delete")==nullptr,
        "Full VR: the last page names both sticks, no keyboard key");
  Check(std::strstr(readyVanilla.message,"Press Insert to open the OBVR settings.")!=nullptr &&
        std::strstr(readyVanilla.message,"Delete recenters your view.")!=nullptr &&
        std::strstr(readyVanilla.message,"stick")==nullptr,
        "Vanilla VR: Insert for the settings and Delete for the recenter, no sticks");
  Check(std::strstr(readyFull.message,"VR in the main menu runs this guide again.")!=nullptr &&
        std::strstr(readyVanilla.message,"VR in the main menu runs this guide again.")!=nullptr &&
        std::strstr(readyFull.message,"Settings")==readyFull.message &&
        std::strstr(readyVanilla.message,"Settings")==readyVanilla.message,
        "both begin the same and say how the guide comes again");
  Check(std::strstr(readyFull.message,"Hit New")==nullptr && std::strstr(readyVanilla.message,"Hit New")==nullptr,
        "neither tells the player to hit New (taken out, Nadi 2026-11-16)");
  Check(std::strcmp(tutorial.message,readyFull.message)==0,"without a word on the mode: Full VR's page");
  Check(std::strcmp(FirstStartTextFor(FirstStartPage::Mode,nullptr,true).message,FirstStartTextFor(FirstStartPage::Mode,nullptr,false).message)==0 &&
        std::strcmp(FirstStartTextFor(FirstStartPage::Seated,nullptr,true).message,FirstStartTextFor(FirstStartPage::Seated,nullptr,false).message)==0,
        "the mode changes only the last page's words");
  for(const FirstStartText* ready : {&readyFull,&readyVanilla}) {
   bool fits=true;
   unsigned run=0;
   for(const char* c=ready->message; *c; ++c) {
    run=*c=='\n' ? 0 : run+1;
    fits=fits && run<=58;
   }
   Check(fits,"every line of the last page within the window's 58 characters");
  }
  Check(std::strcmp(tutorial.title,"You're ready")==0 && std::strlen(tutorial.message)>40 && std::strcmp(tutorial.primary,"Main menu")==0 &&
        std::strcmp(tutorial.secondary," ")==0 && !tutorial.resetShown && !tutorial.picture,"the tutorial page's words: one button, to the main menu");
  Check(FirstStartWindow(FirstStartPage::Welcome)!=nullptr &&
        std::strcmp(FirstStartWindow(FirstStartPage::Welcome),FirstStartWindow(FirstStartPage::Mode))==0 &&
        std::strcmp(FirstStartWindow(FirstStartPage::Tutorial),FirstStartWindow(FirstStartPage::Mode))==0,"both on the adjust-hands window");
  Check(!FirstStartSwitchesOff(FirstStartPage::Welcome) && !FirstStartSwitchesOff(FirstStartPage::Tutorial),
        "neither switches the guide off: Esc on the welcome leaves it on, and at the tutorial's page it is off already");
  Check(FirstStartPlacingOf(FirstStartPage::Welcome)==FirstStartPlacing::None && FirstStartPlacingOf(FirstStartPage::Tutorial)==FirstStartPlacing::None,
        "neither places anything");
  Check(FirstStartEnds(FirstStartPage::Done) && !FirstStartEnds(FirstStartPage::Tutorial) && !FirstStartEnds(FirstStartPage::Comfort) &&
        !FirstStartEnds(FirstStartPage::Welcome),"the chain is over at Done alone");
 }
 {
  const FirstStartText mode=FirstStartTextFor(FirstStartPage::Mode);
  const FirstStartText standing=FirstStartTextFor(FirstStartPage::Measure);
  const FirstStartText seated=FirstStartTextFor(FirstStartPage::Seated);
  const FirstStartText done=FirstStartTextFor(FirstStartPage::Measure,"Eyes 1.72 m.");
  Check(standing.picture && done.picture && !mode.picture && !seated.picture && !FirstStartTextFor(FirstStartPage::WhichHand).picture,
        "the T-pose's drawing on the measure page, asked or again, and on no other (2026-10-22)");
  Check(std::strcmp(mode.primary,"Full VR")==0 && std::strcmp(mode.secondary,"Vanilla VR")==0 && !mode.resetShown &&
        std::strncmp(mode.message,"Full VR\n",8)==0 && std::strstr(mode.message,"\nVanilla VR\n") &&
        std::strstr(mode.message,"gamepad") && std::strstr(mode.message,"measurement") && std::strstr(mode.message,"switch later"),
        "the choice: both ways under their names, the measurement next for Full VR, that it switches later");
  Check(std::strcmp(standing.title,"Strike a T-pose")==0 && std::strstr(standing.message,"both triggers") &&
        std::strstr(standing.message,"forward") && !std::strstr(standing.message,"Vanilla") &&
        std::strcmp(standing.primary,"Back")==0 && std::strcmp(standing.secondary,"Vanilla VR")==0,
        "measure: the pose, the triggers, that the look becomes forward; Back and Vanilla VR");
  Check(!std::strstr(seated.message,"Full VR") && std::strstr(seated.message,"Gamepad") && std::strstr(seated.message,"settings anytime") &&
        std::strcmp(seated.title,"Vanilla VR")==0 && std::strcmp(seated.primary,"Vanilla VR")==0 &&
        std::strcmp(seated.secondary,"Back")==0 && !seated.resetShown,
        "vanilla page: says what Vanilla VR is, and that it switches anytime; Back goes back");
  Check(std::strcmp(done.title,"Once more")==0 && std::strcmp(done.message,"Eyes 1.72 m.")==0,
        "refused: the frame's words shown, the page asks again");
  Check(ChooseFirstStartMeasured(true)==FirstStartChoice::Next && ChooseFirstStartMeasured(false)==FirstStartChoice::None,
        "measured: on to which hand without a page of its own; refused: the measure page stays with the reason");
  Check(FirstStartWindow(FirstStartPage::Measure)!=nullptr &&
        std::strcmp(FirstStartWindow(FirstStartPage::Mode),FirstStartWindow(FirstStartPage::WhichHand))==0 &&
        std::strcmp(FirstStartWindow(FirstStartPage::Measure),FirstStartWindow(FirstStartPage::WhichHand))==0 &&
        std::strcmp(FirstStartWindow(FirstStartPage::Seated),FirstStartWindow(FirstStartPage::WhichHand))==0,
        "the choice, the measure and the vanilla pages on the adjust-hands window");
 }
 Check(ChooseFirstStart(FirstStartPage::WhichHand,kAdjustHandsPrimary)==FirstStartChoice::Right &&
       ChooseFirstStart(FirstStartPage::WhichHand,kAdjustHandsSecondary)==FirstStartChoice::Left &&
       ChooseFirstStart(FirstStartPage::WhichHand,kAdjustHandsReset)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::WhichHand,kAdjustHandsClose)==FirstStartChoice::None,
       "which hand: Right or Left - no Skip (Nadi, 2026-10-28); the hidden buttons are nothing");
 Check(ChooseFirstStart(FirstStartPage::Controls,kControlsCardPrimary)==FirstStartChoice::Turn &&
       ChooseFirstStart(FirstStartPage::Controls,kControlsCardSecondary)==FirstStartChoice::Next &&
       ChooseFirstStart(FirstStartPage::Controls,kAdjustHandsPrimary)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Controls,-1)==FirstStartChoice::None,
       "the card: Next and Back turn its page, Close goes on, the other window's buttons are nothing");
 Check(ChooseFirstStart(FirstStartPage::Comfort,kAdjustHandsPrimary)==FirstStartChoice::None &&
       ChooseFirstStart(FirstStartPage::Done,kControlsCardPrimary)==FirstStartChoice::None,"comfort and done take no button");
 const FirstStartText hand=FirstStartTextFor(FirstStartPage::WhichHand);
  Check(std::strstr(hand.title,"sword hand")!=nullptr && std::strcmp(hand.primary,"Right")==0 &&
       std::strcmp(hand.secondary,"Left")==0 && !hand.resetShown &&
       std::strstr(hand.message,"sword") && std::strstr(hand.message,"shield"),
       "which hand: Right and Left, no Skip, explains both hands");
 Check(std::strcmp(FirstStartTextFor(FirstStartPage::WhichHand,"measured").title,hand.title)==0,"a measurement changes only its own page");
 Check(FirstStartWindow(FirstStartPage::Measure)!=nullptr &&
       std::strcmp(FirstStartWindow(FirstStartPage::Measure),FirstStartWindow(FirstStartPage::WhichHand))==0 &&
       std::strstr(FirstStartWindow(FirstStartPage::Controls),"OBVR_Controls.xml")!=nullptr &&
       FirstStartWindow(FirstStartPage::Comfort)==nullptr && FirstStartWindow(FirstStartPage::Done)==nullptr,
       "two pages share the adjust-hands window, the card has its own, comfort and done have none");
 // The guide's switch is on the comfort page, where the chain ends.
 obvr::Config config;
 bool shown=false;
 for (unsigned i=0;i<SettingDefinitionCount();++i) {
  const SettingDefinition& d=SettingDefinitions()[i];
  if (std::strcmp(d.iniSection,"Onboarding")==0 && std::strcmp(d.iniKey,"StartGuide")==0)
   shown=SettingShownIn(SettingsView::Comfort,d,config);
 }
 Check(shown,"the Start guide row is on the comfort page");
}

// The start guide's combat page (2026-11-20): Full VR only, the grip toggle
// (2026-11-25), the kick, the foes and the cuts, the cuts' blood and wounds
// while the cuts are on; and the
// pages' order - the comfort page in Full VR brings it, nothing else does.
// The rows the start guide's pages offer, pinned beside the guide's revision
// (ui/GuideRevision.h; Nadi, 2026-11-25: new toggles in the guide bring it
// back once). Every row the comfort or the combat page shows in any of the
// settings that decide them, as "Section.Key".
void TestGuideRevision() {
 std::printf("The guide's rows, pinned beside its revision\n");
 Check(GuideComesBack(0,kGuideRevision) && GuideComesBack(kGuideRevision-1,kGuideRevision) &&
       !GuideComesBack(kGuideRevision,kGuideRevision) && !GuideComesBack(kGuideRevision+1,kGuideRevision),
       "the guide comes back for an INI that names none or an older revision, never for this one or a newer");
 std::string offered;
 for(UInt32 i=0;i<SettingDefinitionCount();++i) {
  const auto& d=SettingDefinitions()[i];
  bool shown=false;
  for(unsigned mask=0;mask<2048 && !shown;++mask) {
   obvr::Config c;
   c.look.snapTurning=mask&1; c.look.snapTurnInstant=mask&2; c.look.snapTurnVignette=mask&4;
   c.fullVrMode=(mask&8)!=0; c.hands.teleport.enabled=(mask&16)!=0; c.hands.teleport.instant=(mask&32)!=0;
   c.look.exhaustion.enabled=(mask&64)!=0; c.hands.dismember.enabled=(mask&128)!=0;
   c.hands.tablet.enabled=(mask&256)!=0; c.hands.stow.enabled=(mask&512)!=0;
   shown=SettingShownIn(SettingsView::Comfort,d,c) || SettingShownIn(SettingsView::Combat,d,c) ||
        SettingShownIn(SettingsView::Riding,d,c);
  }
  if(shown) offered+=std::string(d.iniSection)+"."+d.iniKey+" ";
 }
 // Change these and raise kGuideRevision together: a player who kept their
 // OBVR.ini then meets the new rows once (the packer raises it for a beta
 // anyway; tools/package-release.py).
 const char* const pinned=
  "Hands.LeftHanded Look.SnapTurning Look.SnapTurnAngle Look.SnapTurnInstant Look.SnapTurnSpeed Look.SnapTurnVignette "
  "Look.SnapTurnVignetteRadius Look.SnapTurnVignetteStrength Hands.TurnSpeed Hands.SneakIndicator Hands.WalkDirection Hands.Reins "
  "Tablet.Enabled Tablet.Figure Tablet.Unroll Hands.TakeOnlyByHand Locomotion.TeleportInstant Locomotion.TeleportVignette "
  "Look.NoPlayerKnockdown Look.ExhaustionSounds Look.ExhaustionHeavyWeapon Onboarding.Hints Onboarding.StartGuide "
  "Hands.GripToggle Hands.Kick Hands.CombatRing Hands.EnemyAttackSpeed Hands.Dismemberment Hands.DismemberBlood "
  "Hands.DismemberCaps Look.HorseBob ";
 // The same set in any order: each pinned row offered, nothing offered beyond them.
 bool same=true; std::string rest=offered;
 const char* p=pinned;
 while(*p) {
  const char* end=std::strchr(p,' ');
  const std::string row(p,end-p);
  const std::string::size_type at=(" "+rest).find(" "+row+" ");
  if(at==std::string::npos) { same=false; std::printf("    pinned, not offered: %s\n",row.c_str()); }
  else rest.erase(at,row.size()+1);
  p=end+1;
 }
 if(!rest.empty()) { same=false; std::printf("    offered, not pinned: %s\n",rest.c_str()); }
 Check(same && kGuideRevision==6,
       "the guide's rows are the ones pinned at revision 6 - a change raises kGuideRevision and pins them anew");
}

void TestRidingView() {
 std::printf("Riding page view\n");
 for(unsigned full=0;full<2;++full) {
  Config c; c.fullVrMode=full!=0;
  unsigned shown=0;
  for(UInt32 i=0;i<SettingDefinitionCount();++i) {
   const auto& d=SettingDefinitions()[i];
   const bool expected=full && ((!std::strcmp(d.iniSection,"Hands") && !std::strcmp(d.iniKey,"Reins")) ||
                                (!std::strcmp(d.iniSection,"Look") && !std::strcmp(d.iniKey,"HorseBob")));
   const bool riding=SettingShownIn(SettingsView::Riding,d,c);
   Check(riding==expected,"a riding row shows exactly in Full VR: the reins and the saddle's bob");
   Check(!(riding && (SettingShownIn(SettingsView::Comfort,d,c) || SettingShownIn(SettingsView::Combat,d,c))),
         "no riding row is on another of the guide's pages");
   shown+=riding;
  }
  Check(shown==(full ? 2u : 0u),"the riding page's row count");
 }
 Config full; full.fullVrMode=true;
 NativeSettings menu; menu.SetView(SettingsView::Riding,full);
 Check(menu.View()==SettingsView::Riding && menu.Pages()==1,"the riding page is one page");
 Check(SameKeys(menu,full,{"Reins","HorseBob"}),"the reins or the stick first, then the saddle's bob");
 Config vanilla;
 NativeSettings none; none.SetView(SettingsView::Riding,vanilla);
 Check(!none.Row(0),"Vanilla VR: the riding page has no rows");
}

void TestCombatView() {
 std::printf("Combat page view\n");
 const char* const always[]={"GripToggle","Kick","CombatRing","EnemyAttackSpeed","Dismemberment"};
 for(unsigned mask=0;mask<4;++mask) {
  Config c; c.fullVrMode=(mask&1)!=0; c.hands.dismember.enabled=(mask&2)==0;
  const bool full=(mask&1)!=0, cuts=(mask&2)==0;
  unsigned shown=0;
  for(UInt32 i=0;i<SettingDefinitionCount();++i) {
   const auto& d=SettingDefinitions()[i];
   bool expected=false;
   if(!std::strcmp(d.iniSection,"Hands")) {
    for(const char* key : always) expected=expected || !std::strcmp(d.iniKey,key);
    if(!std::strcmp(d.iniKey,"DismemberBlood") || !std::strcmp(d.iniKey,"DismemberCaps")) expected=cuts;
    expected=expected && full;
   }
   const bool combat=SettingShownIn(SettingsView::Combat,d,c);
   Check(combat==expected,"a combat row shows exactly in Full VR, the cuts' gore while the cuts are on");
   Check(!(combat && SettingShownIn(SettingsView::Comfort,d,c)),"no row is on both of the guide's pages");
   shown+=combat;
  }
  Check(shown==(full ? 5+(cuts?2:0) : 0),"the combat page's row count for each combination");
 }
 Config full; full.fullVrMode=true;
 NativeSettings menu; menu.SetView(SettingsView::Combat,full);
 Check(menu.View()==SettingsView::Combat && menu.Pages()==1,"the combat page is one page - seven rows");
 Check(SameKeys(menu,full,{"GripToggle","Kick","CombatRing","EnemyAttackSpeed","Dismemberment","DismemberBlood","DismemberCaps"}),
       "the grip toggle, the kick, the foes, the cuts and their gore, in that order");
 full.hands.dismember.enabled=false;
 NativeSettings noCuts; noCuts.SetView(SettingsView::Combat,full);
 Check(SameKeys(noCuts,full,{"GripToggle","Kick","CombatRing","EnemyAttackSpeed","Dismemberment"}),
       "the cuts off: their blood and wounds go, the switch to turn them back on stays");
 // A plus on Dismemberment there brings the gore's rows back.
 const auto edit=noCuts.Click(kNativeRowBase+4*3+2,full);
 Writer writer;
 Check(edit.definition && !std::strcmp(edit.definition->iniKey,"Dismemberment") && edit.value==1.0f &&
       CommitNativeEdit(edit,full,writer)==NativeEditResult::Saved && full.hands.dismember.enabled,"plus on the cuts turns them on");
 noCuts.Sync(full);
 Check(noCuts.Row(5) && !std::strcmp(noCuts.Row(5)->iniKey,"DismemberBlood"),"and their blood and wounds come back");
 // Which page follows which, and the titles and the Continue button's pages.
 Check(GuidePageAfter(SettingsView::Comfort,true)==SettingsView::Combat &&
       GuidePageAfter(SettingsView::Combat,true)==SettingsView::Riding &&
       GuidePageAfter(SettingsView::Riding,true)==SettingsView::All &&
       GuidePageAfter(SettingsView::Comfort,false)==SettingsView::All &&
       GuidePageAfter(SettingsView::Combat,false)==SettingsView::All &&
       GuidePageAfter(SettingsView::Sections,true)==SettingsView::All &&
       GuidePageAfter(SettingsView::All,true)==SettingsView::All,
       "Full VR: comfort, then combat, then riding, then none; Vanilla VR and the menu's own views: none");
 Check(GuideView(SettingsView::Comfort) && GuideView(SettingsView::Combat) && GuideView(SettingsView::Riding) &&
       !GuideView(SettingsView::Sections) && !GuideView(SettingsView::All),"the guide's pages are comfort, combat and riding");
 Check(!std::strcmp(GuideViewTitle(SettingsView::Combat),"Combat (OBVR)") &&
       !std::strcmp(GuideViewTitle(SettingsView::Comfort),"Comfort (OBVR)") &&
       !std::strcmp(GuideViewTitle(SettingsView::Riding),"Riding (OBVR)") && !GuideViewTitle(SettingsView::Sections) &&
       !GuideViewTitle(SettingsView::All),"their titles, and none for the menu's own views");
 // Vanilla VR has no combat page: empty, one page, nothing selected to edit.
 Config vanilla;
 NativeSettings none; none.SetView(SettingsView::Combat,vanilla);
 Check(!none.Row(0),"Vanilla VR: the combat page has no rows");
 // The page asked for is taken by the step that comes, opened or skipped: a
 // comfort page asked for later is never a combat page left over.
 SettingsView next=SettingsView::Combat;
 Check(TakeGuideView(next)==SettingsView::Combat && next==SettingsView::Comfort,"the combat page taken, the comfort page next");
 Check(TakeGuideView(next)==SettingsView::Comfort && next==SettingsView::Comfort,"and the comfort page after it");
 Check(!std::strcmp(GuideViewName(SettingsView::Combat),"combat") && !std::strcmp(GuideViewName(SettingsView::Riding),"riding") && !std::strcmp(GuideViewName(SettingsView::Comfort),"comfort") &&
       !std::strcmp(GuideViewName(SettingsView::Sections),"settings") && !std::strcmp(GuideViewName(SettingsView::All),"settings"),
       "the pages' names in the log");
}

// Every gameplay switch OBVR adds has its row (Nadi, 2026-11-07: "Und im obvr
// Menü??" - four were in the INI only): a toggle that reads its field and
// writes it back.
void TestFeatureSwitchesInMenu() {
 std::printf("Every feature switch in the menu\n");
 const char* const keys[]={"EatAtMouth","TorchDrop","ThrowNoise","FittedBodyCapsules","Yield","Kick","ShieldBash"};
 for (const char* key : keys) {
  const SettingDefinition* row=nullptr;
  for (UInt32 i=0;i<SettingDefinitionCount();++i) {
   if (!std::strcmp(SettingDefinitions()[i].iniSection,"Hands") && !std::strcmp(SettingDefinitions()[i].iniKey,key)) row=&SettingDefinitions()[i];
  }
  char what[96];
  std::snprintf(what,sizeof(what),"[Hands] %s: a toggle row that switches its field off and on",key);
  bool ok=row!=nullptr && row->kind==ItemKind::Toggle && row->Read && row->Write;
  if (ok) {
   Config c;
   row->Write(c,0.0f);
   ok=row->Read(c)==0.0f;
   row->Write(c,1.0f);
   ok=ok && row->Read(c)==1.0f;
  }
  Check(ok,what);
 }
}

void TestControlsCard() {
 std::printf("The controls card: its pages, buttons and the settings row\n");
 using namespace obvr::ui;
 const ControlsCardPage pages[kControlsCardPages]={ControlsCardPage::WeaponButtons,ControlsCardPage::WeaponPlaces,
  ControlsCardPage::OtherButtons,ControlsCardPage::Holding,ControlsCardPage::BothHands};
 bool drawingSeen[kControlsCardDrawings]={};
 for (int leftHanded=0;leftHanded<2;++leftHanded) {
  const ControlsCardText weapon=ControlsCardFor(ControlsCardPage::WeaponButtons,leftHanded!=0);
  const ControlsCardText places=ControlsCardFor(ControlsCardPage::WeaponPlaces,leftHanded!=0);
  const ControlsCardText other=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0);
  Check(std::strcmp(weapon.title,"Your weapon hand 1/5")==0 && std::strcmp(places.title,"Drawing weapons 2/5")==0 &&
        std::strcmp(other.title,"Your other hand 3/5")==0,
        "the hands' pages are titled by the hand's role, as Nadi took them (2026-11-15) - the drawing shows the side");
  bool filled=true, fits=true, numbered=true, buttons=true, door=false, chest=false, neverPicksUp=false;
  for (UInt32 p=0;p<kControlsCardPages;++p) {
   const ControlsCardText t=ControlsCardFor(pages[p],leftHanded!=0);
   char number[8]={' ',static_cast<char>('1'+p),'/','5','\0'};
   numbered=numbered && std::strstr(t.title,number)!=nullptr;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    filled=filled && t.lines[i] && t.lines[i][0];
    fits=fits && t.lines[i] && std::strlen(t.lines[i])<=kControlsCardLineMax;
    door=door || std::strstr(t.lines[i],"door")!=nullptr;
    chest=chest || std::strstr(t.lines[i],"chest")!=nullptr;
    neverPicksUp=neverPicksUp || std::strstr(t.lines[i],"never picks up")!=nullptr;  // gone since 2026-11-15
   }
   buttons=buttons && std::strcmp(t.secondary,"Close")==0 &&
           std::strcmp(t.primary,p+1<kControlsCardPages ? "Next" : "Start over")==0;
   Check(t.drawing<kControlsCardDrawings && t.drawing==2*p+(leftHanded ? 1u : 0u),
         "each page shows its own drawing, the left-hander's beside the right-hander's");
   drawingSeen[t.drawing]=true;
  }
  Check(filled,"five lines a page, none empty");
  Check(fits,"no line longer than the card's width takes on one line (56 characters)");
  Check(numbered,"each title numbers its page of five");
  Check(buttons,"Next on the first four pages, Start over on the last, Close on all");
  Check(door && chest && !neverPicksUp,
        "the card says the door is A and the chest keeps a held item; A's 'never picks up' is gone (Nadi, 2026-11-15)");
 }
 // An Index (2026-10-22): its own drawings on the pages that show the
 // controllers, its rings on the trackpads held; the other pages as they are.
 for (int leftHanded=0;leftHanded<2;++leftHanded) {
  bool fits=true;
  for (UInt32 p=0;p<kControlsCardPages;++p) {
   const ControlsCardText t=ControlsCardFor(pages[p],leftHanded!=0,true);
   const ControlsCardText plain=ControlsCardFor(pages[p],leftHanded!=0,false);
   const bool shows=pages[p]==ControlsCardPage::WeaponButtons || pages[p]==ControlsCardPage::OtherButtons ||
                    pages[p]==ControlsCardPage::BothHands;
   const UInt32 wanted=shows ? 10u+2u*(p/2u)+(leftHanded ? 1u : 0u) : plain.drawing;
   Check(t.drawing==wanted && t.drawing<kControlsCardDrawings,
         "an Index: the controllers' pages show the Index drawings, the others their own");
   drawingSeen[t.drawing]=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) fits=fits && t.lines[i] && std::strlen(t.lines[i])<=kControlsCardLineMax;
  }
  Check(fits,"an Index's lines fit the card too");
  {
   // The fist (2026-11-25): an Index makes it with its fingers, any other controller with the trigger.
   const ControlsCardText indexPlaces=ControlsCardFor(ControlsCardPage::WeaponPlaces,leftHanded!=0,true);
   const ControlsCardText touchPlaces=ControlsCardFor(ControlsCardPage::WeaponPlaces,leftHanded!=0,false);
   bool indexFist=false, touchTrigger=false, touchFist=false;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    indexFist=indexFist || std::strcmp(indexPlaces.lines[i],"Make a fist to fight bare-handed.")==0;
    touchTrigger=touchTrigger || std::strcmp(touchPlaces.lines[i],"Hold the trigger to fight bare-handed.")==0;
    touchFist=touchFist || std::strstr(touchPlaces.lines[i],"Make a fist")!=nullptr;
   }
   Check(indexFist && touchTrigger && !touchFist,
         "the fist on the card: a fist on an Index, the trigger held on any other controller");
  }
  {
   const ControlsCardText stick=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,false);
   const ControlsCardText swing=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,true);
   const ControlsCardText ringsStick=ControlsCardFor(ControlsCardPage::BothHands,leftHanded!=0,false,false);
   const ControlsCardText ringsSwing=ControlsCardFor(ControlsCardPage::BothHands,leftHanded!=0,false,true);
   bool stickRun=false, swingRun=false, ringRun=false, ringNoRun=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    stickRun=stickRun || std::strstr(stick.lines[i],"Click it in: run")!=nullptr;
    swingRun=swingRun || std::strstr(swing.lines[i],"Swing your arms: run")!=nullptr;
    ringRun=ringRun || std::strstr(ringsStick.lines[i],"run")!=nullptr;
    ringNoRun=ringNoRun && std::strstr(ringsSwing.lines[i],"run")==nullptr;
   }
   Check(stickRun && swingRun && !ringRun && ringNoRun,
         "the card says how you run on the other hand's page: the stick clicked in, or the arms swung (ArmSwingRun); the rings' page not again");
  }
  {
   // The quick save's chord (vr/QuickSaveChord.h) on every variant of the page.
   bool saySave=true;
   for (int k=0;k<2;++k) for (int s=0;s<2;++s) {
    const ControlsCardText o=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,s!=0,k!=0);
    bool said=false;
    for (UInt32 i=0;i<kControlsCardLines;++i) said=said || std::strstr(o.lines[i],"Hold with B / Y: quick save")!=nullptr;
    saySave=saySave && said;
   }
   Check(saySave,"the other hand's page says the quick save: A / X held with B / Y");
  }
  {
   // The analog walk with its sprint (vr/AnalogWalkLogic.h): the push runs,
   // the stick pressed in - or both arms swung - sprints.
   const ControlsCardText stickSprint=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,false,false,true);
   const ControlsCardText armsSprint=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,true,true,true);
   const ControlsCardText ringsSprint=ControlsCardFor(ControlsCardPage::BothHands,leftHanded!=0,false,false,false,true);
   bool stickSaid=false, armsSaid=false, ringSaid=false, fits=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    stickSaid=stickSaid || std::strstr(stickSprint.lines[i],"all the way to run. Click: sprint")!=nullptr;
    armsSaid=armsSaid || std::strstr(armsSprint.lines[i],"all the way to run. Arms: sprint")!=nullptr;
    ringSaid=ringSaid || std::strstr(ringsSprint.lines[i],"sprint")!=nullptr;
    fits=fits && std::strlen(stickSprint.lines[i])<=kControlsCardLineMax && std::strlen(armsSprint.lines[i])<=kControlsCardLineMax &&
         std::strlen(ringsSprint.lines[i])<=kControlsCardLineMax;
   }
   Check(stickSaid && armsSaid && !ringSaid && fits,
         "the sprint: the other hand's page says the push runs and the click (or the arms) sprints, the rings' page not again; the lines fit");
  }
  {
   // The kick on the right stick's flick ([Hands] Kick): the card says so, the
   // weapon B jumps and the other B held is the pause menu, with or without it.
   const ControlsCardText weaponKick=ControlsCardFor(ControlsCardPage::WeaponButtons,leftHanded!=0,false,false,true);
   const ControlsCardText weaponOld=ControlsCardFor(ControlsCardPage::WeaponButtons,leftHanded!=0,false,false,false);
   const ControlsCardText otherKick=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,false,true);
   const ControlsCardText otherKickSwing=ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,true,true);
   bool kickSaid=false, jumpB=false, oldPause=false, holdPause=false, holdPauseSwing=false, swingRun=false, fits=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    kickSaid=kickSaid || std::strstr(weaponKick.lines[i],"Flick up: kick")!=nullptr;
    jumpB=jumpB || (std::strstr(weaponKick.lines[i],"B: jump")!=nullptr);
    oldPause=oldPause || std::strstr(weaponOld.lines[i],"B: jump")!=nullptr;
    holdPause=holdPause || std::strstr(otherKick.lines[i],"ring fills: pause")!=nullptr;
    holdPauseSwing=holdPauseSwing || std::strstr(otherKickSwing.lines[i],"ring fills: pause")!=nullptr;
    swingRun=swingRun || std::strstr(otherKickSwing.lines[i],"Swing your arms: run")!=nullptr;
    fits=fits && std::strlen(weaponKick.lines[i])<=kControlsCardLineMax && std::strlen(otherKick.lines[i])<=kControlsCardLineMax;
   }
   Check(kickSaid && jumpB && holdPause && holdPauseSwing && swingRun && fits,
         "Kick on: the flick kicks, the weapon B jumps, the other B held is the pause menu, the lines fit");
   Check(oldPause,"Kick off: the weapon B jumps as well");
  }
  {
   // OBVR_Controls.ini (vr/ButtonBindings.h): the buttons' lines say what the
   // file bound; the defaults leave the card as it was.
   using namespace obvr::vr;
   const ControlBindings defaults=DefaultControlBindings(true);
   bool same=true;
   for (UInt32 p=0;p<kControlsCardPages;++p) {
    const ControlsCardText a=ControlsCardFor(pages[p],leftHanded!=0,false,false,true);
    const ControlsCardText b=ControlsCardWithBindings(ControlsCardFor(pages[p],leftHanded!=0,false,false,true),pages[p],true,defaults);
    for (UInt32 i=0;i<kControlsCardLines;++i) same=same && std::strcmp(a.lines[i],b.lines[i])==0;
   }
   Check(same,"the default bindings: the card unchanged");
   ControlBindingFile file;
   file.set[static_cast<UInt32>(ControlAction::Jump)]=ParseControlSources("RightB",file.sources[static_cast<UInt32>(ControlAction::Jump)]);
   file.set[static_cast<UInt32>(ControlAction::Kick)]=ParseControlSources("LeftA",file.sources[static_cast<UInt32>(ControlAction::Kick)]);
   file.set[static_cast<UInt32>(ControlAction::TogglePov)]=ParseControlSources("RightAHold",file.sources[static_cast<UInt32>(ControlAction::TogglePov)]);
   const ControlBindings bound=ResolveControlBindings(file,true,nullptr);
   const ControlsCardText weapon=ControlsCardWithBindings(ControlsCardFor(ControlsCardPage::WeaponButtons,leftHanded!=0,false,false,true),ControlsCardPage::WeaponButtons,true,bound);
   const ControlsCardText other=ControlsCardWithBindings(ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,false,true),ControlsCardPage::OtherButtons,true,bound);
   bool bJumps=false, aHeld=false, flick=false, aKicks=false, pauseHeld=false, fits=true, filled=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) {
    bJumps=bJumps || std::strstr(weapon.lines[i],"B: jump")!=nullptr;
    aHeld=aHeld || std::strstr(weapon.lines[i],"A: use. Hold: switch view")!=nullptr;
    flick=flick || std::strstr(weapon.lines[i],"Flick up: nothing. Flick down: sneak")!=nullptr;
    aKicks=aKicks || std::strstr(other.lines[i],"A / X: kick")!=nullptr;
    pauseHeld=pauseHeld || std::strstr(other.lines[i],"B / Y: menus. Hold until the ring fills: pause")!=nullptr;
    fits=fits && std::strlen(weapon.lines[i])<=kControlsCardLineMax && std::strlen(other.lines[i])<=kControlsCardLineMax;
    filled=filled && weapon.lines[i][0] && other.lines[i][0];
   }
   Check(bJumps && aHeld && flick,"Jump=RightB, TogglePov=RightAHold: the weapon page says the B jumps, the A held switches the view, the flick is free");
   Check(aKicks && pauseHeld,"Kick=LeftA: the other page says the A kicks; its B, as by default, Tab and held the pause menu");
   Check(fits && filled,"the written lines fit the card");
   // The longest phrases on one button still fit.
   ControlBindingFile longest;
   longest.set[static_cast<UInt32>(ControlAction::TogglePov)]=ParseControlSources("LeftA",longest.sources[static_cast<UInt32>(ControlAction::TogglePov)]);
   longest.set[static_cast<UInt32>(ControlAction::PauseMenu)]=ParseControlSources("LeftAHold",longest.sources[static_cast<UInt32>(ControlAction::PauseMenu)]);
   longest.set[static_cast<UInt32>(ControlAction::ReadyWeapon)]=ParseControlSources("RightB",longest.sources[static_cast<UInt32>(ControlAction::ReadyWeapon)]);
   longest.set[static_cast<UInt32>(ControlAction::Journal)]=ParseControlSources("RightBHold",longest.sources[static_cast<UInt32>(ControlAction::Journal)]);
   const ControlBindings far=ResolveControlBindings(longest,true,nullptr);
   const ControlsCardText w2=ControlsCardWithBindings(ControlsCardFor(ControlsCardPage::WeaponButtons,leftHanded!=0,false,false,true),ControlsCardPage::WeaponButtons,true,far);
   const ControlsCardText o2=ControlsCardWithBindings(ControlsCardFor(ControlsCardPage::OtherButtons,leftHanded!=0,false,false,true),ControlsCardPage::OtherButtons,true,far);
   bool fitsFar=true;
   for (UInt32 i=0;i<kControlsCardLines;++i) fitsFar=fitsFar && std::strlen(w2.lines[i])<=kControlsCardLineMax && std::strlen(o2.lines[i])<=kControlsCardLineMax;
   Check(fitsFar,"the longest phrases on a tap and a hold fit too");
   Check(std::strcmp(o2.lines[3],"B / Y: menus.")==0 &&
         std::strcmp(o2.lines[2],"A / X: switch view. Hold: pause. In inventory: drop.")==0 &&
         std::strcmp(w2.lines[2],"B: draw weapon. Hold: journal. In menus: back.")==0,
         "the pause menu moved off the other B: its line says Tab alone; the A's and the weapon B's say theirs");
  }
  const ControlsCardText both=ControlsCardFor(ControlsCardPage::BothHands,leftHanded!=0,true);
  const ControlsCardText bothPlain=ControlsCardFor(ControlsCardPage::BothHands,leftHanded!=0,false);
  Check(std::strstr(both.lines[0],"Hold the weapon trackpad: hotkeys")!=nullptr &&
        std::strstr(both.lines[1],"Hold the other trackpad: spells")!=nullptr,
        "an Index: the rings on the trackpads held");
  bool plainSaysIndex=false;
  for (UInt32 i=0;i<kControlsCardLines;++i) plainSaysIndex=plainSaysIndex || std::strstr(bothPlain.lines[i],"Index")!=nullptr;
  Check(std::strstr(bothPlain.lines[0],"Click the weapon stick: hotkeys")!=nullptr && !plainSaysIndex,
        "another controller: the rings on the stick clicks, no word of the Index");
 }
 bool allDrawings=true;
 for (UInt32 i=0;i<kControlsCardDrawings;++i) allDrawings=allDrawings && drawingSeen[i];
 Check(kControlsCardDrawings==16 && allDrawings,"all sixteen drawings belong to a page");
 Check(ChooseControlsCard(kControlsCardPrimary)==ControlsCardChoice::Turn &&
       ChooseControlsCard(kControlsCardSecondary)==ControlsCardChoice::Close &&
       ChooseControlsCard(kControlsCardClose)==ControlsCardChoice::None &&
       ChooseControlsCard(-1)==ControlsCardChoice::None && ChooseControlsCard(9501)==ControlsCardChoice::None,
       "the primary button turns, the secondary closes, anything else is nothing");
 bool walks=true;
 for (UInt32 p=0;p<kControlsCardPages;++p)
  walks=walks && ControlsCardTurned(pages[p])==pages[(p+1)%kControlsCardPages];
 Check(walks && kControlsCardFirstPage==ControlsCardPage::WeaponButtons,"the pages turn one by one, the last back to the first");
 char trait[32];
 Check(ControlsCardLineTrait(0,trait,sizeof(trait)) && std::strcmp(trait,"parchment\\line0\\string")==0,"the first line's trait");
 Check(ControlsCardLineTrait(4,trait,sizeof(trait)) && std::strcmp(trait,"parchment\\line4\\string")==0,"the last line's trait");
 Check(!ControlsCardLineTrait(5,trait,sizeof(trait)) && trait[0]=='\0' && !ControlsCardLineTrait(0,trait,8) &&
       trait[0]=='\0' && !ControlsCardLineTrait(0,nullptr,sizeof(trait)),"past the card, a short buffer, no buffer: refused");
 Check(ControlsCardDrawingTrait(0,trait,sizeof(trait)) && std::strcmp(trait,"parchment\\pic0\\alpha")==0 &&
       ControlsCardDrawingTrait(15,trait,sizeof(trait)) && std::strcmp(trait,"parchment\\pic15\\alpha")==0,
       "the drawings' traits");
 Check(!ControlsCardDrawingTrait(16,trait,sizeof(trait)) && !ControlsCardDrawingTrait(0,trait,10),
       "past the drawings, a short buffer: refused");
 Check(ControlsCardTrait("x",12,"y",trait,sizeof(trait)) && std::strcmp(trait,"x12y")==0 &&
       ControlsCardTrait("x",3,"y",trait,4) && std::strcmp(trait,"x3y")==0 && !ControlsCardTrait("x",3,"y",trait,3),
       "a two-digit number, an exact fit, one character short");

 obvr::Config config; NativeSettings menu; Writer writer;
 bool fired=false;
 for(unsigned page=0;page<menu.Pages() && !fired;++page) {
  for(unsigned slot=0;slot<7;++slot) {
   const auto* d=menu.Row(slot);
   if(d && d->action==SettingAction::ShowControls) {
    const auto edit=menu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
    Check(CommitNativeEdit(edit,config,writer)==NativeEditResult::Action && writer.shows==1 &&
          writer.adjusts==0 && writer.recenters==0 && writer.saves==0,"the Show the controls row hands over to the card, saves nothing");
    fired=true;
    break;
   }
  }
  if(!fired) menu.Click(kNativeNext,config);
 }
 Check(fired,"the Show the controls row is in the menu");
 // "Show the hints again" (camera/hands/Hints.h): the learned hints forgotten,
 // nothing saved to OBVR.ini; Full VR's menu only.
 Writer hintWriter;
 const SettingDefinition* again=nullptr;
 for(UInt32 i=0;i<SettingDefinitionCount();++i) {
  if(SettingDefinitions()[i].action==SettingAction::ShowHintsAgain) again=&SettingDefinitions()[i];
 }
 Check(again && SettingRelevantIn(SettingsMode::FullVr,*again) && !SettingRelevantIn(SettingsMode::VrView,*again),
       "the Show the hints again row, Full VR's menu only");
 if(again) {
  NativeSettingEdit edit; edit.definition=again; edit.action=true;
  Check(CommitNativeEdit(edit,config,hintWriter)==NativeEditResult::Action && hintWriter.hintResets==1 &&
        hintWriter.saves==0 && hintWriter.shows==0,"it forgets the hints, saves nothing");
 }
 // "Back to first person" (camera/hands/ViewBack.h): an action in Start & help,
 // Full VR's menu only (VR View never runs the hand step that does the switch);
 // it asks for the switch and saves nothing.
 Writer viewWriter;
 const SettingDefinition* back=nullptr;
 for(UInt32 i=0;i<SettingDefinitionCount();++i) {
  if(SettingDefinitions()[i].action==SettingAction::BackToFirstPerson) back=&SettingDefinitions()[i];
 }
 Check(back && back->kind==ItemKind::Action && std::strcmp(back->category,"Start & help")==0 &&
       SettingRelevantIn(SettingsMode::FullVr,*back) && !SettingRelevantIn(SettingsMode::VrView,*back),
       "the Back to first person row, an action in Start & help, Full VR's menu only");
 if(back) {
  NativeSettingEdit edit; edit.definition=back; edit.action=true;
  Check(CommitNativeEdit(edit,config,viewWriter)==NativeEditResult::Action && viewWriter.firstPersons==1 &&
        viewWriter.saves==0 && viewWriter.hintResets==0 && viewWriter.recenters==0,
        "it asks for the switch once, saves nothing, does nothing else");
 }
}

void TestHandAdjust() {
 std::printf("Adjusting the hands: the window's choices and the session\n");
 using namespace obvr::ui;
 Check(ChooseHandAdjust(HandAdjustPage::Guide,kAdjustHandsPrimary)==HandAdjustChoice::Start &&
       ChooseHandAdjust(HandAdjustPage::Guide,kAdjustHandsSecondary)==HandAdjustChoice::Cancel,
       "the guide starts or cancels");
 Check(ChooseHandAdjust(HandAdjustPage::Guide,kAdjustHandsReset)==HandAdjustChoice::None &&
       ChooseHandAdjust(HandAdjustPage::Guide,-1)==HandAdjustChoice::None &&
       ChooseHandAdjust(HandAdjustPage::Guide,kAdjustHandsClose)==HandAdjustChoice::None,
       "the guide ignores the reset, no click and the hidden close");
 Check(ChooseHandAdjust(HandAdjustPage::Finish,kAdjustHandsPrimary)==HandAdjustChoice::Keep &&
       ChooseHandAdjust(HandAdjustPage::Finish,kAdjustHandsSecondary)==HandAdjustChoice::Again &&
       ChooseHandAdjust(HandAdjustPage::Finish,kAdjustHandsReset)==HandAdjustChoice::Reset,
       "the finish keeps, adjusts again or resets");
 Check(ChooseHandAdjust(HandAdjustPage::Finish,-1)==HandAdjustChoice::None,"the finish ignores no click");
 Check(HandAdjustText(false,false)==kHandAdjustGuideMessage && HandAdjustText(false,true)==kHandAdjustRefusedMessage &&
       HandAdjustText(true,false)==kHandAdjustFinishMessage && HandAdjustText(true,true)==kHandAdjustFinishMessage,
       "the guide, the guide after a refused fit, the finish whatever came before");
 Check(std::strstr(kHandAdjustGuideMessage,"grip button")!=nullptr && std::strstr(kHandAdjustRefusedMessage,"too far")!=nullptr,
       "the guide names the button; the refusal says what went wrong");

 for(unsigned mask=0;mask<32;++mask) {
  const bool full=mask&1, fitted=mask&2, world=mask&4, offered=mask&8, busy=mask&16;
  Check(FirstHandFitDue(full,fitted,world,offered,busy)==(full && !fitted && world && !offered && !busy),
        "the first fit: Full VR, never fitted, in the world, not yet offered this start, nothing else on the way");
 }
 Check(ChoiceSettlesFit(HandAdjustChoice::Keep) && ChoiceSettlesFit(HandAdjustChoice::Reset) &&
       !ChoiceSettlesFit(HandAdjustChoice::Again) && !ChoiceSettlesFit(HandAdjustChoice::Cancel) &&
       !ChoiceSettlesFit(HandAdjustChoice::Start) && !ChoiceSettlesFit(HandAdjustChoice::None),
       "only keeping or resetting settles the fit; later asks again next start");

 HandAdjustSession s;
 Check(!StepHandAdjustSession(s,true,true,false,1.0f) && !s.rightDone,"no session: nothing counts");
 StartHandAdjustSession(s);
 Check(s.active && !s.rightDone && !s.leftDone,"started clean");
 Check(!StepHandAdjustSession(s,true,false,false,5.0f) && s.rightDone,"one hand is not enough");
 Check(!StepHandAdjustSession(s,false,true,true,5.0f) && s.leftDone,"both done, but a grip is closed");
 Check(!StepHandAdjustSession(s,false,false,false,1.0f),"resting, not long enough yet");
 Check(!StepHandAdjustSession(s,false,false,true,1.0f) && s.quietSeconds==0.0f,"a grip closing starts the rest again");
 Check(!StepHandAdjustSession(s,false,false,false,1.0f),"one second of rest");
 Check(StepHandAdjustSession(s,false,false,false,0.6f) && s.finishAsked,"a second and a half: the finish");
 Check(!StepHandAdjustSession(s,false,false,false,5.0f),"asked once");
 StartHandAdjustSession(s);
 Check(!s.finishAsked && !s.rightDone,"adjusting again starts over");
 StepHandAdjustSession(s,true,true,false,0.0f);
 Check(!StepHandAdjustSession(s,false,false,false,0.0f) && s.quietSeconds==0.0f,"a frame without time adds no rest");

 obvr::Config config; NativeSettings menu; Writer writer;
 bool fired=false;
 for(unsigned page=0;page<menu.Pages() && !fired;++page) {
  for(unsigned slot=0;slot<7;++slot) {
   const auto* d=menu.Row(slot);
   if(d && d->action==SettingAction::AdjustHands) {
    const auto edit=menu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
    Check(CommitNativeEdit(edit,config,writer)==NativeEditResult::Action && writer.adjusts==1 &&
          writer.recenters==0 && writer.saves==0,"the Adjust hands row hands over to the guide, saves nothing");
    fired=true;
    break;
   }
  }
  if(!fired) menu.Click(kNativeNext,config);
 }
 Check(fired,"the Adjust hands row is in the menu");

 // "Fit weapon places" did nothing in the native menu (2026-09-27): its
 // action was never handed on.
 NativeSettings fitMenu; Writer fitWriter;
 bool fitFired=false;
 for(unsigned page=0;page<fitMenu.Pages() && !fitFired;++page) {
  for(unsigned slot=0;slot<7;++slot) {
   const auto* d=fitMenu.Row(slot);
   if(d && d->action==SettingAction::FitHolsters) {
    const auto edit=fitMenu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
    Check(CommitNativeEdit(edit,config,fitWriter)==NativeEditResult::Action && fitWriter.fits==1 &&
          fitWriter.adjusts==0 && fitWriter.recenters==0 && fitWriter.saves==0,
          "the Fit weapon places row starts the fit, saves nothing");
    fitFired=true;
    break;
   }
  }
  if(!fitFired) fitMenu.Click(kNativeNext,config);
 }
 Check(fitFired,"the Fit weapon places row is in the menu");
 // The same for the stow spot's window.
 NativeSettings placeMenu; Writer placeWriter;
 bool placeFired=false;
 for(unsigned page=0;page<placeMenu.Pages() && !placeFired;++page) {
  for(unsigned slot=0;slot<7;++slot) {
   const auto* d=placeMenu.Row(slot);
   if(d && d->action==SettingAction::PlaceStowSpot) {
    const auto edit=placeMenu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
    Check(CommitNativeEdit(edit,config,placeWriter)==NativeEditResult::Action && placeWriter.places==1 &&
          placeWriter.fits==0 && placeWriter.adjusts==0 && placeWriter.recenters==0 && placeWriter.saves==0,
          "the Place the inventory ring row opens its window, saves nothing");
    placeFired=true;
    break;
   }
  }
  if(!placeFired) placeMenu.Click(kNativeNext,config);
 }
 Check(placeFired,"the Place the inventory ring row is in the menu");
}

void TestUpdateWindow() {
 std::printf("Update window\n");
 // Not shown yet: every combination of the four inputs.
 for(unsigned mask=0;mask<16;++mask) {
  const bool known=mask&1, main=mask&2, root=mask&4, busy=mask&8;
  UpdateWindowState s;
  const auto step=StepUpdateWindow(s,known,main,root,busy);
  const auto expected=!known ? UpdateWindowStep::None : !main ? UpdateWindowStep::None
                    : (root||busy) ? UpdateWindowStep::Wait : UpdateWindowStep::Open;
  Check(step==expected,"no answer or no main menu: nothing; a menu or the walkthrough: wait; else open");
  Check(s.shown==(expected==UpdateWindowStep::Open) && !s.done,"only an opening marks it shown");
 }
 // The whole life: open, up, OK, never again - not even back in the main menu.
 UpdateWindowState s;
 Check(StepUpdateWindow(s,true,true,false,false)==UpdateWindowStep::Open,"opens");
 Check(StepUpdateWindow(s,true,true,true,false)==UpdateWindowStep::Wait,"stays while it is up");
 Check(StepUpdateWindow(s,true,false,true,false)==UpdateWindowStep::Wait,"whatever is on top");
 Check(StepUpdateWindow(s,true,true,false,false)==UpdateWindowStep::None && s.done,"OK closes it for good");
 for(unsigned mask=0;mask<16;++mask)
  Check(StepUpdateWindow(s,mask&1,mask&2,mask&4,mask&8)==UpdateWindowStep::None,"a closed notice never comes back");
 // An answer that comes while the game is running waits for the main menu.
 UpdateWindowState late;
 Check(StepUpdateWindow(late,true,false,false,false)==UpdateWindowStep::None && !late.shown,
       "in the game: nothing, and nothing spent");
 Check(StepUpdateWindow(late,true,true,false,false)==UpdateWindowStep::Open,"back in the main menu: shown");
}

void TestComfortPageStep() {
 std::printf("Comfort page opening\n");
 for(unsigned mask=0;mask<8;++mask) {
  const bool pending=mask&1, root=mask&2, main=mask&4;
  const auto step=StepComfortPage(pending,root,main);
  const auto expected=!pending ? ComfortPageStep::None : root ? ComfortPageStep::Wait
                    : main ? ComfortPageStep::Open : ComfortPageStep::Skip;
  Check(step==expected,"nothing pending, wait for any generic menu, open over the main menu, else skip");
 }
}

bool HasSection(NativeSettings& menu,const Config& c,const char* name) {
 bool found=false;
 for(UInt32 page=0;page<menu.Pages();++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot) {
   const char* s=menu.SectionAt(slot);
   found=found || (s && std::strcmp(s,name)==0);
  }
  menu.Click(kNativeNext,c);
 }
 return found;
}

void TestModes() {
 std::printf("VR View and Full VR Port menus\n");
 const auto find=[](const char* section,const char* key) { return FindSetting(section,key); };
 unsigned inNone=0;
 for(UInt32 i=0;i<SettingDefinitionCount();++i) {
  const auto& d=SettingDefinitions()[i];
  if(!SettingRelevantIn(SettingsMode::VrView,d) && !SettingRelevantIn(SettingsMode::FullVr,d)) ++inNone;
 }
 Check(inNone==0,"every row is in at least one of the two menus");
 const auto* mode=find("Hands","Enabled");
 Check(mode && SettingRelevantIn(SettingsMode::VrView,*mode) && SettingRelevantIn(SettingsMode::FullVr,*mode),
       "the Full VR switch is in both");
 const auto* teleport=find("Locomotion","Teleport");
 Check(teleport && SettingRelevantIn(SettingsMode::FullVr,*teleport) && !SettingRelevantIn(SettingsMode::VrView,*teleport),
       "the teleport only in the Full VR Port");
 const auto* holsters=find("Hands","Holsters");
 Check(holsters && SettingRelevantIn(SettingsMode::FullVr,*holsters) && !SettingRelevantIn(SettingsMode::VrView,*holsters),
       "the hands' rows only in the Full VR Port");
 const auto* hints=find("Onboarding","Hints");
 Check(hints && SettingRelevantIn(SettingsMode::FullVr,*hints) && !SettingRelevantIn(SettingsMode::VrView,*hints),
       "the hints in play only in the Full VR Port");
 // The mode follows the row's INI home, not its heading (2026-11-07): a
 // [Hands] row under a heading of both modes is still only Full VR's.
 const auto* grab=find("Hands","GrabReachMetres");
 Check(grab && SettingRelevantIn(SettingsMode::FullVr,*grab) && !SettingRelevantIn(SettingsMode::VrView,*grab),
       "a [Hands] row only in the Full VR Port");
 const auto* stickTurn=find("Hands","TurnSpeed");
 Check(stickTurn && find("Look","SnapTurning") && std::strcmp(find("Look","SnapTurning")->category,"Moving")==0 &&
       SettingRelevantIn(SettingsMode::FullVr,*stickTurn) &&
       !SettingRelevantIn(SettingsMode::VrView,*stickTurn),
       "Moving holds both modes' rows: the stick's turn only Full VR's, the snap turn both");
 const auto* gamepad=find("Hands","GamepadLayout");
 const auto* menus=find("Hands","ControllerMenus");
 Check(gamepad && menus && SettingRelevantIn(SettingsMode::VrView,*gamepad) && !SettingRelevantIn(SettingsMode::FullVr,*gamepad) &&
       SettingRelevantIn(SettingsMode::VrView,*menus) && !SettingRelevantIn(SettingsMode::FullVr,*menus),
       "the controllers as a gamepad or on the menus only in VR View");
 const auto* gaze=find("Look","AimFollowsGaze");
 Check(gaze && SettingRelevantIn(SettingsMode::VrView,*gaze) && !SettingRelevantIn(SettingsMode::FullVr,*gaze),
       "aiming by the head only in VR View");
 const auto* body=find("Body","Visible");
 const auto* stretch=find("Body","ArmStretch");
 Check(body && stretch && SettingRelevantIn(SettingsMode::VrView,*body) && SettingRelevantIn(SettingsMode::FullVr,*body) &&
       SettingRelevantIn(SettingsMode::FullVr,*stretch),
       "the body under the headset in both modes - Arm stretch reachable in Full VR (2026-10-22)");
 const auto* snap=find("Look","SnapTurning");
 Check(snap && SettingRelevantIn(SettingsMode::VrView,*snap) && SettingRelevantIn(SettingsMode::FullVr,*snap),
       "comfort rows in both");
 const auto* ease=find("Look","SmoothTurning");
 const auto* easeSpeed=find("Look","TurnSpeed");
 Check(ease && easeSpeed && std::strcmp(ease->label,"Soft mouse turns")==0 &&
       SettingRelevantIn(SettingsMode::VrView,*ease) && !SettingRelevantIn(SettingsMode::FullVr,*ease) &&
       SettingRelevantIn(SettingsMode::VrView,*easeSpeed) && !SettingRelevantIn(SettingsMode::FullVr,*easeSpeed),
       "Soft mouse turns and its speed only in Vanilla VR - Full VR turns with the stick (2026-10-22)");
 Check(std::strcmp(SettingsModeName(SettingsMode::VrView),"Vanilla VR")==0 &&
       std::strcmp(SettingsModeName(SettingsMode::FullVr),"Full VR")==0,"the menus' names");

 Config c;
 NativeSettings menu;
 menu.SetView(SettingsView::Sections,c);
 Check(menu.Mode()==SettingsMode::VrView,"VR View by default");
 Check(HasSection(menu,c,"Moving") && HasSection(menu,c,"Aiming") && !HasSection(menu,c,"Bow"),
       "VR View: moving (the snap turn), aiming, no bow");
 menu.SetMode(SettingsMode::FullVr,c);
 Check(menu.InOverview() && menu.First()==0,"a mode change starts at the list");
 Check(HasSection(menu,c,"Moving") && HasSection(menu,c,"Combat: features") && HasSection(menu,c,"Bow") &&
       !HasSection(menu,c,"Aiming") && !HasSection(menu,c,"Looking"),
       "Full VR Port: moving, the combat features, the bow; no head aiming");
 // Start & help in VR View: the recenter, the mode switch, the controllers on
 // the menus or as a gamepad, the help rows - none of Full VR's hand rows.
 menu.SetMode(SettingsMode::VrView,c);
 UInt32 k=0; bool opened=false;
 for(UInt32 page=0;page<menu.Pages() && !opened;++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot) {
   const char* s=menu.SectionAt(slot);
   if(s && std::strcmp(s,"Start & help")==0) { menu.Click(kNativeRowBase+static_cast<int>(slot)*3,c); opened=true; break; }
   ++k;
  }
  if(!opened) menu.Click(kNativeNext,c);
 }
 UInt32 rows=0;
 if(opened) for(UInt32 page=0;page<menu.Pages();++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot) rows+=menu.Row(slot)!=nullptr;
  menu.Click(kNativeNext,c);
 }
 Check(opened && rows==8,"VR View's Start & help: recenter, the mode, the two controller rows, four help rows");
}

void TestSections() {
 std::printf("Sections (the Insert menu)\n");
 Config c;
 NativeSettings menu;
 menu.SetView(SettingsView::Sections,c);
 Check(menu.InOverview() && menu.OpenSection()==nullptr,"opens on the list of sections");
 Check(menu.Row(0)==nullptr,"the list shows no setting rows");
 Check(!menu.CanResetSelected(c),"nothing to reset in the list");
 // Each category once, in table order, with its row count; together every row.
 const UInt32 sections=menu.SectionCount();
 Check(sections>1 && sections<=kNativeMaxSections,"several sections");
 Check(menu.Pages()==(sections+kNativeSettingsRows-1)/kNativeSettingsRows,"pages count sections");
 UInt32 total=0, seen=0;
 bool distinct=true, ordered=true;
 const char* names[kNativeMaxSections]{};
 for(UInt32 page=0;page<menu.Pages();++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot) {
   const char* name=menu.SectionAt(slot);
   if(!name) { Check(menu.SectionSize(slot)==0,"no section, no size"); continue; }
   for(UInt32 k=0;k<seen;++k) distinct=distinct && std::strcmp(names[k],name)!=0;
   names[seen++]=name;
   total+=menu.SectionSize(slot);
  }
  menu.Click(kNativeNext,c);
 }
 // In table order: each section's first row comes after the last one's.
 UInt32 lastFirst=0;
 for(UInt32 k=0;k<seen;++k) {
  UInt32 first=0;
  while(first<SettingDefinitionCount() && std::strcmp(SettingDefinitions()[first].category,names[k])!=0) ++first;
  ordered=ordered && (k==0 || first>lastFirst);
  lastFirst=first;
 }
 Check(seen==sections && distinct,"every section listed once");
 Check(ordered,"in the table's order");
 UInt32 relevant=0;
 for(UInt32 i=0;i<SettingDefinitionCount();++i) relevant+=SettingRelevantIn(menu.Mode(),SettingDefinitions()[i]);
 Check(total==relevant,"the sections hold every row of this mode's menu");

 // Open the section on the second slot of the first page.
 menu.SetView(SettingsView::Sections,c);
 const char* second=menu.SectionAt(1);
 const UInt32 secondSize=menu.SectionSize(1);
 Check(menu.Click(kNativeReset,c).definition==nullptr,"reset does nothing in the list");
 Check(menu.Click(kNativeBack,c).repaint==false && menu.InOverview(),"Back in the list does nothing");
 auto edit=menu.Click(kNativeRowBase+1*3+2,c);
 Check(edit.repaint && edit.definition==nullptr && !menu.InOverview() &&
       std::strcmp(menu.OpenSection(),second)==0,"a click on a section opens it, changes nothing");
 UInt32 rows=0; bool onlyIt=true;
 for(UInt32 page=0;page<menu.Pages();++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot) {
   const auto* d=menu.Row(slot);
   if(!d) continue;
   ++rows; onlyIt=onlyIt && std::strcmp(d->category,second)==0;
  }
  menu.Click(kNativeNext,c);
 }
 Check(rows==secondSize && onlyIt,"the section shows exactly its own rows");
 Check(std::strcmp(SettingDefinitions()[menu.Selected()].category,second)==0,"its first row selected");
 edit=menu.Click(kNativeBack,c);
 Check(edit.repaint && menu.InOverview() && menu.First()==0,"Back returns to the list, on its page");

 // A section on the second page: Back comes back to that page.
 if(sections>kNativeSettingsRows) {
  menu.Click(kNativeNext,c);
  const char* later=menu.SectionAt(0);
  menu.Click(kNativeRowBase,c);
  Check(std::strcmp(menu.OpenSection(),later)==0,"the label opens it too");
  menu.Click(kNativeBack,c);
  Check(menu.InOverview() && menu.First()==kNativeSettingsRows,"Back lands on the page it was opened from");
 }
 // An empty slot in the list opens nothing.
 menu.SetView(SettingsView::Sections,c);
 while(menu.First()+kNativeSettingsRows<sections) menu.Click(kNativeNext,c);
 const UInt32 used=sections-menu.First();
 if(used<kNativeSettingsRows) {
  Check(!menu.Click(kNativeRowBase+static_cast<int>(used)*3,c).repaint && menu.InOverview(),
        "an empty slot in the list opens nothing");
 }
 // An edit inside a section saves as anywhere else.
 menu.SetView(SettingsView::Sections,c);
 UInt32 k=0;
 while(k<menu.SectionCount() && std::strcmp(menu.SectionAt(k%kNativeSettingsRows) ? menu.SectionAt(k%kNativeSettingsRows) : "","Teleport")!=0) {
  ++k; if(k%kNativeSettingsRows==0) menu.Click(kNativeNext,c);
 }
 if(k<menu.SectionCount()) {
  menu.Click(kNativeRowBase+static_cast<int>(k%kNativeSettingsRows)*3,c);
  const auto* first=menu.Row(0);
  Writer writer;
  const auto plus=menu.Click(kNativeRowBase+2,c);
  Check(first && plus.definition==first,"+ in a section proposes a change to its row");
 }
 // The other views are not sectioned.
 menu.SetView(SettingsView::All,c);
 Check(!menu.InOverview() && menu.OpenSection()==nullptr && menu.Row(0)!=nullptr &&
       menu.SectionAt(0)==nullptr && menu.Click(kNativeBack,c).repaint==false,
       "the flat view has no sections and no Back");
}

void TestUndo() {
 std::printf("The Undo button and its queue\n");
 NativeUndoQueue q;
 UInt32 row=0; float v=0.0f;
 Check(!q.Top(row,v) && q.count==0,"empty: nothing to undo");
 q.Pop();
 Check(q.count==0,"pop on empty: still nothing");
 q.Push(3,1.5f); q.Push(7,0.0f);
 Check(q.Top(row,v) && row==7 && v==0.0f,"the newest change on top");
 q.Pop();
 Check(q.Top(row,v) && row==3 && v==1.5f,"then the one before");
 for (UInt32 i=0;i<kNativeUndoDepth+5;++i) q.Push(100+i,static_cast<float>(i));
 Check(q.count==kNativeUndoDepth && q.rows[0]==105 && q.Top(row,v) && row==100+kNativeUndoDepth+4,
       "full: the oldest forgotten, the newest kept");

 NativeSettings menu;
 menu.SetView(SettingsView::All,Config{});
 Config config;
 Writer writer;
 Check(!menu.CanUndo() && menu.Click(kNativeUndo,config).definition==nullptr,"nothing changed yet: undo inert");
 // Find an editable number row on the first page.
 UInt32 slot=0; const SettingDefinition* definition=nullptr;
 for (;slot<kNativeSettingsRows;++slot) {
  const auto* d=menu.Row(slot);
  if (d && d->kind!=ItemKind::Action && d->kind!=ItemKind::Text && d->Write) { definition=d; break; }
 }
 Check(definition!=nullptr,"an editable row on the first page");
 if (!definition) return;
 const float original=ItemFor(*definition,config).value;
 // Two changes with +, each saved and noted.
 float values[2]={0.0f,0.0f};
 for (int i=0;i<2;++i) {
  const auto edit=menu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
  const float before=ItemFor(*definition,config).value;
  Check(edit.definition==definition && !edit.undo,"a plus click proposes the row");
  Check(CommitNativeEdit(edit,config,writer)==NativeEditResult::Saved,"and is saved");
  menu.NoteSaved(edit,before);
  values[i]=before;
 }
 Check(menu.CanUndo(),"two changes: undo lit");
 float shown=0.0f;
 Check(menu.UndoRow(shown)==definition && shown==values[1],"the button names the row and the value before the last change");
 // A failed save leaves the queue as it is.
 {
  const auto undo=menu.Click(kNativeUndo,config);
  Check(undo.definition==definition && undo.undo && undo.value==values[1] && undo.repaint,"undo proposes the value before");
  writer.success=false;
  Check(CommitNativeEdit(undo,config,writer)==NativeEditResult::SaveFailed,"the save fails");
  writer.success=true;
  Check(menu.CanUndo() && menu.UndoRow(shown)==definition && shown==values[1],"nothing dropped on a failed save");
 }
 // Undo twice walks back to the original; a third is inert.
 for (int i=1;i>=0;--i) {
  const auto undo=menu.Click(kNativeUndo,config);
  const float before=ItemFor(*definition,config).value;
  Check(CommitNativeEdit(undo,config,writer)==NativeEditResult::Saved && ItemFor(*definition,config).value==values[i],"undo restores the value before");
  menu.NoteSaved(undo,before);
 }
 Check(ItemFor(*definition,config).value==original && !menu.CanUndo(),"back at the original, the queue empty");
 Check(menu.Click(kNativeUndo,config).definition==nullptr,"a third undo: inert");
 // A reset is a change: undoable.
 {
  const auto plus=menu.Click(kNativeRowBase+static_cast<int>(slot)*3+2,config);
  const float before=ItemFor(*definition,config).value;
  CommitNativeEdit(plus,config,writer); menu.NoteSaved(plus,before);
  const float changed=ItemFor(*definition,config).value;
  Check(menu.CanResetSelected(config),"changed: reset lit");
  const auto reset=menu.Click(kNativeReset,config);
  const float beforeReset=ItemFor(*definition,config).value;
  Check(CommitNativeEdit(reset,config,writer)==NativeEditResult::Saved,"reset saved");
  menu.NoteSaved(reset,beforeReset);
  const auto undo=menu.Click(kNativeUndo,config);
  Check(undo.definition==definition && undo.value==changed,"undo after reset offers the changed value back");
  const float b2=ItemFor(*definition,config).value;
  CommitNativeEdit(undo,config,writer); menu.NoteSaved(undo,b2);
  Check(ItemFor(*definition,config).value==changed,"and restores it");
 }
 // Actions are never queued.
 {
  NativeSettingEdit action; action.definition=&SettingDefinitions()[0]; action.action=true;
  const UInt32 countBefore=menu.CanUndo() ? 1 : 0;
  menu.NoteSaved(action,0.0f);
  Check((menu.CanUndo() ? 1u : 0u)==countBefore,"an action row leaves the queue alone");
 }
 // The selection follows the undone row when the view shows it.
 {
  menu.Click(kNativeNext,config);
  const auto undo=menu.Click(kNativeUndo,config);
  Check(undo.definition==definition && menu.Selected()==static_cast<UInt32>(definition-SettingDefinitions()) && menu.First()==0,
        "undo from another page selects the row and turns to its page");
 }
}

// Insert opens where the menu was last left (Nadi, 2026-11-15): the first time
// in a session on the list of sections, after that on the section, page and
// row it was closed on - the other mode's menu, or one never closed in the
// Sections view, starts on the list.
void TestReopen() {
 std::printf("Reopen where it was left\n");
 Config c;
 NativeSettings menu;
 Check(!menu.OpenSections(SettingsMode::FullVr,c),"the first open is no resume");
 Check(menu.View()==SettingsView::Sections && menu.InOverview() && menu.First()==0,"the first open shows the list's first page");
 // The section with the most rows, so it has a second page to turn to.
 UInt32 widest=0, widestSize=0;
 for(UInt32 page=0;page<menu.Pages();++page) {
  for(UInt32 slot=0;slot<kNativeSettingsRows;++slot)
   if(menu.SectionSize(slot)>widestSize) { widestSize=menu.SectionSize(slot); widest=page*kNativeSettingsRows+slot; }
  menu.Click(kNativeNext,c);
 }
 Check(widestSize>kNativeSettingsRows,"a section with a second page");
 while(menu.First()!=(widest/kNativeSettingsRows)*kNativeSettingsRows) menu.Click(kNativeNext,c);
 menu.Click(kNativeRowBase+static_cast<int>(widest%kNativeSettingsRows)*3,c);
 const char* section=menu.OpenSection();
 menu.Click(kNativeNext,c);
 menu.Click(kNativeRowBase+3,c);  // row 1's label: selected
 const UInt32 first=menu.First(), selected=menu.Selected();
 Check(section && first==kNativeSettingsRows && menu.Row(1),"in the section, on its second page, a row picked");
 menu.Leave();
 // Something else turns the menu between (a fresh view), then Insert again.
 menu.SetView(SettingsView::Sections,c);
 Check(menu.OpenSections(SettingsMode::FullVr,c),"the second open resumes");
 Check(menu.OpenSection()==section && menu.First()==first && menu.Selected()==selected,
       "opens on the section, page and row it was left on");
 Check(menu.OpenSections(SettingsMode::FullVr,c) && menu.OpenSection()==section,"a third open, not left between, resumes too");
 // Back to the list and a page on: the list's page is kept as well.
 menu.Click(kNativeBack,c);
 const UInt32 listPage=menu.First();
 menu.Leave();
 Check(menu.OpenSections(SettingsMode::FullVr,c) && menu.InOverview() && menu.First()==listPage,
       "left on the list: opens on the list's page it was left on");
 // The comfort page between: it is not a place to come back to, the place before stays.
 menu.Click(kNativeRowBase+3*static_cast<int>(widest%kNativeSettingsRows),c);
 const char* again=menu.OpenSection();
 menu.Leave();
 menu.SetView(SettingsView::Comfort,c);
 menu.Leave();
 Check(menu.OpenSections(SettingsMode::FullVr,c) && menu.OpenSection()==again,"the comfort page between leaves the place");
 // The other mode's menu has other sections: it starts on its list.
 menu.Leave();
 Check(!menu.OpenSections(SettingsMode::VrView,c) && menu.InOverview() && menu.First()==0,
       "the other mode's menu opens on its list");
 // Never left in the Sections view: the list.
 NativeSettings comfortOnly;
 comfortOnly.SetView(SettingsView::Comfort,c);
 comfortOnly.Leave();
 Check(!comfortOnly.OpenSections(SettingsMode::FullVr,c) && comfortOnly.InOverview() && comfortOnly.First()==0,
       "only the comfort page left before: the list");
}
int main() {
 TestReopen();
 TestUndo();
 TestSections();
 TestModes();
 TestComfortView();
 TestCombatView();
 TestRidingView();
 TestGuideRevision();
 TestComfortPageStep();
 TestUpdateWindow();
 TestHandAdjust();
 TestControlsCard();
 TestFeatureSwitchesInMenu();
 TestFirstStart();
 // Exhaust the lifecycle input combinations, including foreign/covered menus.
 for(unsigned mask=0;mask<512;++mask) {
  bool opened=mask&1,root=mask&2,foreign=mask&4,foreground=mask&8;
  bool toggle=mask&16,escape=mask&32,closed=mask&64,loading=mask&128,ready=mask&256;
  auto step=SettingsStep(opened,root,foreign,foreground,toggle,escape,closed,loading,ready);
  if(opened && (foreign || !root || closed)) Check(step==NativeSettingsStep::Release,"lost menu releases ownership");
  else if(opened && !foreground) Check(step==NativeSettingsStep::Wait,"covered menu ignores input");
  else if(opened) Check(step==((toggle||escape)?NativeSettingsStep::Close:NativeSettingsStep::Handle),"owned foreground handles input");
  else Check(step==((toggle && !root && !loading && ready)?NativeSettingsStep::Open:NativeSettingsStep::Wait),"opening eligibility");
 }
 obvr::AtomicFlag flag;
 Check(!flag.Get() && !flag.Take(),"empty signal"); flag.Set(true);
 Check(flag.Get() && flag.Get() && flag.Take() && !flag.Take(),"signal consumed once");
 flag.Set(true); flag.Set(false); Check(!flag.Get(),"signal clear");
 obvr::Config c; NativeSettings menu; Writer writer;
 Check(menu.First()==0 && menu.Selected()==0,"initial page");
 Check(!menu.Row(7) && !menu.Row(0xffffffff),"invalid row slots");
 Check(menu.Click(kNativeClose,c).close,"close");
 Check(!menu.Click(-1,c).repaint && !menu.Click(kNativeRowBase+21,c).repaint,"unknown IDs");
 menu.Click(kNativePrevious,c); Check(menu.First()==(menu.Pages()-1)*7,"previous wraps");
 menu.Click(kNativeNext,c); Check(menu.First()==0,"next wraps");
 unsigned visited=0;
 for(unsigned page=0;page<menu.Pages();++page) {
  for(unsigned slot=0;slot<7;++slot) {
   const auto* d=menu.Row(slot); int id=kNativeRowBase+slot*3;
   if(!d) { for(int part=0;part<3;++part) Check(!menu.Click(id+part,c).repaint,"unused row inert"); continue; }
   ++visited;
   char encoded[1024];
   Check(NativeTextCommand("user1",d->help,encoded,sizeof(encoded)),"every help text encodes");
   Check(NativeTextCommand("user0",d->label,encoded,sizeof(encoded)),"every label encodes");
   Check(menu.Click(id,c).repaint && menu.Selected()==menu.First()+slot,"label selects help");
   for(int part=1;part<=2;++part) {
    auto e=menu.Click(id+part,c);
    if(d->kind==ItemKind::Action) {
     int old=writer.recenters;
     Check(CommitNativeEdit(e,c,writer)==NativeEditResult::Action,"action result");
     Check(writer.recenters==old+(d->action==SettingAction::Recenter),"action dispatch"); continue;
    }
    const float before=ItemFor(*d,c).value;
    if(e.definition) {
     writer.success=false;
     Check(CommitNativeEdit(e,c,writer)==NativeEditResult::SaveFailed && ItemFor(*d,c).value==before,"failed save preserves live setting");
     writer.success=true;
     Check(CommitNativeEdit(e,c,writer)==NativeEditResult::Saved,"successful save applied");
     Check(ItemFor(*d,c).value==e.value,"live value follows persisted edit");
    } else Check(CommitNativeEdit(e,c,writer)==NativeEditResult::None,"unchanged edit inert");
   }
   if(d->kind==ItemKind::Number) {
    ApplySetting(*d,c,d->minimum); Check(!menu.Click(id+1,c).definition,"minimum clamp");
    ApplySetting(*d,c,d->maximum); Check(!menu.Click(id+2,c).definition,"maximum clamp");
   }
  }
  menu.Click(kNativeNext,c);
 }
 Check(visited==SettingDefinitionCount() && menu.First()==0,"every setting exposed once");
 menu.Click(kNativeNext,c); menu.Click(kNativePrevious,c); Check(menu.First()==0,"previous normal");
 SettingDefinition noAction; NativeSettingEdit action; action.definition=&noAction; action.action=true;
 Check(CommitNativeEdit(action,c,writer)==NativeEditResult::Action,"unknown action inert");
 char b[512];
 Check(NativeTextCommand("parchment\\row0\\label\\string","50% \"test\"",b,sizeof(b)) && std::strcmp(b,"SetMenuStringValue \"parchment\\row0\\label\\string@50%% %qtest%q\" 1011")==0,"console separator and format escaping");
 Check(!NativeTextCommand("user0","",b,sizeof(b)) && !*b,"empty operand refused: xOBSE would discard it");
 Check(NativeTextCommand("user1","one\ntwo\n\nthree",b,sizeof(b)) && std::strcmp(b,"SetMenuStringValue \"user1@one%rtwo%r%rthree\" 1011")==0,
       "a line break becomes xOBSE's %r - the page's lines broken where they read well (Nadi, 2026-11-15)");
 Check(!NativeTextCommand("user1","a\tb",b,sizeof(b)) && !*b,"any other control character still refused");
 Check(NativeTextCommand("user1","a; b",b,sizeof(b)) && std::strcmp(b,"SetMenuStringValue \"user1@a, b\" 1011")==0,"a semicolon becomes a comma: the compiler would end the line there");
 const char* bad[]={"@","|","\r","\t"};  // a line break is %r since 2026-11-15
 for(auto s:bad) Check(!NativeTextCommand("user0",s,b,sizeof(b)) && !*b,"unsafe text refused");
 const char* traits[]={nullptr,"","bad\"","bad@","bad|","bad space","bad;"};
 for(auto t:traits) {
  Check(!NativeTextCommand(t,"x",b,sizeof(b)),"invalid text trait");
  Check(!NativeFloatCommand(t,1,b,sizeof(b)),"invalid numeric trait");
  Check(!NativeRowTrait(0,t,b,sizeof(b)),"invalid row suffix");
 }
 Check(!NativeTextCommand("user0",nullptr,b,sizeof(b)),"null text");
 Check(!NativeTextCommand("user0","x",nullptr,10) && !NativeTextCommand("user0","x",b,0),"invalid text buffer");
 Check(!NativeFloatCommand("user0",1,nullptr,10) && !NativeFloatCommand("user0",1,b,0),"invalid float buffer");
 Check(!NativeRowTrait(0,"visible",nullptr,10) && !NativeRowTrait(0,"visible",b,0),"invalid row buffer");
 Check(!NativeRowTrait(7,"visible",b,sizeof(b)),"invalid row command");
 for(unsigned i=0;i<7;++i) Check(NativeRowTrait(i,"value\\string",b,sizeof(b)) && b[13]=='0'+i,"row paths");
 Check(NativeFloatCommand("user0",-12,b,sizeof(b)) && std::strstr(b,"1011 -12"),"numeric command");
 for(int fn=0;fn<3;++fn) {
  auto build=[&](unsigned cap){return fn==0?NativeTextCommand("user0","x",b,cap):fn==1?NativeFloatCommand("user0",1,b,cap):NativeRowTrait(0,"visible",b,cap);};
  build(sizeof(b)); unsigned len=std::strlen(b);
  for(unsigned cap=1;cap<=len;++cap) Check(!build(cap) && !*b,"truncation refused");
  Check(build(len+1),"exact capacity accepted");
 }
 TestResetSelected();
 {
  // A refused change is neither saved nor applied.
  obvr::Config laser; laser.hands.laserBeam=true; laser.hands.laserDot=false;
  Writer refusedWriter;
  NativeSettingEdit off; off.definition=FindSetting("Hands","LaserBeam"); off.value=0.0f;
  Check(CommitNativeEdit(off,laser,refusedWriter)==NativeEditResult::Refused,"beam off with no dot is refused");
  Check(refusedWriter.saves==0 && laser.hands.laserBeam,"and neither saved nor applied");
  laser.hands.laserDot=true;
  Check(CommitNativeEdit(off,laser,refusedWriter)==NativeEditResult::Saved && !laser.hands.laserBeam,
        "with the dot on it goes through");
 }
 std::printf("Native settings: %u definitions, %u pages, %d failures\n",visited,menu.Pages(),failures);
 return failures?1:0;
}
