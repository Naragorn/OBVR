#pragma once

#include "core/Types.h"
#include "ui/NativeControlsCard.h"
#include "ui/NativeHandAdjust.h"

namespace obvr::ui {

// The weapon places' window opened from the settings (game/NativeMenuPrototype
// kHolsterWindow). Like the guide's page it starts with where to look: the
// circles are on the body, under the eyes (Nadi, 2026-11-10).
inline constexpr const char* kWeaponPlacesWindowMessage =
	"Look down. See the gold circles?\n"
	"That's where your gear lives:\n"
	"one-handers, torches and shields on your hips,\n"
	"big weapons, staffs and bows on your back.\n"
	"One-handers fit on your back too.\n"
	"\n"
	"Grab a circle to move it,\n"
	"the right stick changes its size.\n"
	"Both hips move together.\n"
	"\n"
	"Done keeps them where they are.\n"
	"Reset puts them back where your T-pose had them.";

// The inventory ring's window opened from the settings (game/NativeMenuPrototype
// kStowWindow): the guide's Stow page in the same words, and what Done does.
inline constexpr const char* kStowWindowMessage =
	"Look down for the gold ring.\n"
	"Let go of anything inside it\n"
	"and it goes straight into your inventory.\n"
	"\n"
	"Grab with both empty hands in it and pull them apart:\n"
	"your inventory opens.\n"
	"\n"
	"Grab the ring to move it,\n"
	"the right stick changes its size.\n"
	"\n"
	"Done keeps it there.";

// The first start in Full VR as a chain of native pages (docs/onboarding-spec.md
// 3.2 and 5; the tester, 2026-10-15: "wir brauchen die erststart kette, bei
// jedem start whl und pflicht beim new game dungeon"): Measure, Which hand,
// the controls card, then the comfort page - at every start while
// [Onboarding] StartGuide is on, in the main menu, no page skippable by a
// button since 2026-10-28, Esc
// ends the chain. Since 2026-11-06 a chain that came through switches the
// guide off (FirstStartSwitchesOff). Measure and Which hand borrow the adjust-hands window
// (OBVR_AdjustHands.xml: a title, a text, up to three buttons), Controls is
// the controls card's own window, Comfort the settings' comfort view. Pure;
// the host (game/NativeMenuPrototype.cpp) opens the windows, saves the hand
// and steps the comfort page. Covered by native_settings_test.
// Measure (since 2026-10-22, vr/BodyMeasure.h): the T-pose that recenters -
// the way the head looks becomes forward - scales the weapons' places to the
// eye height and sets the arms' stretch from the span. It took the place of
// the recenter page, which asked for the stick chord alone (Nadi,
// 2026-10-22: "sobald wir t pose haben können wir natürlich dann den
// recenter prompt im onboarding entfernen ... die t pose macht das ja dann
// auch"). A measurement goes on to Which hand by itself; only a refusal
// stays, with its reason (Nadi, 2026-10-22: "die nach dem t pose, diese
// seite kann weg").
// Seated (2026-10-22, Nadi: "wenn man i'm seated drückt dann lass machen dass
// hands off ist also full vr aus und wir zum seated + gamepad + keyboard mode
// zurückkehren ... mit back button falls user sich nicht entscheiden
// können"): reached only by the measure page's "Play like Vanilla but in VR" (named
// so since 2026-10-28, "I'm seated" before; the measure page's Next is
// "Full VR"); it says what that play is, Play like Vanilla but in VR turns Full VR off
// and ends the guide, Full VR (Back before)
// returns to the measure page with Full VR as it was.
// RunBy (2026-10-28, Nadi: running by swung arms "default off und es kommt
// ins onboarding user können dort entscheiden"): after Which hand, Swing arms
// or Left stick, saved as [Hands] ArmSwingRun. No page has a Skip (Nadi,
// 2026-10-28: "entfernen wir alle skip buttons im onboarding"); Esc still
// ends the chain.
// Mode (2026-10-29, Nadi: "der full vr button führt zur T pose. nicht direkt dort.
// den anderen non full vr button kürzen. statt tpose dort dann erklärungstext"):
// the first page explains Full VR and Vanilla VR and asks; Full VR goes on to
// the T-pose, Vanilla VR to the seated page. Back from either returns to it.
// Places (2026-11-09, Nadi: the weapon places as gold circles to drag "wie
// beim stow area", in the guide): after the T-pose, the four places shown
// where the pose put them (vr/HolsterPlace.h); Done keeps them as they are
// then, Reset puts them back where the pose did and stays. No Skip (the rule
// of 2026-10-28): Done untouched keeps the pose's places.
// Stow (2026-11-13, Nadi: the stow spot's window in the guide too, like the
// weapon places, "look below and ... dann kann man den kreis am körper
// setzen"): after the places, the inventory ring where letting go of a held item
// puts it into the inventory (vr/StowPlace.h, the settings' "Place the inventory ring" window).
// Done keeps the ring where it is then, Reset puts it back to the default and
// stays (vr::StowGuideCommand), Esc puts it back where the page found it.
// Welcome and Tutorial (2026-11-15, Nadi: a welcome first; and after the comfort page the place where a VR
// tutorial comes later - "der platzhalter geht jz momentan einfach ins hauptmenü"): in front of the main menu the
// chain begins with a page that says what comes, one button; and when its comfort page is closed a last page
// stands where the tutorial will be offered, its one button to the main menu. A hand script's chain in the world
// (the scenarios' "action first-start") has neither: it begins with the choice and ends with the comfort page.
enum class FirstStartPage { Welcome, Mode, Measure, Places, Stow, Practice, Seated, WhichHand, RunBy, Controls, Comfort, Tutorial, Done };

// The chain's first page, and the page after its comfort page is closed.
inline FirstStartPage FirstStartFirstPage(bool inWorld) { return inWorld ? FirstStartPage::Mode : FirstStartPage::Welcome; }
inline FirstStartPage FirstStartAfterComfort(bool inWorld) { return inWorld ? FirstStartPage::Done : FirstStartPage::Tutorial; }
// Whether the chain is over: nothing more to show.
inline bool FirstStartEnds(FirstStartPage page) { return page == FirstStartPage::Done; }

// Which placing a page drives while it is up: the weapon places' circles
// (vr/HolsterPlace.h), the stow ring (vr/StowPlace.h), or none.
enum class FirstStartPlacing { None, WeaponPlaces, StowSpot };

inline FirstStartPlacing FirstStartPlacingOf(FirstStartPage page) {
	switch (page) {
	case FirstStartPage::Places:
		return FirstStartPlacing::WeaponPlaces;
	case FirstStartPage::Stow:
		return FirstStartPlacing::StowSpot;
	default:
		return FirstStartPlacing::None;
	}
}

inline FirstStartPage FirstStartNext(FirstStartPage page) {
	switch (page) {
	case FirstStartPage::Welcome:
		return FirstStartPage::Mode;
	case FirstStartPage::Mode:
		return FirstStartPage::Measure;
	case FirstStartPage::Measure:
		return FirstStartPage::Places;
	case FirstStartPage::Places:
		return FirstStartPage::Stow;
	case FirstStartPage::Stow:
		return FirstStartPage::Practice;
	case FirstStartPage::Practice:
		return FirstStartPage::WhichHand;
	case FirstStartPage::Seated:
		return FirstStartPage::Done;  // kept seated: Full VR is off, the guide ends
	case FirstStartPage::WhichHand:
		return FirstStartPage::RunBy;
	case FirstStartPage::RunBy:
		return FirstStartPage::Controls;
	case FirstStartPage::Controls:
		return FirstStartPage::Comfort;
	default:
		return FirstStartPage::Done;
	}
}

// Whether the guide switches itself off ([Onboarding] StartGuide written 0):
// the chain has come through to the comfort page - the pose measured, the
// hand and the sprint chosen, the controls seen. A chain Esc ended on a page
// before, or one that kept Vanilla VR, leaves the guide on for the next
// start. A tester, 2026-11-06: "the game wanting to recalibrate and ask if I
// want to setup full vr mode every start"; what the guide sets is saved, so
// a second run of it asks for nothing new. The comfort page has the switch's
// row ("Start guide"), now off, and the settings' Help has it too.
inline bool FirstStartSwitchesOff(FirstStartPage reached) { return reached == FirstStartPage::Comfort; }

// When the chain begins: Full VR on, the guide on, not yet this start, its
// place in front (the main menu; the world for a hand script's run), no
// generic menu up and nothing else of OBVR's on the way.
// `asked`: VR Guide in the Options menu was clicked (ui/OptionsVrButtons.h) - the
// guide again, whatever the mode, the setting and this start's run say.
inline bool FirstStartDue(bool fullVR, bool guideOn, bool placeInFront, bool genericRoot, bool busy,
                          bool ranThisStart, bool asked = false) {
	return placeInFront && !genericRoot && !busy && (asked || (fullVR && guideOn && !ranThisStart));
}

struct FirstStartText {
	const char* title = "";
	const char* message = "";
	const char* primary = "";
	const char* secondary = "";
	const char* reset = " ";
	bool resetShown = false;
	// The T-pose's drawing beside a narrower text (Nadi, 2026-10-22: "beim t
	// pose im onboarding füge noch ein bild hinzu welches dieses
	// anschaulicher macht"): the measure page's alone.
	bool picture = false;
	// OBVR's mark under the title, in the window's middle, with no text: the welcome page's alone.
	bool logo = false;
};

// The longer pages' words, their lines broken where they read well (a line break is xOBSE's %r on the way to the
// menu, NativeTextCommand; Nadi, 2026-11-15: "achte auch auf ansprechendere zeilenumbrüche"). Lines stay within
// the window's width at its font (about 58 characters; 32 beside a picture).
inline const char* FirstStartMessage(FirstStartPage page) {
	switch (page) {
	case FirstStartPage::Mode:
		return "Full VR\n"
		       "Stand up and play with your hands.\n"
		       "Swing swords, draw arrows, grab things for real.\n"
		       "We'll take a quick measurement first.\n"
		       "\n"
		       "Vanilla VR\n"
		       "Sit back with a gamepad or mouse and keyboard.\n"
		       "The headset is your view, the rest plays like the original.\n"
		       "You can switch later in the settings.";
	case FirstStartPage::Places:
		return "Look down. See the gold circles?\n"
		       "That's where your gear lives:\n"
		       "one-handers, torches and shields on your hips,\n"
		       "big weapons, staffs and bows on your back.\n"
		       "One-handers fit on your back too.\n"
		       "\n"
		       "Grab a circle to move it,\n"
		       "the right stick changes its size.";
	case FirstStartPage::Stow:
		return "Look down for the gold ring.\n"
		       "Let go of anything inside it\n"
		       "and it goes straight into your inventory.\n"
		       "\n"
		       "Grab with both empty hands in it and pull them apart:\n"
		       "your inventory opens.\n"
		       "\n"
		       "Grab the ring to move it,\n"
		       "the right stick changes its size.";
	case FirstStartPage::Seated:
		return "Gamepad or mouse and keyboard, just like the original.\n"
		       "You look around with the headset.\n"
		       "\n"
		       "Changed your mind? Switch in the settings anytime.";
	case FirstStartPage::RunBy:
		return "Push the left stick to walk, all the way to run.\n"
		       "\n"
		       "Swing arms: pump your arms like you're really running.\n"
		       "Left stick: click the stick in.";
	case FirstStartPage::Tutorial:
		// Full VR's; Vanilla VR's is FirstStartReadyMessage(false).
		return "That's it, you're good to go.\n"
		       "\n"
		       "Want to change something later?\n"
		       "Click both sticks at once to open the OBVR settings.\n"
		       "\n"
		       "VR in the main menu runs this guide again.";
	default:
		return " ";
	}
}

// The last page's words, by the way of playing (Nadi, 2026-11-16: "entf + insert soll im onboarding nur erwähnt
// werden wenn vanilla vr an ist, wenn full vr dann soll both stick press erwähnt werden"): in Full VR the
// settings open with both sticks; in Vanilla VR - gamepad or mouse and keyboard - with Insert, and Delete is
// named for what it does, the recenter. No key's function is changed by this.
inline const char* FirstStartReadyMessage(bool fullVr) {
	if (fullVr) {
		return FirstStartMessage(FirstStartPage::Tutorial);
	}
	return "That's it, you're good to go.\n"
	       "\n"
	       "Want to change something later?\n"
	       "Press Insert to open the OBVR settings.\n"
	       "Delete recenters your view.\n"
	       "\n"
	       "VR in the main menu runs this guide again.";
}

// The words of the pages on the adjust-hands window. The measure page says
// why a pose was refused (`measured`, the frame's words, null before);
// `fullVr` picks the last page's words (FirstStartReadyMessage).
inline FirstStartText FirstStartTextFor(FirstStartPage page, const char* measured = nullptr, bool fullVr = true) {
	FirstStartText t;
	switch (page) {
	case FirstStartPage::Welcome:
		// The mark alone, no title and no text (Nadi, 2026-11-15); the log names the page instead.
		t.title = " ";
		t.message = " ";
		t.primary = "Start";
		t.secondary = " ";
		t.logo = true;
		break;
	case FirstStartPage::Tutorial:
		t.title = "You're ready";
		t.message = FirstStartReadyMessage(fullVr);
		t.primary = "Main menu";
		t.secondary = " ";
		break;
	case FirstStartPage::Mode:
		t.title = "How do you want to play?";
		t.message = FirstStartMessage(FirstStartPage::Mode);
		t.primary = "Full VR";
		t.secondary = "Vanilla VR";
		break;
	case FirstStartPage::Measure:
		t.title = measured != nullptr ? "Once more" : "Strike a T-pose";
		t.message = measured != nullptr
		                ? measured
		                : "Stand up straight and look ahead.\n"
		                  "Stretch your arms out to the sides\n"
		                  "like a T and pull both triggers.\n"
		                  "\n"
		                  "That's how we learn your height,\n"
		                  "your arm span and which way\n"
		                  "is forward for you.";
		t.primary = "Back";
		t.secondary = "Vanilla VR";
		t.picture = true;
		break;
	case FirstStartPage::Places:
		t.title = "Where your weapons hang";
		t.message = FirstStartMessage(FirstStartPage::Places);
		t.primary = "Done";
		t.secondary = " ";
		t.reset = "Reset";
		t.resetShown = true;
		break;
	case FirstStartPage::Stow:
		t.title = "Your inventory ring";
		t.message = FirstStartMessage(FirstStartPage::Stow);
		t.primary = "Done";
		t.secondary = " ";
		t.reset = "Reset";
		t.resetShown = true;
		break;
	case FirstStartPage::Practice:
		t.title = "Try your inventory";
		t.message = "Bring your empty hands together in the gold ring.\n"
		            "Squeeze both grips at once and hold them.\n\n"
		            "Pull your hands apart to open your inventory.\n"
		            "Bring them back together to close it.";
		t.primary = "Skip";
		t.secondary = " ";
		break;
	case FirstStartPage::Seated:
		t.title = "Vanilla VR";
		t.message = FirstStartMessage(FirstStartPage::Seated);
		t.primary = "Vanilla VR";
		t.secondary = "Back";
		break;
	case FirstStartPage::WhichHand:
		t.title = "Which is your sword hand?";
		t.message = "Pick the hand you fight with.";
		t.primary = "Right";
		t.secondary = "Left";
		break;
	case FirstStartPage::RunBy:
		// Since the analog walk (2026-10-31) the push runs and these two sprint.
		t.title = "How do you sprint?";
		t.message = FirstStartMessage(FirstStartPage::RunBy);
		t.primary = "Swing arms";
		t.secondary = "Left stick";
		break;
	default:
		break;
	}
	return t;
}

enum class FirstStartChoice {
	None,
	Next,
	Right,
	Left,
	Turn,
	Seated,
	KeepSeated,
	Back,
	RunBySwing,
	RunByStick,
	PlacesKeep,
	PlacesReset
};

// The buttons: the adjust-hands window's on Measure and Which hand, the
// controls card's on Controls. Only practice offers Skip; the card's
// Close is Next too, its Next and Back turn its page.
inline FirstStartChoice ChooseFirstStart(FirstStartPage page, int button) {
	switch (page) {
	case FirstStartPage::Welcome:
	case FirstStartPage::Practice:
	case FirstStartPage::Tutorial:
		return button == kAdjustHandsPrimary ? FirstStartChoice::Next : FirstStartChoice::None;
	case FirstStartPage::Mode:
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::Next;  // on to the T-pose
		}
		if (button == kAdjustHandsSecondary) {
			return FirstStartChoice::Seated;  // to the seated page, Full VR untouched yet
		}
		return FirstStartChoice::None;
	case FirstStartPage::Measure:
		// The pose itself goes on (ChooseFirstStartMeasured); the buttons go back.
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::Back;
		}
		if (button == kAdjustHandsSecondary) {
			return FirstStartChoice::Seated;
		}
		return FirstStartChoice::None;
	case FirstStartPage::Places:
	case FirstStartPage::Stow:
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::PlacesKeep;
		}
		if (button == kAdjustHandsReset) {
			return FirstStartChoice::PlacesReset;
		}
		return FirstStartChoice::None;
	case FirstStartPage::Seated:
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::KeepSeated;
		}
		if (button == kAdjustHandsSecondary) {
			return FirstStartChoice::Back;
		}
		return FirstStartChoice::None;
	case FirstStartPage::WhichHand:
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::Right;
		}
		if (button == kAdjustHandsSecondary) {
			return FirstStartChoice::Left;
		}
		return FirstStartChoice::None;
	case FirstStartPage::RunBy:
		if (button == kAdjustHandsPrimary) {
			return FirstStartChoice::RunBySwing;
		}
		if (button == kAdjustHandsSecondary) {
			return FirstStartChoice::RunByStick;
		}
		return FirstStartChoice::None;
	case FirstStartPage::Controls:
		if (button == kControlsCardPrimary) {
			return FirstStartChoice::Turn;
		}
		if (button == kControlsCardSecondary) {
			return FirstStartChoice::Next;
		}
		return FirstStartChoice::None;
	default:
		return FirstStartChoice::None;
	}
}

