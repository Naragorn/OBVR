# OBVR 0.3.0 - the release texts

Nadi 2026-12-13: "lass gleich v0.3 mit obng releasen auf nexus git und discord" - no release
candidate, 0.3.0 goes out in full, OBNG bundled. Written from the beta posts
(docs/discord-hand-tracking-beta.md, beta 5 to 10), the fixes test's post
(dist/OBVR-0.3.0-fixes-test-discord.txt) and the commits since beta 10 (bafb6025..main).
The GitHub release is published from here; the Discord post and the Nexus upload are Nadi's.

## GitHub release notes

> **OBVR 0.3.0 - Full VR is here**
>
> The biggest update so far. Everything the Discord testers have been playing since October is
> now in the normal download.
>
> **Play standing, with your hands.** The first start asks how you want to play: seated with
> mouse, keyboard or gamepad as before, or Full VR with motion controllers. A short guide in the
> headset walks you through the controls.
> - Swords hit where the blade touches. Block with whatever is in the way: shield, blade, torch,
>   bow or your forearms.
> - Grab, throw and drink. Weapons, shields and potions hang at your hips and shoulders.
> - Charged spells, two-handed grips, kicks, shoves, and a fast blow can take off a head or a limb.
> - Grab people by the arm or the collar, choke them, or pull them to the ground.
> - Ride with real reins: grab them, flick to go faster, pull back to stop.
> - Swim with your arms: close your hands in the water and pull yourself forward.
> - Your inventory, magic, map and stats sit in your off hand like a scroll. Books are read in
>   your hand. The last tab is a mirror with a camera.
>
> **Smoother.** OBNG now comes in the zip. It draws both eyes at once and cuts many of the
> game's hitches. Five small fixes of mine come along too: Sep2026LoadingCrashFix (the crash
> before the loading screen since the September 2026 Windows update), Engine Crash Fixes (crashes
> in the game itself), FoliageAA (shimmering leaves), WaterAA (flickering water) and Oblivion
> Frame Fixes (smoother frames). Each also has its own release, for flat players too.
>
> **Seated players** get the speed-ups and fixes as well. Nothing changes in how you play.
>
> **Install:** unzip into Oblivion's `Data` folder (or install it as a mod in Mod Organizer 2)
> and run `OBVR-doctor.bat` in `Data/OBSE/Plugins`. Coming from 0.2.x: overwrite everything.
> To keep your own settings, leave out `OBVR.ini`: your old one keeps working, and new settings
> take their defaults. Full instructions in the
> [README](https://github.com/Naragorn/OBVR#installing).
>
> **Known:** Full VR still has rough edges. Tested with Index and Quest controllers; others may
> work. Swimming with your arms is new and still rough; you can turn it off in the VR options
> ("Swim with your arms", on the Moving page). If a crash happens, `OBVR.log` next to
> `OBVR.dll` says where - please send it.
>
> Bugs, questions and screenshots: https://discord.gg/8uZC5sxmSZ or the issues here.
> Thanks to everyone on the Discord who tested the betas and sent logs.

## The Discord post

> **OBVR 0.3.0 is out** - the full release, no more betas.
> https://github.com/Naragorn/OBVR/releases/tag/v0.3.0 (zip attached here too)
>
> Thank you all for testing. Everything from the betas is in, OBNG and my five fixes are in the
> zip, and seated players get it all through the update notice.
>
> New since the last test build:
> - **Riding with reins** has its own page in the start guide. Pulling the reins up and back
>   again and again no longer spurs the horse on, so you can stop it.
> - The start guide's music: Samuel Sheppard's "King and Country" from his Oblivion in Lofi.
> - Grab people: by the arm, the collar or the neck.
>
> Install: unzip over `Data` and overwrite. To keep your own settings, leave out
> `OBVR.ini`. The start guide comes back once.
>
> Found something? Send me your `OBVR.log` (next to `OBVR.dll`).

## Nexus

- **Version:** 0.3.0.
- **Short description:** Play the original Oblivion in VR: real 3D, head tracking, your menus in
  the headset, and Full VR with motion controllers - swords, shields, spells and reins in your
  hands. Free and open source.
- **Changelog entry:** 0.3.0: Full VR with motion controllers in the download (the first start
  asks how you want to play); OBNG bundled (both eyes in one pass, fewer hitches); Engine Crash
  Fixes, FoliageAA 1.1, WaterAA, Oblivion Frame Fixes 1.1 and Sep2026LoadingCrashFix bundled.
- **Files tab:** `OBVR 0.3.0`, version 0.3.0, Main File, the GitHub release zip. Mark 0.2.2 as
  old.
- **Permissions, third-party content:** add OBNG and the five fixes (each GPL-3.0, its licence
  beside its DLL in the zip).

## What goes in the zip (Nadi 2026-12-13)

"für den releasen von v0.3 bundlen wir das neueste obvr von main, neuesters: engine fixes, wateraa,
foliageaa, obng, septermber fix" and "frame fixes 1.1 als eigene dll mit rein, neuste version
davon"; "alle plugins bekommen ein release auf git und nexus". The newest of each is the DLL both
games run (each repository's newest build; rebuilt 2026-12-13, ninja had nothing to do):
OBVR main, OBNG 9ad066d1 since 2026-12-15 (58ea1878 before; build-plugin, OBNG-player.ini), Engine Crash Fixes b89fcae6 (main
c933678), WaterAA c81e0e3f (no source change since), FoliageAA 1.1, 15e0bcc5 (built 2026-12-07 with the 2/2 default; GitHub's v1.0 holds another zip, so Nadi 2026-12-13: "joo 1.1 dann"), Oblivion Frame
Fixes 1.1 c9516dee (ad9e21e), Sep2026LoadingCrashFix e3581a50 (0.2.0). A test pack to the
scratchpad held all seven DLLs as pinned (82 files). Releases of their own before OBVR's:
Engine Crash Fixes, WaterAA, Frame Fixes 1.1, FoliageAA 1.1 and OBNG have none on GitHub yet.

## The final zip (packed 2026-12-15, not published)

Nadi 2026-12-15: "schwimmen dabei! gleich 0.3" - no RC2. dist/OBVR-0.3.0.zip, 19,684,484 bytes, 82
files, SHA-256 80d8ec970aef05b7 (packed again 13:37 with OBNG's new 0.1.0 build; the first, 291ecbdb, is void); OBVR.dll ffd8d77b1106bc59 (source of 5a184ca8, so with the
alchemy fix b51fb40b and #6's fix, which RC1 lacks), the companions as pinned, OBNG 9ad066d1
(`EquipReloadOnce`) with its player INI. swim-arms, handover-item and living-hold-fight PASS with
the zip's own OBVR.dll, OBNG.dll and OBNG.ini (20261215-133752-slot1 to 3, light, no SteamVR). Not run: this zip
installed fresh, the headset. Published only when Nadi says "release".

## Release candidate 3 (2026-12-16, packed, not posted)

Nadi's yes to a new candidate with the new Engine Crash Fixes was given in the OBNG session. dist/OBVR-0.3.0-rc3.zip,
19,689,337 bytes, 82 files, SHA-256 326bb6d13511e042. Compared with rc2 by CRC, only EngineCrashFixes.dll
(377ce00153e1c615, its repo's 6240009), its INI and its README differ; OBVR.dll ffd8d77b and OBNG.dll
9ad066d1 are rc2's. A first pack had taken a later OBNG build from ../OBNG: the packer now refuses any
OBNG.dll but the one pinned in tools/release-companions.json. Packed with
`--tag=-rc3 --obng-dir artifacts/companions/OBNG` (rc2's three OBNG files, set aside there).

Runs with the zip's own files (--light, no SteamVR, 2026-12-16 11:01-11:04): inventory-drop, handover-torch,
handover-bow and living-hold-fight PASS. menu-facing and dialog-talk FAIL, and fail alike with rc2's
Engine Crash Fixes: menu-facing counts a third "placed in front of the body", the box another plugin shows
after the load (the menu itself is placed as expected); dialog-talk never gets its menu open (cause not
looked for; its two runs of 2026-11-20 failed too). Not checked: clicking through a conversation, hours of play,
quitting, Windows, real SteamVR, the headset, a fresh install of the zip.

> **OBVR 0.3.0 release candidate 3** (OBVR-0.3.0-rc3.zip, attached)
>
> Same as release candidate 2, with a newer Engine Crash Fixes. Please use this one from now on.
> If nothing big turns up, 0.3.0 comes out in a few days.
>
> **New in Engine Crash Fixes**
> - Fixed a crash after hours of play without a restart.
> - Fixed a crash when a guard with a torch puts a bow away.
> - Fixed a possible crash when you click through a conversation or a menu.
>
> **Please test these, on top of the list from release candidate 2:**
> 1. **One long session.** Play as long as you like without restarting the game. Does it stay
>   stable?
> 2. **Menus and conversations.** Click through conversations, the inventory and other menus with
>   the laser.
> 3. **Guards at night.** Watch guards with torches and bows, also when they go through doors.
> 4. **Quitting.** Does the game close cleanly, also after a long session?
>
> **Install:** unzip into `Data` (with Mod Organizer: over your OBVR mod) and overwrite. To keep
> your own settings, leave out `OBVR.ini`.
>
> If it crashes, please send `OBVR.log` (next to `OBVR.dll`) and the crash log.

## Release candidate 2 (2026-12-15, the last test round)

Nadi 2026-12-15: "0.3 releasen wir in paar tagen, eine letzte beta runde mit allem bisher und dem
neuen obng", then "wir nennen es dann nicht beta sondern release candidate". rc2, because rc1 was
packed 2026-12-13. dist/OBVR-0.3.0-rc2.zip holds the same files as dist/OBVR-0.3.0.zip above
(compared by CRC; SHA-256 595fa080d84db65a), so that zip's three runs stand for it. 0.3.0 itself is packed again after this
round. Posted on Discord by Nadi 2026-12-15. Not run before the post, as far as recorded here: a
fresh install of the zip, the headset.

> **OBVR 0.3.0 release candidate 2** (OBVR-0.3.0-rc2.zip, attached)
>
> This is the last test round. If nothing big turns up, 0.3.0 comes out in a few days. Please tell
> me if anything is worse than before.
>
> Everything is in one zip: OBVR, the newest OBNG and five small fixes of mine - Engine Crash Fixes,
> Oblivion Frame Fixes 1.1, FoliageAA 1.1, WaterAA and the Sep 2026 Loading Crash Fix.
>
> **The latest changes**
> - OBNG: fixed a hitch when a guard swaps a bow for a sword.
> - Fixed a crash when you pass a weapon to your other hand at your chest. (@pgratz1)
>
> **Please test these:**
> 1. **Performance.** Walk or ride through a city and out into the open. Any hitches or stutters?
> 2. **Swimming.** Close your hands in the water and pull yourself forward. This is new and still
>    rough. You can turn it off in the VR options: "Swim with your arms", on the Moving page.
> 3. **Riding with the reins.** Grab the reins, flick to speed up, pull back to slow down. Can you
>    always stop the horse?
> 4. **Passing things over.** Hand your weapon, bow or torch to the other hand, also close to your
>    chest.
> 5. **Grabbing people.** Grab someone by the arm, the collar or the neck and pull. Do they react
>    like you expect?
> 6. **Water.** Look at a lake, a river and the sea while you turn your head. Any flicker?
> 7. **The hand menu and its camera.** Anything hard to hit or read? Do the photos look right?
>
> **Install:** unzip into `Data` (with Mod Organizer: over your OBVR mod) and overwrite. To keep
> your own settings, leave out `OBVR.ini`. The start guide may come back once.
>
> If it crashes, please send `OBVR.log` (next to `OBVR.dll`) and the crash log.

## The release candidate on Discord (2026-12-13)

Nadi: "wir packen alles erstmal in eine discord post und bitten die tester: performnace, wasser und
reiten zu testen", then "ach und das menu und kamera!" and "uznd npc grabben". Packed 2026-12-13 18:25 from main b0e6a9d1 (OBVR.dll d34fb209, built from
ee3f0422's source): dist/OBVR-0.3.0-rc1.zip, 19,681,565 bytes, 82 files, SHA-256 f1a323061381af1b;
the seven DLLs as pinned (tools/release-companions.json). Nadi posts.

> **OBVR 0.3.0 release candidate** (OBVR-0.3.0-rc1.zip, attached)
>
> This is what I want to release as 0.3.0 - no more betas after it. Please give it a go and tell me
> if anything is worse than before.
>
> Everything is in one zip: OBVR, OBNG and five small fixes of mine - Engine Crash Fixes (new),
> Oblivion Frame Fixes 1.1, FoliageAA 1.1, WaterAA and the Sep 2026 Loading Crash Fix.
>
> **Please test these:**
> 1. **Performance.** Ride or walk through a city and out into the open. Does it hold your
>    headset's rate? Any new hitches or stutters?
> 2. **Water.** Look at a lake, a river and the sea, near and far, while you turn your head. Any
>    flicker, shimmer or reflections that jump?
> 3. **Riding with the reins.** Grab the reins, flick to speed up, pull back to slow down and stop.
>    Can you always stop the horse? Does steering feel right? (Riding has its own page in the start
>    guide now.)
> 4. **The hand menu.** Open it (left B, or pull it open with both hands), tap and scroll, flip
>    the pages, walk with it open. Anything hard to hit or read?
> 5. **The camera.** The last tab of the hand menu: turn the lens to take a selfie or a photo of
>    the world, with A or the self-timer. Do the photos look right?
> 6. **Grabbing people.** Grab someone by the arm, the collar or the neck, pull them along or to the
>    ground. Do they react like you expect?
>
> If you have a moment more: the start guide from the beginning, and any crash - please send the
> `OBVR.log` (next to `OBVR.dll`) and the crash log.
>
> **Install:** unzip into `Data` (with Mod Organizer: as a mod, or over your OBVR mod) and
> overwrite. Your `OBVR.ini` stays as it is. The start guide comes back once.
