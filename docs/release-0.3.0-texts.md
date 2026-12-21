# OBVR 0.3.0 - Full VR

## Release preparation, 2026-12-21

Unpublished. Use the release branch `codex/release-0.3.0` for the eventual tag.
Keep the work on hand physics, combat, reins and the tablet after `73f4c6e2` on
`main` for a later version. Use the visible inventory candidate below for the next headset test.
The earlier frozen archive predates this change.

The GitHub, Discord and Nexus texts below are drafts for publication.
Nadi handles Discord and Nexus. See the [Nexus page and upload checklist](nexusmods-page.md)
and [package checks](#package-checks) before publishing.

## GitHub release notes

> **OBVR 0.3.0 brings Full VR to the original Oblivion.**
>
> Pick **Full VR** on first launch to play standing with motion controllers.
> The in-game guide helps you set up your reach and shows you where to draw your weapons.
> Practice opening and closing your inventory right after placing the gold ring, or choose Skip.
> Prefer sitting down with a gamepad or mouse and keyboard? Pick **Vanilla VR**.
>
> - Draw a sword from your hip, block with a shield and take a two-handed grip on a heavy weapon.
> - Aim spells with your hand, draw a bow and pass items between hands.
> - Grab a potion and bring it to your mouth to drink. Bring loot to your chest to keep it.
> - Open your inventory and map in your off hand. Pick up a book and read it in your hand.
> - Ride with reins or steer with the stick. In the water, close your hands and pull to swim.
>
> **Both modes include [OBNG 0.1.5](https://github.com/Naragorn/OBNG/releases/tag/v0.1.5)**
> for smoother play, plus Engine Crash Fixes, FoliageAA, WaterAA, Oblivion Frame Fixes
> and Sep2026LoadingCrashFix. They come in the same download.
>
> **Installing or updating**
>
> 1. Follow the [setup guide](https://github.com/Naragorn/OBVR/blob/v0.3.0/README.md#what-you-need)
>    for the original game. Turn off the Steam Overlay for Oblivion.
> 2. Install `OBVR-0.3.0.zip` in Mod Organizer 2 or extract it into the game's `Data` folder.
>    If you're updating, keep your own `OBVR.ini` and `OBVR_Controls.ini` if you customized them.
>    Replace both `OBNG.dll` and `OBNG.ini`, even if you played a release candidate.
> 3. Run `OBVR-doctor.bat` in `Data/OBSE/Plugins` on Windows or
>    `python3 obvr-doctor.py` from that folder on Linux.
>
> Index and Quest controllers have been tested. Swimming with your arms still has rough edges.
> You can turn off **Swim with your arms** under **Moving** and use the stick.
>
> If something goes wrong, please share `OBVR.log` and `OBVR.log.prev` from the folder
> containing `Oblivion.exe` on [Discord](https://discord.gg/8uZC5sxmSZ) or in
> [a bug report](https://github.com/Naragorn/OBVR/issues).
> Thanks to everyone who tested the betas and sent logs.

## The Discord post

> **OBVR 0.3.0 is out!**
> https://github.com/Naragorn/OBVR/releases/tag/v0.3.0
>
> Choose **Full VR** to draw your sword, pull a bowstring and ride with the reins.
> Choose **Vanilla VR** to keep playing seated. Both modes get OBNG 0.1.5 and all five fixes.
>
> **Played a release candidate?** This download includes OBNG fixes for fast travel and
> Mod Organizer 2. Replace both `OBNG.dll` and `OBNG.ini` when you update.
> Keep your own `OBVR.ini` and `OBVR_Controls.ini` if you've customized them.
>
> Install the zip with Mod Organizer 2 or unpack it into Oblivion's `Data` folder.
> If you run into trouble, please send `OBVR.log` and `OBVR.log.prev` from the same
> folder as `Oblivion.exe`. Thanks for all the testing and feedback!

## Nexus

**Version** 0.3.0

**Short description**

Play the original Oblivion (2006) in VR. Choose Full VR to swing a sword, draw a bow and cast spells with motion controllers, or play Vanilla VR seated with a gamepad or mouse and keyboard.

**Main file description**

Full VR and Vanilla VR in one download. Install with MO2 or extract into Oblivion's Data folder. Includes OBNG 0.1.5, five fixes and openvr_api.dll. See the Description tab for setup and upgrades.

**Changelog**

- Choose Full VR with motion controllers or seated Vanilla VR. Switch in settings under Start & help.
- Draw weapons, block, aim spells, drink potions and pick up loot with your hands.
- Tap your map and inventory, ride with the reins and swim with your arms.
- Check your setup with the included OBVR doctor.
- Includes OBNG 0.1.5 with fixes for Mod Organizer 2 and fast travel, plus Engine Crash Fixes, FoliageAA 1.1, WaterAA, Oblivion Frame Fixes 1.1 and Sep2026LoadingCrashFix.

**Pinned post**

Full VR is now in the Files tab! Download OBVR 0.3.0 here on Nexus and choose Full VR for motion controllers or Vanilla VR to play seated. If you already finished the welcome guide, press Insert and look under Start & help to switch modes.

Coming from a release candidate? Replace both OBNG.dll and OBNG.ini. Keep your own OBVR.ini and OBVR_Controls.ini if you customized them.

Thanks to everyone who tested it. If you run into trouble, look for OBVR.log and OBVR.log.prev next to Oblivion.exe. Please share both logs in the Bugs tab or on Discord. https://discord.gg/8uZC5sxmSZ

## Package checks

The release starts from RC3 (`73f4c6e2`). RC3's OBVR sources and game assets match
`5a184ca8`, including the fixes for [#4](https://github.com/Naragorn/OBVR/issues/4),
[#5](https://github.com/Naragorn/OBVR/issues/5) and [#6](https://github.com/Naragorn/OBVR/issues/6).
The tester confirmed #6 on a later build. #5 is still awaiting a headset check.

RC2 and RC3 differ only in Engine Crash Fixes (DLL, INI and README). Keep RC3's
build of that plugin. Take OBNG from the published [0.1.5 release](https://github.com/Naragorn/OBNG/releases/tag/v0.1.5)
(`62f3728`), including its player INI. This brings the [MO2 fix](https://github.com/Naragorn/OBNG/releases/tag/v0.1.1)
and the [fast travel fix](https://github.com/Naragorn/OBNG/releases/tag/v0.1.4).
The earlier INI turns the menu cache on. The published one leaves it off.

| Input | SHA-256 |
| --- | --- |
| OBVR-0.3.0-rc3.zip | `326bb6d13511e042873909b3336a2b113db99d299d9722f4b2bc355f0bdc9abe` |
| OBNG-0.1.5.zip | `5252f584e8ca58d5785c561dbd788e7f476ed62328dada0dfe6c81547ed7aad3` |
| OBNG.dll | `75457489b06cf933f537aab0b4f0765647473f6bbbfd833a11e8cc364967e9e3` |
| OBNG.ini | `57f2f10b94718d7c0f6c90f78bb1a0467d3cc5d6c7bc0d78d582a46d820641d0` |

For the Linux packer, stage the three OBNG files from the published zip in
`artifacts/companions/OBNG` as `build-plugin/OBNG.dll`, `plugin/OBNG-player.ini`
and `LICENSE`. Use `--obng-dir artifacts/companions/OBNG`. Keep the five other
plugins as pinned in `tools/release-companions.json`. Keep the matching OBVR
and OBNG maps for crash reports.

### Visible inventory candidate, 2026-12-21

Use the complete ZIP in `artifacts/release-0.3.0/page-package`. Checked
all 83 paths, ZIP integrity and the DLL and DDS against the test inputs.
Compared with the previous guide package, this adds the inventory DDS
and changes OBVR.dll and the two doctor scripts. Both doctors and the
plugin now check 51 files.

| Output | SHA-256 |
| --- | --- |
| OBVR-0.3.0.zip | `223f13c92d0fed6ab0708860779ede7ec56edacffea307b79147916a6718bcdc` |
| OBVR.dll | `0844ac772020e6368e510ac1560676d724d74522ec24cdc747a8ac74f34db35a` |
| OBVR-0.3.0.map | `720ae241cbf7bd653548650f0df085f4987a6c597b894ab921a3bb37658dd415` |

Guide revision 6 offers practice again. The guide uses the same tablet
placement and centre-out crop as gameplay, with a fixed inventory picture
on an overlay. It never opens a save or accepts item selections. A missing
picture leaves the gesture instructions and Skip available.

The source is the inventory layer of an isolated OBVRHarness save
(`guide-inventory-capture.txt`, full Dream Air resolution for the picture,
`capture-weapons/20261221-152109-slot1` under `artifacts/release-0.3.0/scroll-runs`).
From the 2018 by 844 layer, export only the 448 by 480 panel at x=12, y=75
as uncompressed RGB DDS without mipmaps. The saved practice canvas matched
that panel pixel for pixel. The first capture without equipment contained
mod entries and was discarded.

All 403 Linux tests passed normally and with ASan and UBSan after updating
the asset lists and doctor counts. Both final Linux harness runs passed.
The light main-menu run exercised retry, opening to 34 cm, partial closing
and hiding on completion. The laser run used full Dream Air resolution for
aiming and hid the fully open page on Skip. An earlier light run verified
the text fallback with the texture missing. The local installation matched
the package with the player's settings and bindings preserved.

The stand-in records overlay calls,
not the composited view. Confirm visibility, scale and orientation with a headset.

### Earlier guide candidate, 2026-12-21

Compared with the previous frozen ZIP, only OBVR.dll
and the AdjustHands, Controls, Onboarding and Settings menu XMLs changed.
Checked ZIP integrity, all 82 paths and each file's contents.

| Output | SHA-256 |
| --- | --- |
| OBVR-0.3.0.zip | `e1b32e099cc59d39ae213dc9de2f3e65b4542ac3a7e78f942c6a71bd02e29d81` |
| OBVR.dll | `2c95cccc538542191893681e6007d40216b93c1c868c643c5f0f1e1063bd226f` |
| OBVR-0.3.0.map | `06c9239b3c7d441165f6dbf71c2e65a0ffead8547afb3a614a6d2032627fd305` |

Guide revision 5 adds inventory practice after placing the ring. The guide
shows two short sections on each text page and keeps drawings alongside
the pose and controls. During practice the lower section explains that
Traditional inventory on the Comfort page puts the menu in front and
disables the gesture. The same setting is under Laser & wrist menus in
the full settings. Skip only advances the guide.

All 403 Linux tests passed normally and with ASan and UBSan. Isolated
Proton runs under `artifacts/release-0.3.0/release-guide-runs` used full
Dream Air resolution for text inspection and laser aim, with LayerDump
and the packaged menus linked into each slot. The main-menu script also
turned through all five controls drawings. Both main-menu scripts ended
after five seconds idle in this last layout pass. The earlier full runs
including 30 seconds idle are in `all-runs`. The seated script used
ShowAtStart=0 and StartGuide=0 to load a save before calling the guide.
All three scenarios passed on the packaged DLL (150801 slots 1 and 4,
150832 slot 2). The first attempt to start the laser test had no free slot.
The Linux install matched the package after deployment, with both user
INIs preserved. Physical controllers and the ring overlay still need a
real headset check.

### Earlier practice prototype, b806c10c

Guide revision 5 offers the updated guide once to returning players. In Full VR
the saved ring stays fixed. The practice page runs the two-grip scroll on its own
state, shows sample items on the parchment and never sends an inventory key.
Keep holding both grips until closed, or choose Skip to go to the sword hand.

Local candidate in `artifacts/release-0.3.0/practice-package`. ZIP integrity and
all 82 paths checked against the previous frozen package. Only OBVR.dll changed.

| Output | SHA-256 |
| --- | --- |
| OBVR-0.3.0.zip | `abc7fb5c037e1b3e2e2149ceb89ef008a39e6e7a119e0a469087af6efadf37bb` |
| OBVR.dll | `e16c1aded47f4309af34851ae00662ef8de85b256d1476cb3f84cb6c63add2f9` |
| OBVR-0.3.0.map | `a248d66c8064dca7bd4b69e7a8e5fec6caf1fdbfb482f80787e50c64ebaab335` |

Linux build and 403 tests passed both normally and with ASan and UBSan.
Isolated Proton harness slots used OBNG 0.1.5 and the stand-in runtime.
Logs are under `artifacts/release-0.3.0/practice-runs`.

- The first run exposed a rejected vertical bar in the sample list. Added a
  menu encoding test for each step and replaced the separators with commas.
  `guide-end-main-menu` passed on retry (145402-slot1), including early
  release, retry, full opening, closing and automatic advance. Checked all
  five LayerDump states at full resolution. No game inventory key was sent.
- `guide-end-laser-clicks` passed on the first build (145159-slot2). Full
  resolution preserves the calibrated laser aim for the centered Skip button.
  The final DLL also passed a shortened run (145530-slot2) ending at the
  sword-hand choice. Before the Skip mark, place the hands at (+/-0.05,
  -0.33, -0.17), wait 0.6 seconds, squeeze both grips for a second and
  return the right hand to its laser position. The pull prompt appeared
  and button 9501 advanced the guide with the grips still held.
- `first-start-seated` and `tablet-scroll` passed with `--light` (145402, slots
  3 and 2). Save scenarios used ShowAtStart=0, GuideRevision=5 and StartGuide=0.
- Still needs a headset check for the ring overlay, controller feel and laser.

### Previous frozen package (before inventory practice)

The only changes in OBVR itself are the words on the Full VR welcome screen in
`assets/menus/generic/OBVR_Onboarding.xml` and its fallback in `src/ui/Onboarding.cpp`.
The new tests failed on the old beta wording and passed after the text changed.
The first-start choices, defaults, guide revision and game logic are unchanged.

| Output | SHA-256 |
| --- | --- |
| OBVR-0.3.0.zip | `dde5a43c6c13b277ed398a491313426604a72915cc7677bd1a0c1163cad02af2` |
| OBVR.dll | `7703fb74d6bcc235f3da65e645b20b2a7e2d271afe70114985e475254170cd45` |
| OBVR-0.3.0.map | `016aeaf32e02fa67e782ae12ecc98e387c776cbd4f74147712af2a404d9406e8` |

Keep this previous build for comparison only. Check with
`sha256sum -c OBVR-0.3.0.sha256` in `dist`. The old December 15 package is in
`dist/archive/2026-12-15/`. A new build or repack can change the hashes.

- Linux clang-cl release build with `tools/build-linux.sh --test --no-deploy`.
  All 403 tests passed both normally and with ASan and UBSan.
  [Windows CI](https://github.com/Naragorn/OBVR/actions/runs/50772177403)
  built and tested the DLL source at `598d02ac`. The final wording in the XML
  and its test at `8bea82f4` were checked on Linux. The DLL stayed byte-identical.
- `python3 tools/package-release.py --out-dir dist-final --obng-dir artifacts/companions/OBNG`
  produced 19,691,752 bytes and 82 files. All eight DLLs are x86. Checked ZIP integrity,
  unique names, exact extracted bytes and DLL pins. Compared with RC3, 78 files are
  byte-identical. Only OBVR.dll, OBVR_Onboarding.xml, OBNG.dll and OBNG.ini differ.
- The packaged doctor on a clean extraction with local dependencies linked in
  found all 50 expected OBVR files, xOBSE, MenuQue and the OBNG stereo settings.
  It reported the local Steam Overlay enabled for Oblivion. No Steam settings changed.

### Game checks, 2026-12-21

Linux Proton with the stand-in runtime, the runner at `a905a7ff`, the release
branch's scenarios and the packaged DLLs and INIs. All runs used isolated
slots with `--headless --parallel --no-steamvr --no-jalod`, plus `--data-from`
for a copy of the installed Menus folder with the zip's menus overlaid.
Other mods were still present. Logs are under `artifacts/release-0.3.0/final-runs`.
Use `--light` except for the laser guide, which needs the full Dream Air
resolution for its aim and the layer dumps.

- The fresh INI shows the mode picker before the console can load a save.
  A preliminary save scenario stalled there and the scripted guide actions
  hit the wrong page. For tests after the choice, set
  `ini Onboarding ShowAtStart=0` in the test script only. Leave it on for the laser guide.
- `guide-end-laser-clicks` with `--save continue` selected Full VR but missed the
  welcome click in the first layout check (`103620-slot1`). The earlier XML also left
  one word of the next sentence on the first line. The final XML reads
  “Play with your hands.” on one line in the walkthrough layer dump.
  `guide-laser-check` (`104557-slot4`) passed through the guide to the main menu
  and stayed there for 30 seconds. It used the same scenario with LayerDump and
  NativeMenuTrace enabled, 7 seconds instead of 3 before the welcome mark and
  0.4 seconds instead of 0.2 for single right-trigger presses. The first miss
  is unexplained.
- `handover-held-at-chest` passed (`105317-slot3`). No second take or crash.
- `bound-weapon-let-go` passed (`111115-slot3`). Dropping the bound weapon was
  refused and the subsequent hit registered.
- `first-start-seated` passed (`110125-slot3`), including Back and saving Vanilla VR.
- `swim-arms` passed (`110157-slot1`). Horizontal distances in game units were
  0.0 at rest, 0.0 with hands open, 755.5 crawl, 619.9 breaststroke and 664.8 stick.
- `steamvr-quit` passed (`110747-slot1`). The script simulated a quit event.
  The game acknowledged it once and exited. This does not test the real dashboard.
- `load-popup-black` passed (`105706-slot3`). The box appeared over Loading.
  At frame 1014 the log reported the load's black lifting. A compositor and a
  real headset are still needed to check the visible result.
- `menu-facing` failed its total of two placements (`105241-slot1`).
  The log shows one extra Generic window explicitly identified by the harness
  as another plugin's box. Checking the same log by menu ID found one Pause
  at 0 degrees, the glide and settle, then one journal placement at 98 degrees.
- `dialog-talk` failed to activate the sleeper (`105703-slot1`), as it had on
  RC2 and RC3. The scenario aims with the head. Full VR picks with the hand
  (`src/camera/CameraHook.cpp`, `SetWorldPickHandRay`). Repeated as
  `dialog-talk-hand` (`110605-slot2`) with `right pos 0.12 -0.35 -0.35` after
  `head pitch -29`, and `right rot 18 0 0`, `right rot 15 0 0`, `right rot 12 0 0`
  after the three head pitches respectively. The wrapper ended with SIGTERM.
  The game finished the script at 57.91 seconds. Checked the saved slot log
  directly against every original expect and reject line. Talk was clicked
  on `button_2`, Dialog opened, and the camera stayed in first person.

Before publishing, check a real headset with the current candidate, especially clicking through
the guide at normal speed, a dialogue, a quest pop-up on arrival and fast travel.
The stand-in tests do not cover the compositor or physical controllers. Long play,
an end-to-end MO2 install and a Windows play session with this package remain untested.
The later harness-only `fast-travel` command is absent from RC3. No newer game
code was pulled in to run that scenario.

## Earlier packages and tester posts

The records below describe earlier downloads and their test runs. Use the installation and
log instructions above for 0.3.0.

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