// Where Back goes: the choice, from the T-pose and from the seated page alike.
inline FirstStartPage BackPageFrom(FirstStartPage) { return FirstStartPage::Mode; }

// What the frame's measurement does on the measure page: measured, the chain
// goes on as Next does; refused, nothing - the page shows the reason.
inline FirstStartChoice ChooseFirstStartMeasured(bool measured) {
	return measured ? FirstStartChoice::Next : FirstStartChoice::None;
}

// The XML a page's window comes from (under the game's folder), null for a
// page without a window of its own.
inline const char* FirstStartWindow(FirstStartPage page) {
	switch (page) {
	case FirstStartPage::Welcome:
	case FirstStartPage::Tutorial:
	case FirstStartPage::Mode:
	case FirstStartPage::Measure:
	case FirstStartPage::Places:
	case FirstStartPage::Stow:
	case FirstStartPage::Practice:
	case FirstStartPage::Seated:
	case FirstStartPage::WhichHand:
	case FirstStartPage::RunBy:
		return "Data\\Menus\\Generic\\OBVR_AdjustHands.xml";
	case FirstStartPage::Controls:
		return "Data\\Menus\\Generic\\OBVR_Controls.xml";
	default:
		return nullptr;
	}
}

// Whether the guide's first window hides the main menu and holds its film in
// the tick it opens: in front of the main menu with the dome on, where the
// stage hides them at the frame's end - after that frame was drawn with the
// main menu and the window's first fade step over it (docs/flicker-inventory.md
// OB-3). The stage does it again (it is idempotent) and shows them at the end.
inline bool GuideHidesMainMenuAtBegin(bool inWorld, bool domeOn) { return !inWorld && domeOn; }

