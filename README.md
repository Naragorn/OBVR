# OBVR · Full VR for Oblivion (2006)

**[Download 0.3.0](https://github.com/Naragorn/OBVR/releases/download/v0.3.0/OBVR-0.3.0.zip)** · [Setup](#what-you-need) · [Controls](#controls-in-full-vr) · [Nexus Mods](https://www.nexusmods.com/oblivion/mods/56559) · [Discord](https://discord.gg/8uZC5sxmSZ) · [Support OBVR](#supporting-the-work)

![The Imperial City seen from Talos Bridge at dusk](docs/nexus/imperial-city.jpg)

Draw your sword from your hip. Raise your shield to catch a blow. When the fight is over, lift a potion to your lips.

Play the original **The Elder Scrolls IV: Oblivion** in stereoscopic 3D with head tracking, dialogue and menus in your headset. Both modes come in one download for Windows and Linux. Oblivion Remastered isn't supported.

## What you get

Choose how to play on first launch. To switch later, press **Insert** and toggle **Full VR** under **Start & help**.

| Mode | Controls | How you play |
| --- | --- | --- |
| **Full VR** | Motion controllers | Stand up, reach for weapons and aim with your hands. Tested with Index and Quest controllers. |
| **Vanilla VR** | Gamepad or mouse and keyboard | Play seated and aim with your head. The crosshair rests on your target. To look around with the mouse or stick instead, turn off **Head look** under **Looking**. |

In either mode, lean in for a closer look, adjust turning for comfort and press **Delete** (**Entf**) to recenter. The main menu, loading screens and videos appear on a cinema screen.

## Full VR

![Holding the reins in both hands on horseback near Weynon Priory](docs/nexus/weynon-priory.jpg)

The guide helps you line up your hands, find your weapons and place the gold ring where you can reach it.

- **Fight.** Block with your blade, grip a greatsword with both hands, draw a bow or cast a spell. Kick or shove an enemy to make space. A fast killing blow can sever a limb.
- **Explore.** Pick up a book to read it. Hold your map in one hand and tap it with the other.
- **Loot.** Pass an item between hands, throw it or bring it to the gold ring to keep it.
- **Ride.** Steer with the reins and pull back to slow down, or use the stick.
- **Swim.** Close your hands and pull through the water. Arm swimming still feels rough. To use the stick alone, turn off **Swim with your arms** under **Moving**.

### Open your inventory

![Checking the map on the docks in Anvil](docs/nexus/anvil-map.jpg)

1. Bring both hands together inside the gold ring.
2. Squeeze both grips and pull your hands apart to open the inventory.
3. Keep holding both grips and bring your hands back together to close it.

You can practice in the guide or choose **Skip**. Prefer the classic menu? Turn on **Traditional inventory** under **Comfort** to put the menu in front of you and disable the gesture.

### Controls in Full VR

This is for right-handed players. Left-handed? Set `[Hands] LeftHanded=1`.
Index and Quest controllers work. Other controllers are not tested.
You find the same list in the game: settings menu, Help, "Show the controls".

| | Right hand (weapon) | Left hand |
| --- | --- | --- |
| Trigger | bow: hold to draw, let go to shoot. Bare-handed on Quest: hold to raise your fists | cast your spell |
| Grip | at your hip or behind your shoulder: take out or put away a weapon. On an item: hold it | grab an item. At your hip or shoulder: take the bow, shield or torch |
| Swing | hit with your weapon. A long, fast swing is a power attack | punch |
| Raise your hand | - | with a shield: block |
| A | open doors, talk, use things | in the inventory: drop the item. Hold A and B together for a second: quick save |
| B | jump (in a menu: back) | tap: open the menus on your wrist. Hold 2 seconds: pause menu |
| Stick | turn. Hold up: teleport. Flick up: kick. Flick down: sneak | walk. Press in: run |
| Stick button | click: hotkey ring. Hold: wait/rest | click: spell ring. Hold: run |
| Trackpad (Index) | hold: hotkey ring | hold: spell ring |
| Both stick buttons | click: OBVR settings. Hold 3 seconds: recenter | |

More tips:

- **Picking up items:** hold the item with the grip and bring it to your chest,
  or reach for it and press A.
- **Fists:** with no weapon out, make a fist to raise your fists and open your
  hand to lower them. On Quest and other controllers that are not Index, hold
  the trigger instead; while you hold it, that hand's grip grabs nothing.
- **Give up a fight (yield):** raise both open hands, palms to the enemy, and
  move them gently left and right for a second.
- **Holsters:** you have four places on your body, both hips and behind both
  shoulders. Let go of a weapon there to put it away. Grip there to take it back.
  Swords and torches go at the hips, big weapons and bows on the back.
  What you keep at a hip hangs there, even while you use something else.
  Potions work the same way: take one and bring it to your mouth to drink.
- **Picking a lock:** point at a pin, push the stick up to push it, and pull the
  trigger when it is at the top.
- **Your own buttons:** see the next section.

### Your own buttons

You can put most actions on other buttons. Do it in `OBVR_Controls.ini`, next
to `OBVR.ini` in `Data/OBSE/Plugins/`. Changes work while the game runs.

Every line in the file starts with `;`. That switches it off, and the default
layout stays. To change an action, remove the `;` and write a button after the `=`.

Example: kick with B and jump with a flick of the right stick up.

```ini
[Buttons]
Kick=RightB
Jump=RightStickUp
```

Example: cast with the left A (X on a Quest) instead of the left trigger.

```ini
[Buttons]
Cast=LeftA
```

The actions and their default buttons:

| Action | Default |
| --- | --- |
| `Jump` | `RightB` |
| `Kick` | `RightStickUp` (needs `[Hands] Kick=1` in `OBVR.ini`) |
| `Activate` (doors, talking, using things) | `RightA` |
| `Sneak` | `RightStickDown` |
| `Run` | `LeftStickClick` |
| `ReadyWeapon` | `RightStickClick` |
| `Menus` (the Tab menus) | `LeftB` |
| `PauseMenu` | `LeftBHold` |
| `Journal` | `LeftTrackpad` |
| `QuickSave` | `LeftABHold` |
| `TogglePov` (first or third person) | `None` |
| `Cast` | the left trigger |

The buttons you can use:

| Button | What it means |
| --- | --- |
| `RightA`, `RightB`, `LeftA`, `LeftB` | a press |
| `RightAHold`, `RightBHold`, `LeftAHold`, `LeftBHold` | held until the ring over the controller is full |
| `RightStickUp`, `RightStickDown` | the right stick flicked up or down |
| `RightStickClick`, `LeftStickClick` | the stick's button |
| `LeftTrackpad` | the left trackpad's click (Index) |
| `LeftABHold` | the left A and B held together for a second |
| `None` | no button |

Good to know:

- "Right" is the weapon hand. If you play left-handed, it is the left controller.
- On a Quest, the left A and B are X and Y.
- Each button does one thing. If you give a button to a new action, the old
  action loses it.
- One action can have up to three buttons: `Jump=RightB, LeftA`.
- These stay the same whatever you write: walking and turning, the grips, the
  gestures, the hotkey and spell rings, both stick buttons (OBVR settings and
  recenter), and the buttons inside a game menu.
- Not sure it worked? `OBVR.log` has a line starting with `Config: buttons`
  that shows the layout OBVR uses.

## Known issues

- The recenter key doesn't work during the intro videos. It works from the main
  menu on.
- Some mods don't work with OBVR. See [Compatibility](#compatibility).

## What you need

- Oblivion **1.2.0.416**. The **Steam version** is tested. GOG and disc should
  work, but are not tested. OBVR works with or without the 4GB patch.
- [xOBSE](https://github.com/llde/xOBSE/releases/latest) 22.13 or newer.
- [MenuQue v16b](https://www.nexusmods.com/oblivion/mods/32200) for the menus
  in the headset. VR also works without it, with simpler menus.
- [DXVK gplasync](https://gitlab.com/Ph42oN/dxvk-gplasync/-/releases). You need
  this. It makes the game stutter less. Take the newest zip on that page.
- [SteamVR](https://store.steampowered.com/app/250820/SteamVR/) and a headset that works with it. Quest headsets work too (Link,
  Air Link, Virtual Desktop or Steam Link).
- Windows 10 or 11, or Linux with Proton. See [On Linux](#on-linux-steam-proton).

Tested on: Dream Air and Bigscreen Beyond headsets, Index controllers, RTX 4090,
Windows 11 and CachyOS Linux. Tell us how it works on your setup!

## Installing

**Upgrading to 0.3.0?** Back up your custom `OBVR.ini` and `OBVR_Controls.ini`, install the entire archive and restore your settings and bindings. Even if you played a release candidate, replace **both `OBNG.dll` and `OBNG.ini`**. The included [OBNG 0.1.5](https://github.com/Naragorn/OBNG/releases/tag/v0.1.5) fixes issues with Mod Organizer 2 and a hang during fast travel.

1. **xOBSE:** copy `obse_1_2_416.dll`, `obse_editor_1_2.dll`,
   `obse_steam_loader.dll`, `obse_loader.exe` and its `Data` folder into your
   Oblivion folder.
2. **DXVK:** open the gplasync zip. From its `x32` folder, copy only `d3d9.dll`
   next to `Oblivion.exe`. Then make a text file named `dxvk.conf` in the same
   folder, with these two lines:

   ```
   dxvk.enableMemoryDefrag = False
   d3d9.cachedWriteOnlyBuffers = True
   ```

   <!--- The second line keeps the game's vertex buffers in system memory. Without it
   the engine's copy into them can run at PCIe speed and cost a millisecond a
   frame with people in view (measured 2026-10-23, docs/performance-spec.md). --->
3. **OBVR:** download `OBVR-<version>.zip` from
   [Releases](https://github.com/Naragorn/OBVR/releases). Install it with Mod Organizer 2 or unpack it into
   Oblivion's `Data` folder. [OBNG](https://github.com/Naragorn/OBNG) comes
   with it (it draws both eyes at once, which is faster), and so do my five
   fixes below (Sep2026LoadingCrashFix, Engine Crash Fixes, FoliageAA, WaterAA,
   Oblivion Frame Fixes). You don't need to install anything extra for them.
4. **MenuQue:** copy its `Data` folder into Oblivion's folder (or install it as a
   mod in MO2).
5. **Only for OBVR 0.2.1 and older:** copy the **32-bit** `openvr_api.dll` from
   `Steam\steamapps\common\SteamVR\bin\win32\` into `Data/OBSE/Plugins/`.
   Newer versions already have it.
6. **Turn off the Steam Overlay for Oblivion.** You must do this. In Steam,
   right-click **Oblivion > Properties > General** and turn the overlay off.
   If you start the game from your own shortcut inside Steam, turn it off
   there too (right-click the shortcut > Properties).
7. **Last step: run OBVR-doctor.** Double-click `OBVR-doctor.bat` in
   `Data/OBSE/Plugins/`. It checks everything above and says what to fix.
   When it says "All good", you're ready.

Now start SteamVR. Then start the game with **`obse_loader.exe`** in your
Oblivion folder, not with Steam's Play button.

**Tip:** in Steam, click **Games > Add a Non-Steam Game to My Library...** and
pick `obse_loader.exe`. Now you can start the game from SteamVR with your
headset on.

**Mod Organizer 2:** install the OBVR zip like any other mod. The doctor is
then in the mod's own `OBSE/Plugins` folder and finds your MO2 by itself. If it
doesn't, run it from PowerShell with your MO2 folder:
`.\OBVR-doctor.ps1 -Mo2 "C:\path\to\MO2"`.

### On Linux (Steam Proton)

Tested with Proton-CachyOS. Most steps are the same. These are different:

1. **xOBSE:** copy the same files. Then rename `OblivionLauncher.exe` to
   `OblivionLauncher.exe.vanilla`, and put a copy of `obse_loader.exe` there as
   `OblivionLauncher.exe`. (Proton-CachyOS does this for you.)
2. **DXVK:** don't copy `d3d9.dll`. Proton has its own. You still need the
   `dxvk.conf` file next to `Oblivion.exe`.
3. **OBVR and MenuQue:** same as above.
4. **Last step: run OBVR-doctor.** In a terminal, in your Oblivion folder:
   `python3 Data/OBSE/Plugins/obvr-doctor.py`. When it says "All good", you're ready.

Now start SteamVR, then press **Play** in Steam.

### Something doesn't work?

Run the doctor again (see the last install step). It changes nothing, it only
looks.

**No `OBVR.log` in your Oblivion folder after starting the game?** Then OBVR
did not load. The usual causes:

1. The game was started with Steam's Play button on Windows. Start it with
   `obse_loader.exe` instead.
2. xOBSE is missing or too old (you need 22.13 or newer).
3. `OBVR.dll` is not in `Data/OBSE/Plugins/` (with MO2: the OBVR mod is not
   turned on).

OBVR also checks itself at every start. If it finds a problem, a small window
in the main menu says what is wrong and how to fix it. The same lines start
with `Self-check:` in `OBVR.log`.

### Uninstalling

Delete these files:

- From the Oblivion folder: `dxvk.conf` (and `d3d9.dll`, if nothing else needs it).
- From `Data/OBSE/Plugins/`: `OBVR.dll`, `OBVR.ini`, `OBVR_Controls.ini`,
  `OBVR-LICENSE.txt`, `OBVR-crosshair.cache`, `openvr_api.dll`,
  `openvr_api-LICENSE.txt`, `miniz-LICENSE.txt`, `OBNG.dll`, `OBNG.ini`, `OBNG-LICENSE.txt`,
  `OBVR-doctor.bat`, `OBVR-doctor.ps1`, `obvr-doctor.py` and the `OBVR_Input`,
  `OBVR_Sounds` and `OBVR_Stage` folders.
- From `Data/Menus/Generic/`: `OBVR_Onboarding.xml`, `OBVR_Settings.xml`,
  `OBVR_Update.xml`, `OBVR_AdjustHands.xml`, `OBVR_Controls.xml` and
  `OBVR_SelfCheck.xml`.
- The folders `Data/Menus/Prefabs/OBVR/` and `Data/Textures/Menus/OBVR/`.

OBVR doesn't change your saves. To turn OBVR off quickly without deleting it, set
`[Camera] HookEnabled=0` in `OBVR.ini`.

## Settings

Press `Insert` in the game for the settings menu. All settings are also in
`OBVR.ini` (in `Data/OBSE/Plugins/`). Each one is explained in the file.
Changes work right away, you don't need to restart.

Some useful ones:

| Setting | What it does |
| --- | --- |
| `[Render] Stereo` | `dual` real 3D (default), `aer` lighter, `none` flat |
| `[Render] EyeSeparationScale` | more depth when above `1.0`. Stay below 1.5 |
| `[Render] Menus` | `world` menus float in front of you, `cinema` on a flat screen |
| `[Render] GrassDistance`, `GrassDensity` | how far grass reaches and how much grass there is. `0` keeps the game's own |
| `[Render] MonitorVsync` | `1` turns vsync on the monitor back on (Linux) |
| `[Render] WaterReflectionMapSize` | `2048` stops the edges of reflections on water from crawling when you turn your head. It costs some speed near water, so the default is `1024`. Needs a restart |
| `[Head] RecenterKey` | the recenter key. Default: `Delete` (`Entf`) |
| `[Head] HeadLook` | `1` your head turns the view. `0` the mouse or stick does |
| `[Head] RealHeight` | `1` you see the world from your real height. Turn it off when you sit |
| `[Look] *` | turning and comfort options |
| `[Hands] Enabled` | Full VR on or off |
| `[Hands] LeftHanded` | `1` for left-handed players |
| `[Hands] Dismemberment` | `1` strong killing blows can cut off body parts. `0` off |
| `[Hands] ContactHaptics` | `1` the controller buzzes when your blade or hand touches something. Off by default |
| `[Hands] HitHaptics` | `1` the controller buzzes when you hit something. On by default |
| `[Hands] BladeSticks` | `1` a stab can get stuck in a body until you pull the blade out |
| `[Hands] NeckBleeds` | `1` a cut in the neck keeps bleeding for a while |
| `[SelfCheck] ShowPanel` | `1` a window in the main menu when OBVR finds a setup problem. `0` only the log lines |
| `[Hands] Kick` | `1` a flick of the right stick up kicks. `0` the flick jumps, like B |
| `[Onboarding] GuideMusicFile` | the music of the start guide. OBVR ships Samuel Sheppard's King and Country remix at `Data/Music/OBVR/onboarding.mp3`; point this at your own mp3 to change it. Without the file a quiet track of the game plays |

## Found a bug?

Tell us on [Discord](https://discord.gg/8uZC5sxmSZ) or open an issue here on GitHub. Please send:

- **`OBVR.log` and `OBVR.log.prev`** from your Oblivion folder. We need them to fix
  things. They only show your install folder, nothing else personal. Older logs
  are in the `OBVR-logs` folder.
- **What the doctor says:** copy its lines (see the last install step).
- **If the game crashed:** install
  [Crash Logger Improved](https://www.nexusmods.com/oblivion/mods/54527) and send
  its log.
- What you did and what happened.
- Your headset, graphics card and your other mods. Other mods are the most
  common cause of problems.
- If the game froze: did the monitor still move? Did SteamVR still track?

## Compatibility

- [Oblivion Reloaded](https://www.nexusmods.com/oblivion/mods/52191), [ORC](https://www.nexusmods.com/oblivion/mods/51927)
  and [E3](https://www.nexusmods.com/oblivion/mods/51032) don't work with OBVR. Pick one.
- [Enhanced Camera](https://www.nexusmods.com/oblivion/mods/44337) doesn't work with OBVR. Remove `OBSE_EnhancedCamera.dll`
  to play in VR.
- [Trifle](https://www.nexusmods.com/oblivion/mods/44108) works, but set `EnableFirstPersonShadow=0` in
  `Data\OBSE\Plugins\Trifle.ini`. Otherwise you only see your hands in Full VR.
- [NorthernUI](https://www.nexusmods.com/oblivion/mods/48577) works (tested with 2.0.3).
- [Nehrim](https://www.nexusmods.com/nehrim): not tested yet.
- [Morroblivion](https://www.morroblivion.com/): a player runs it with OBVR. It starts and character creation
  works (reported 2026-12-11); we haven't tested more ourselves yet.
- [ENB](http://www.enbdev.com/mod_tesoblivion_v0500.htm): not tested.
- Most other mods should be fine. Tell us either way!

### Mods I recommend

- **My other plugins** (all but Oblivion Walkers come in the OBVR zip):
  - [Sep2026LoadingCrashFix](https://github.com/Naragorn/Sep2026LoadingCrashFix):
    fixes the crash before the loading screen since Windows update KB5124010.
  - [Engine Crash Fixes](https://github.com/Naragorn/EngineCrashFixes): fixes
    crashes in the game itself.
  - [FoliageAA](https://github.com/Naragorn/FoliageAA): stops tree leaves from
    shimmering in the distance.
  - [WaterAA](https://github.com/Naragorn/WaterAA): stops the reflections on
    distant water from flickering.
  - [Oblivion Frame Fixes](https://github.com/Naragorn/OblivionFrameFixes):
    smoother frames and fewer hitches.
  - [Oblivion Walkers](https://github.com/Naragorn/OblivionWalkers): a zombie
    apocalypse that works with OBVR.
- **A stable game:** follow
  [Oblivion For Modern PCs](https://www.nexusmods.com/oblivion/mods/54158), but
  skip the graphics parts (ORC, [ENBoost](http://www.enbdev.com/), DXVK and so on). OBVR has its own.
- **Overhauls:** [Maskar's Oblivion Overhaul (MOO)](https://www.nexusmods.com/oblivion/mods/42780)
  and [Ascension](https://www.nexusmods.com/oblivion/mods/50237). They work well
  together.
- **Also nice:** [My Voice Extender](https://www.nexusmods.com/oblivion/mods/29067).
- **For Full VR:**
  - [Put it in its Place](https://www.nexusmods.com/oblivion/mods/19847) with its
    [AI Voices Addon](https://www.nexusmods.com/oblivion/mods/52893). People react
    when you slap them, and grabbing their things is not stealing.
  - [Ragdolls for Oblivion](https://www.nexusmods.com/oblivion/mods/51844) (the
    main file is enough). Bodies are lighter to grab and hold. It replaces the
    skeletons, so it doesn't work with other skeleton mods.

## For modders and developers

- Start with the wiki: [`openwiki/quickstart.md`](openwiki/quickstart.md). It
  shows how the repo is laid out, the rules for changes, and which page answers
  which question.
- `HANDOFF.md` explains how OBVR works inside.
- `docs/` has the plans for every feature.
- `docs/vr-modding/` is a knowledge base for bringing flat games into VR.

**Building:** Oblivion is 32-bit, so build 32-bit with Visual Studio 2022 Build Tools:

```
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Release .
cmake --build build
```

**Tests** (also 32-bit):

```
cmake -B build-tests tests -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build-tests
ctest --test-dir build-tests --output-on-failure
```

On Linux the tests build with clang. See `docs/linux.md`.

The release zip is built with `tools/package-release.ps1` (Windows) or
`tools/package-release.py` (Linux). Both take OBNG from `../OBNG` (build it first) and
refuse to pack without it, unless you pass `-WithoutObng` / `--without-obng`.

Pull requests are welcome. Two rules: every game address needs two sources, and
fix the cause, not the symptom. Everything in the repo is in English.

## Supporting the work

OBVR is free and stays free. If you want to buy me a coffee:

- **Ko-fi:** https://ko-fi.com/somadb (the name is from another project of mine,
  but the money goes to me, the maker of OBVR).
- **Patreon:** https://www.patreon.com/naragorn

Patrons get new builds early and can vote on the next game to bring to VR.
Every build still comes out here later.

Crypto:

| Coin | Address |
| --- | --- |
| BTC | `bc1q78akvct56ctrgcz0ahzthm3sjayu96tl8fdhc4` |
| ETH (Ethereum network) | `0x94c3Ec9707a1ac383F40Bb55Bff63d37175AC666` |
| SOL | `5GYdnxLnKByKuptpHtqkcmCx8LTjaMm5BtkoFN4jvCEU` |

## License

**GNU General Public License v3** (`LICENSE`). Copyright (C) 2026 Naragorn.

In short: you can use, change and share it. If you share it, share the source
code too, under the same license. The license text is what counts.

`src/obse/PluginInterface.h` copies the layout of two structs from xOBSE's
`PluginAPI.h`, like every OBSE plugin does.

## Thanks to

- [xOBSE](https://github.com/llde/xOBSE) - the plugin loader.
- [OpenVR](https://github.com/ValveSoftware/openvr) - the VR runtime.
- [miniz](https://github.com/richgel999/miniz) - reads the game's archive and packs the loading sky.
- [DXVK](https://github.com/doitsujin/dxvk) - Direct3D 9 on Vulkan.
- [dxvk-gplasync](https://gitlab.com/Ph42oN/dxvk-gplasync) - the DXVK build OBVR is tested with.
- [NorthernUI](https://github.com/DavidJCobb/NorthernUI) and
  [TESReloaded](https://github.com/llde/TESReloaded) - for reverse-engineering help.
- [openRBRVR](https://github.com/Detegr/openRBRVR) - another 32-bit game brought into VR.
- [Oblivion in Lofi](https://www.youtube.com/watch?v=tbZFTAjeZpg) by Samuel Sheppard (original
  compositions by Jeremy Soule) - his King and Country remix is the start guide's music, shipped
  with his permission. Thank you, Samuel.