// The guide's stage over its settings pages (game::StartGuideShowing): it
// stays while a next page of the guide is asked for (the combat page after the
// comfort page), and ends where the last of them closes or is skipped -
// decided there, not by whichever caller asks first, as the getter's own side
// effect did (docs/flicker-inventory.md OB-2).
inline bool GuideSettingsStageStays(bool comfortUp, bool nextPageAsked) { return comfortUp && nextPageAsked; }

// How a page that is done hands over to the next (docs/flicker-inventory.md
// OB-1; Nadi, 2026-11-29: "Kein Flackern"). Closing the window and opening the
// next one on a later tick left frames with no window at all in the dome, the
// generic menu's close and open, and the main menu on top in between (OBVR.log
// of 2026-11-28: Generic -> Main -> Generic at every page). A next page on the
// same window is written into the open one, as Seated and Back always were
// (InPlace); another window closes this one and opens its own (Reopen); the
// chain's end or its comfort page closes it (Close).
enum class FirstStartTurn : UInt8 { InPlace, Reopen, Close };

inline bool SameWindowFile(const char* a, const char* b) {
	if (a == nullptr || b == nullptr) {
		return false;
	}
	while (*a != '\0' && *a == *b) {
		++a;
		++b;
	}
	return *a == *b;
}

inline FirstStartTurn FirstStartTurnTo(FirstStartPage done, FirstStartPage next) {
	if (FirstStartEnds(next) || FirstStartSwitchesOff(next)) {
		return FirstStartTurn::Close;
	}
	return SameWindowFile(FirstStartWindow(done), FirstStartWindow(next)) ? FirstStartTurn::InPlace
	                                                                       : FirstStartTurn::Reopen;
}

}  // namespace obvr::ui
