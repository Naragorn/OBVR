# The hand-tracking beta on Discord - the texts

Written 2026-10-15 for the first closed beta of Full VR (standing with motion
controllers). The build is handed out in the Discord channel only; nothing on
GitHub or Nexus (docs/onboarding-spec.md section 5). Both texts are public
texts: simple, short, friendly.

## The Nexus comment

> **Full VR beta on Discord.** Standing with motion controllers (swords in
> your hand, blocking, grabbing, teleport) is in a closed beta. The beta build
> is handed out in our Discord channel only, not here yet - join if you want to
> test it, Index or Quest controllers: https://discord.com/channels/747967102895390741/1547539304786436228
> The download here stays the seated version.

## The Discord post

> **OBVR Full VR - beta 1** (OBVR-0.3.0-beta1.zip, attached)
>
> This is the first build of Full VR for testing: play Oblivion standing (or
> seated) with motion controllers. It is playable and has rough edges. Tested
> so far on one setup only (Valve Index controllers, Windows 11 and Linux with
> Proton), so your reports are the point of this. The log says "OBVR 0.3.0".
>
> **What is in it**
> - Draw your weapon by reaching to your hip (two-handers over the shoulder,
>   the bow with the other hand behind the shoulder).
> - Swings hit where the blade touches; a long, fast swing is a power attack.
>   The blade stops at walls and bodies, parries meet blade to blade.
> - Block with a raised shield or your blade - the angle and the reach count.
> - Grab, hold and throw things; grab people and drag them; shove, slap, lead
>   NPCs by the hand, insult them with your middle finger.
> - Teleport or walk with the stick, snap or smooth turning, crouch to sneak.
> - The HUD on your wrist, the menus on the other wrist with a laser, a hotkey
>   ring at your hand, your body with arms that follow your hands.
> - Enemy health bars over their heads, fighters that walk around you one at a
>   time, no stagger or knockdown thrown at your head.
>
> **Install**
> 1. Install the normal OBVR as the README says (xOBSE, DXVK gplasync,
>    MenuQue, Steam overlay off): https://github.com/Naragorn/OBVR#installing
> 2. Unzip the beta zip from this channel into Oblivion's `Data` folder. It
>    replaces `OBVR.dll`, `OBVR.ini` and the menu XML files. Keep a copy of
>    your old `OBVR.ini` if you tuned it. The new INI starts with Full VR on,
>    snap turning on (eased, with a vignette) and a short grab reach; all of
>    it is in the settings menu (Insert) and in the INI.
> 3. Start SteamVR, then the game with `obse_loader.exe`. The first start asks
>    which way you want to play: pick **Full VR**. A short guide follows:
>    stand straight, arms out like a T and pull both triggers (that sets
>    forward and fits the weapon spots to your height), your weapon hand, the
>    controls card, the comfort settings. Playing seated? "I'm seated" there
>    switches to gamepad, mouse and keyboard; Back takes you back. Once you stand in the game, adjust
>    your hands when it offers it (hold a grip, move the controller into the
>    hand, let go).
>
> **Controls**: the table in the README, section "Controls in Full VR" -
> https://github.com/Naragorn/OBVR#controls-in-full-vr - and in the game under
> Insert > Help > Show the controls. Quest: click the right stick's button for
> the hotkey ring, click again on a slot; hold it for the rest menu (there is
> no trackpad, and no journal key - use the Tab menus). Left-handed: `[Hands] LeftHanded=1`
> or the settings row.
>
> **Known rough edges** (you do not need to report these):
> - Quest controllers are untested by us. Index is what we play.
> - New game: the face editor shows as a flat picture, and the name is typed
>   on the keyboard.
> - The rings on an Index: hold the right trackpad for the hotkey ring, the
>   left trackpad for the spell ring, and let go on a slot. On other
>   controllers click the stick and click again on a slot. Setting a hotkey from the inventory with
>   the ring is fixed in this build but was not yet seen in a headset.
> - The yield gesture (both palms forward) is unreliable. The bow's block
>   flickers.
> - Rarely a hit still throws you down and the view flickers until you stand.
> - The wrists look pinched when you turn the controllers outwards, and for
>   the first seconds after a load.
> - Many settings (31 pages). The Comfort page after the first start has the
>   important ones.
>
> **Please report** in this channel, with:
> - `OBVR.log` and `OBVR.log.prev` from your Oblivion folder - without them we
>   can rarely fix anything.
> - Your headset and controllers, GPU, Windows or Linux/Proton.
> - What you did, what you saw, what you expected.
> - If the game crashed: install Cobb Crash Logger (Nexus) and attach its log;
>   OBVR has no crash handler of its own. If it froze: did the monitor still
>   move, did SteamVR still track?
>
> Please keep the build in this channel - it is not released yet.

## The Discord post for beta 5 (2026-10-19)

Packaged 2026-10-19 from eaf578c as dist/OBVR-0.3.0-beta5.zip (tools/package-release.py
--tag=-beta5); posted by Nadi 2026-10-19 evening after his headset round (the people's
performance "super", torches normal, the horse's two open bugs in controls-spec). Beta 4 was the last build in the channel
(2026-10-16). Everything below was measured in the harness; what was not yet seen in a
headset is said so in the specs, not here.

> **OBVR Full VR - beta 5** (OBVR-0.3.0-beta5.zip, attached)
>
> Beta 4 plus what came out of your reports since. Same install as before: unzip
> over `Data`, keep your tuned `OBVR.ini` if you have one. The log says
> "OBVR 0.3.0".
>
> **What changed**
> - People in view cost far less. Most of the frame time with NPCs around was
>   our own diagnostics reading the mesh data back every frame - that is gone.
>   The opening dungeon with the Blades and Jauffre's house now fit the frame on
>   our machine. If you still stutter around people, tell us where and at which
>   refresh rate.
> - Frames are paced to the headset's vsync: a quick frame no longer slips ahead
>   and drops the next one.
> - Left stick click: the spell ring at your left hand (your spellbook). Holding
>   the stick still runs. Right stick click: the hotkey ring, as before.
> - The tutorial cards in the opening dungeon say what to do with the
>   controllers, not with the keyboard.
> - Robes and suits that carry the hands in the body mesh (Black Hand Robe,
>   Shrouded Armor) no longer show a second pair of hands.
> - On a horse: no hover, and the jumps of the view are gone. Riding is still
>   rough: looking left or right while riding does not turn the view, and the
>   camera moves with the horse more than a headset likes. Known, being worked
>   on.
> - The water seam at the horizon when you turn your head is gone.
> - Stowing a weapon at your chest measures the drawn hand, not the controller,
>   so it works with any hand offset. The corpse and container panel no longer
>   flips when you look steeply down.
> - Settings: pitch rows for both hands and a stick-turn speed row; the controls
>   card names doors, chests and the stow ring.
> - The camera that starts circling you after idling stays off in VR.
> - Yield (both palms forward): the weapon hand's grip no longer blocks it; an
>   open palm counts.
> - A crash two seconds after the start with some mods (an actor read before its
>   base form was linked) is fixed.
>
> **Still rough**: wrists pinch when you turn the controllers outwards; smooth
> turn speed follows the mouse sensitivity; the yield still wants both palms
> squarely forward.
>
> **Reports** as before: `OBVR.log` and `OBVR.log.prev`, headset, controllers,
> GPU, Windows or Linux/Proton, what you did and saw. For stutter: set
> `[Performance] Enabled=1` and `StartAfterSeconds=60` in OBVR.ini, play the
> scene for a minute and a half, and attach the `OBVR-performance-1` folder from
> your Oblivion directory.

## The Discord post for beta 6 (2026-10-22)

Packaged 2026-10-22 from 070ca9a as dist/OBVR-0.3.0-beta6.zip (tools/package-release.py
--tag=-beta6), the water reflections off by default (Nadi: "releasen wir die neue beta mit wasser
reflexionen einfach aus erstmal"). Not posted; Nadi posts. Beta 5 was the last build in the channel
(2026-10-19). What Nadi accepted in the headset before packaging: the distant trees, the T-pose
measuring, the seated page, the arm stretch, the Index detection, the controls card, the horse, the
left-handed controls and sheaths, the rings on the fingers, the main menu on its quad. Harness only:
the hotkey fix and the water default (water-reflections-off.txt not run yet).

> **OBVR Full VR - beta 6** (OBVR-0.3.0-beta6.zip, attached)
>
> Same install as always: unzip over `Data`. If you keep your own `OBVR.ini`, set
> `WaterReflectionMode=1` under `[Render]` yourself - see the water line below.
>
> **What changed**
> - **Water reflections are off for now.** The water keeps its waves, colour and sun, but
>   mirrors nothing - the reflections kept resetting when you turn your head and we have not
>   nailed why yet. Want them back anyway? `WaterReflectionMode=2`.
> - **Distant trees stand still** when you turn your head. They used to turn with you.
> - **New start guide:** stand in a T-pose and pull both triggers. OBVR measures your height
>   and arm span and places the weapons, quiver and stow spot for your body. Playing seated?
>   There's a button for that.
> - **Valve Index controllers are detected.** Hold the right trackpad for the hotkey ring,
>   the left trackpad for the spell ring; the stick clicks stay free. Other controllers keep
>   the stick clicks as before.
> - **Controls card** redrawn in the game's parchment style, five pages, with Index drawings
>   when you have one.
> - **Setting a hotkey** in the inventory works again - the laser no longer slides off the
>   item when you move to the slot.
> - **Horse:** looking around while riding turns the view, and the camera bobs far less
>   with the horse. `Horse bob` in the settings if you want some of it back.
> - **Left-handed play** mirrors the body: weapon in the left hand, shield and spells in the
>   right, sheaths on the other side.
> - **No more forced first person.** Chairs, falls, paralysis and the vampire feed go through
>   the game's own camera switches, so the view no longer flickers when you get up.
> - **Rings** stay on your fingers instead of sticking out of the body's hand.
> - **Main menu** sits on its own panel, so the laser still hits the buttons after you step
>   around.
> - `HeadLook=0` under `[Head]` lets the stick steer the view with a fixed picture, if your
>   stomach prefers that.
> - "Smooth turning" is now "Ease the turn" and only shows in seated VR, where it does
>   something.
>
> **Still rough**: an old save made in third person loads in third person (known, fix coming);
> the spell ring shows your whole spellbook, no favourites yet; wrists pinch when you turn
> the controllers outwards.
>
> **Reports** as before: `OBVR.log` and `OBVR.log.prev`, headset, controllers, GPU,
> Windows or Linux/Proton, what you did and saw.

## The Discord post for beta 7 (2026-10-30)

Written 2026-10-29 from the commits since beta 6 (070ca9a..88ad755, 247 commits), brought up
to 127bf81 (264 commits) on 2026-10-30. Packaged 2026-10-30 from a229a30 as
dist/OBVR-0.3.0-beta7.zip (9,160,750 bytes, 39 files; `python3 tools/package-release.py
--tag=-beta7`; OBVR.dll SHA-256 2b03c21e7422e70a, the clang-cl build on Linux, 194 unit tests
green, deployed to both game folders). The archive carries the loading stage's two dome
meshes: `.gitignore`'s `*.obj` had kept them out of the repository, so without a229a30 the
zip (and every Linux harness run so far) had the atlas and the material but no dome. The zip
is 9.2 MB, three times beta 6's, the two 4K atlases; whether it fits the channel's upload limit
is Nadi's to see at posting. Not posted yet - Nadi posts.
Beta 6 was the last build in the channel (2026-10-22): dist/OBVR-0.3.0-beta6.zip was
written 2026-10-22 14:57:08, two seconds after 070ca9a, and ea34dcd names 070ca9a as its source.
The version stays 0.3.0 (CMakeLists.txt), so the log still says "OBVR 0.3.0". The frame pacing
line is the one set on 2026-10-26 (a2d192f, confirmed on Nadi's Pimax Dream Air: half rate on
2.5 % of the frames instead of 90 %; the Gold Road A/B of performance-spec section 8 found no
regression between beta 5 and beta 6, so a tester's random drops over Virtual Desktop are this
hold or the GPU's budget - his log says which, hence the ask in the line). Accepted in
Nadi's headset since beta 6: the pacing, the inventory figure no longer blown up, the torch's
second fireball gone, the wheel under a container no longer switching to third person, the
torch flame moving, the lean, the upper body no longer turning to NPCs. Everything else below passed the harness only; the "Please try" list names
the newest of those.

The post is about 7,000 characters; Discord takes 2,000 a message (4,000 with Nitro), so it
goes out in parts: split at New, Changed and Fixed (two parts are enough with Nitro).

> **OBVR Full VR - beta 7** (OBVR-0.3.0-beta7.zip, attached)
>
> Same install as always: unzip over `Data`. Your own `OBVR.ini` keeps working - new settings
> take their defaults when they are missing. Two small extras from the README: add
> `d3d9.cachedWriteOnlyBuffers = True` to your `dxvk.conf` (saves time with people in view),
> and if you use Trifle, set `EnableFirstPersonShadow=0` in `Trifle.ini`, or your body shows
> only the hands.
>
> **New**
> - **Frame pacing fixed for headsets whose runtime hands out the poses early** (Virtual
>   Desktop, Pimax). OBVR used to hold every finished frame until the vsync it had worked
>   out from that, and on those headsets that pushed every frame late: half the frame rate,
>   random drops when you look around. If you had that before, tell me whether beta 7
>   changed it - and attach your `OBVR.log` if it didn't.
> - **Four holster places, as in Blade & Sorcery.** Both hips take a one-hander, the torch or
>   a shield; behind both shoulders a two-hander, a staff, the bow or a shield. The weapon
>   hand reaches for weapons and arrows, the other hand for the bow, the shield and the
>   torch. A small sign low in your view says what a place keeps.
> - **Pick up any weapon by its grip** - from the floor or a table: it is equipped and
>   drawn. Out of reach? Close your grip and it flies to your hand.
> - **Let go of your weapon:** open the hand at a holster to put it away, at your chest to
>   unequip it, anywhere else to drop it. Swing and let go to throw it - it spins with your
>   flick. A one-hander can go from one hand to the other and back.
> - **Torches:** take one from the world with the other hand (it lights up), drop it and it
>   keeps burning, keep it at a holster place, parry with it. A torch blow staggers; it
>   knocks down only with a power swing.
> - **Eat and drink at your mouth:** let go of food or a potion at your mouth. Poisons are
>   not drunk.
> - **Grab from the inventory:** close your hand on an item in the inventory. A weapon goes
>   to the weapon hand, a shield, torch or bow to the other; anything else is held in your
>   hand.
> - **Run by swinging your arms** while you walk with the stick. Off by default - the start
>   guide asks you on its new "How do you run?" page.
> - **Spells leave from the casting hand**, aimed along its laser. The crosshair only shows
>   while you aim (bow drawn, target spell raised) and sits at the distance of what you aim
>   at.
> - **Sneaking without a crosshair:** a ring at the edge of the view shows how hidden you
>   are - black while unseen, turning white as you are seen. Rather the game's eye above the view? Comfort page, or
>   `[Hands] SneakIndicator=eye`.
> - **Your body leans:** bend forward or to the side and the trunk bends at the hips, while
>   the feet stay where you stand. `[Body] IKLean=0` turns it off.
> - Your body stays with your hands in the inventory, containers, the map and books.
> - Soft push: on a body with BBB bones, your palms press the chest in a little.
>   `[Body] SoftPush=0` turns it off.
> - Your weapon strikes train your weapon skill, like the game's own attacks.
> - Leave someone out of the fighters' ring or the attack tempo by name or race:
>   `[Hands] CombatRingExceptions` and `AttackTempoExceptions` (for example `Zombie,Walker`).
> - `[Render] MonitorMenusOnly=1`: the monitor shows only the menus, no game picture.
> - The last 30 logs are kept: each start copies the previous `OBVR.log` into `OBVR-logs`,
>   named by date and time - a report can attach the log of the run that went wrong.
>
> **Changed**
> - **A hit lands the moment the blade or fist touches**, as in Blade & Sorcery. Hit at
>   4.5 m/s or faster and it is a power attack. Small twitches no longer count as swings.
> - **The blade slides off people** instead of sticking to them. People's bodies, your
>   blade (mace and axe heads too) and your hands now have shapes fitted to what they are,
>   so steel and hands rest on armour instead of hovering near it.
> - **A two-hander in one hand** costs 40 % more to attack, block, swing, parry, shove and
>   grab, and held up over your hip it drains fatigue. The other hand takes the handle with a
>   normal grip now, no hard squeeze needed.
> - Your blade blocks a creature's blow when it is in the way - zombies and creatures were
>   hardly blockable.
> - Fighters waiting their turn in the ring no longer swing from afar.
> - Enemy health bars show only while a fighter is hurt and in sight, fade after 4 s, and
>   sit at the fighter's own height (a rat's bar is no longer 2 m up).
> - The rubbing buzz comes only while a blade or hand slides along something, stronger the
>   faster - no more pulsing while you just rest against someone.
> - Start guide: it asks first how you play - **Full VR** (standing, motion controllers) or
>   **Vanilla VR** (gamepad or mouse and keyboard, the headset to look around) - and says what
>   each means. No Skip buttons any more.
> - Messages and subtitles glide after your head instead of jumping back ("Text follow time"
>   in the settings).
> - Loading screens: you stand under OBVR's own dome while the game loads - parchment at the
>   start, stars once you are in the world - instead of a frozen picture with your hands in it
>   or SteamVR's grid. The game's fades darken the whole view instead of a panel.
> - Ultimate Leveling's XP bar sits at your hand with the other bars; active effects at the
>   left hand.
> - Grass grows all around you - no more popping when you turn your head.
> - Crouching for real no longer drops the view twice; sneaking with the stick crouches the
>   body as before.
> - Throws take the hand's fastest moment, and an item's name shows as soon as its ring does.
> - Smoother and lighter: a precise frame clock, a faster vertex copy, crowds cheaper,
>   menus that open without a hitch, no stutter after saving a setting, and the physics
>   step taken from your headset's real refresh rate.
>
> **Fixed**
> - An old save made in third person loads in first person.
> - The race menu shows your face from the front.
> - The inventory figure shows whole, legs too, and no longer blows up.
> - Quest controllers: clicking a save in the Load menu works.
> - Hotkey ring pages are kept with your save (they were lost on every load). The ring has
>   as many pages as you use, plus one empty.
> - The mouse wheel under a container menu no longer switches to third person.
> - Your hand no longer sticks to someone after you walk away.
> - Riding up or down a slope no longer pulls the view out of the saddle.
> - The held torch's flame moves again, and the second fireball in the middle of the view
>   is gone.
> - Drawing the bowstring no longer hides part of your arm near the face.
> - Cuirasses with unusual parts (Vanilla Gear Redux, BreakArmor) no longer hang in front of
>   your eyes, and the cuirass and torso no longer vanish when you look down after stepping
>   around the room.
> - Back in first person after a knockdown or an Oblivion Combat Extender scene that began
>   in first person.
> - Your upper body no longer turns towards people standing near you.
> - The first start's T-pose no longer leaves your body floating above the ground.
> - A crash at some save loads (something OBVR remembered from before the load was read
>   after it).
>
> **Please try** (new, not seen in a headset yet):
> - Soft push on a BBB body.
> - An empty holster place shows no sign, unless it would take what your hand carries.
> - Pull a weapon to your hand, then holster or stow it (a crash there was fixed just before
>   this build).
> - Step around the room and look down: your body should stay.
> - The four holster places, grabbing from the inventory, and handing a sword to the other
>   hand.
> - The loading dome and the new start guide.
>
> **Reports** as before: `OBVR.log` and `OBVR.log.prev` (or the one from `OBVR-logs`), headset, controllers, GPU,
> Windows or Linux/Proton, what you did and saw.

## The Discord post for beta 8 (2026-11-01)

Written 2026-11-01 from the commits since beta 7 (a229a30..2f2d426, 54 commits) and the
release review of the same day (docs/release-hardening.md). Packaged 2026-11-01 from 2f2d426
(the packaging script brought up to package-release.py in 513810f, its zip written with forward slashes in the commit that adds this text - Compress-Archive had named every entry with backslashes) as dist/OBVR-0.3.0-beta8.zip
(4,535,053 bytes, 36 files; `tools\package-release.ps1 -Tag -beta8` on Windows; OBVR.dll
SHA-256 1abc25e20b1d1eb8, the MSVC build - statically linked, importing only KERNEL32, USER32
and WINMM as the clang-cl build does; 219 unit tests green). The DLL in the zip is the one the
harness runs of 2026-11-01 10:15 ran. The zip is half beta 7's size: one dome model is named
now, not two. Not posted - Nadi posts. Feature freeze from this build on: nothing new turns on
by default before a headset has seen it; this beta is where the features since beta 7 get that look.

**Repacked 2026-11-01 20:32 from bea5429** (Nadi: "pack jetzt neu beta 8, releasen wir wenn ich das sage"). The first zip had to go because of a bug Nadi found in the headset that afternoon: the visible body vanished while the stick walked. The cause was the player's Move wrapper declared to return a float; the x87 stack leaked and the frame's maths turned to NaN, and 3b1eee0 fixes it.
- **What the new zip adds:**
  - That body fix.
  - The half-sword right hand as Nadi held it: the blade on either side of the left hand, drawn there on the way and to the handle (0b6ae29).
  - The CameraHook refactor of steps 2.10 to 2.18d, behaviour kept; every step ran its harness regressions.
- **Package:** dist/OBVR-0.3.0-beta8.zip, 4,557,756 bytes, 36 files. OBVR.dll SHA-256 b52dd670f450a765, built 20:26. 220 unit tests green.
- **The old zip** is kept outside the repo as the job's OBVR-0.3.0-beta8.old-2f2d426.zip.
- **Not seen:**
  - This exact DLL has not been run in the harness. The harness runs of the evening used the 2.18d build (13970067), which differs only by two dead globals.
  - The headset has seen none of the features yet.
- **Posting:** still not posted. Nadi says when.
- **The post below:** add "Your body no longer disappears while you walk with the stick" only if testers saw beta 7's body vanish. The bug came after beta 7 (8b53cbc, 2026-10-31), so beta 7 never had it, and the post needs no line for it.

**Repacked again 2026-11-02 09:28 from 20a475c** (Nadi: "pack beta 8 neu wenn fertig"), after his headset round of 2026-11-01 evening.
- **What changed:**
  - Half-swording swishes and grunts as any swing.
  - The hilt knocks down only from 7 m/s (HalfSwordHardSpeed).
  - A kick or any other blunt blow no longer takes a head.
  - The kick's foot follows the look (KickLookShare).
- **Package:** dist/OBVR-0.3.0-beta8.zip, 4,558,158 bytes, 36 files. OBVR.dll SHA-256 3e56bafffbd780b9, the DLL the harness ran on 2026-11-01 from 21:08: kick-look-up, half-sword-right-hand and dismember-killing-blow PASS. half-sword-hilt-hard showed the swish and the 7.4 m/s knockdown; its rerun with the corrected reject was not made, Nadi stopped it. 220 unit tests green.
- **Posting:** still not posted. Nadi says when.
- **The post below** gains one line under "New": "Half-swording swishes like any swing; the hilt fells only a hard blow. Kicks no longer behead, and the foot kicks higher when you look up."

**Repacked a third time 2026-11-02 15:21 from e44646d** (Nadi: "ja und ja" - the kick keeps its rule, pack beta 8 anew).
- **What changed:**
  - Essential people keep their head and hands. They read dead while knocked out, and the essential flag was never read for a cut.
  - One speed for every blunt blow: a stagger from 3 m/s, a knockdown from 6 m/s (`[Hands] StaggerSpeed`, `KnockdownSpeed`). This covers the hand, the fist, the torch, the shield, the pommel, the hilt and thrown things. The per-way speed keys are gone.
  - `VanillaKnockdown` is off by default, as in Blade & Sorcery: every blow from 6 m/s knocks down. The kick still staggers standing and knocks down running or jumping.
- **Package:** dist/OBVR-0.3.0-beta8.zip, 4,559,542 bytes, 36 files. OBVR.dll SHA-256 d1c1d5adeecad35c, the same DLL as in Plugins. It was built from 6edd6e2; nothing under src/ has changed since.
- **Tests:** 221 unit tests green. Harness PASS for dismember-essential, dismember-blade-corpse, pommel-strike-vanilla, pommel-strike, shield-bash, half-sword-hilt-hard, torch-blow, kick-hit, grapple and grapple-ragdoll, plus offhand-punch, left-punch, arrow-stab and yield (the other session). Those scenarios ran with their old speeds pinned, so the new defaults 3/6 have not been seen in the game.
- **Posting:** still not posted. Nadi says when.
- **The post below** gains one line under "New": "One speed for every blunt blow - 3 m/s staggers, 6 m/s knocks down, whatever you hit with. Essential NPCs keep their heads."

**Repacked a fourth time 2026-11-02 17:12 from 2de7475** (Nadi: "Wasser fix neu packen in die beta").
- **What changed:** the water's reflection no longer jumps under a turning head. It was never the reflection map: the room-scale body walked after the head in bursts (every fifth frame), and each burst moved the reflection's camera. Now the body follows once the head leads by two units and then every frame until caught up (`[Hands] RoomScaleStart=2`, 8323bee); a sway stays a camera offset. Measured by harness (water-turn-jitter) with the far shore's reflection steady through the turn. Plus the refactor steps 2.18d-h, which move code without changing it (every step harness-checked).
- **Package:** dist/OBVR-0.3.0-beta8.zip, 4,562,242 bytes, 36 files. OBVR.dll SHA-256 9a0af1d622dd51a1, the same DLL as in Plugins with its map. Built from a clean tree at 2de7475.
- **Tests:** 221 unit tests green. Harness PASS today for water-turn-jitter (the other session), holster, main-menu-laser, pick-hold, activate-takes, reach-walk-wheel, torch-drop-pickup, settings-sections, load-menu-map, inventory-pointed-item, dismember-essential, swing-fatigue, swing-lengths, hit-blur-on, half-sword-right-hand, half-sword-hilt-hard, offhand-punch, left-punch, arrow-stab, yield. Nadi had 9023041C (the same content without 2.18g-h) in the headset before this pack.
- **Posting:** still not posted. Nadi says when.
- **The post below** gains one line under "New": the water's reflection under a turning head.

**Repacked a fifth time 2026-11-03 21:12 from 6d61e74** (Nadi: "alles vorbereiten für beta 8, beta 8 neu packen"), after his headset round of 2026-11-03.
- **What changed** (2de7475..6d61e74):
  - The kick: the foot in view when looking level, aimed at the part of someone the look meets (`KickAimUnits` 110), a look down brings the foot where the eyes look, the knee bends in the body's plane (b444505, c1ecd3d, 01ba348, ce4634e).
  - The left stick less sensitive (`AnalogCurve 2`, 5473d88).
  - The elbow swings with the hand's roll past a quarter turn, so the wrist pinches less (`[Body] IKElbowSwing`, default on; 57290d3, fff648d).
  - Every VR strike a proper hit with its own skill (shield bash Block, pommel and hilt Blunt, torch, punches, slaps, throws); a shove is no crime; a cut head or hand trains extra (e786173).
  - The yield: an open hand's palm must face the front too (51234e0).
  - The severed head's wound cap faces out of the head (a51eaf9).
  - The torch strikes and blocks with nothing readied (4b2be37).
  - Seated: `[Look] HeadTurnsViewOnly`, default off - the headset turns the view only, the mouse aims (5a2cb62).
  - Pose recording: Help / Save the last minute writes the last 60 s of head and hands as a replayable script (52011a4).
- **Seen in the headset (Nadi, 2026-11-03, Windows):** the kick, the cut, the water and its reflections, the torch with nothing readied; the grass with FoliageAA's supersampling (a plugin of its own, not in this zip).
- **Not seen in a headset:** the elbow's swing (default on - against the feature freeze, kept on because Nadi's round with it raised nothing), the stick's curve, the strike skills, the yield's palm rule, the seated option, the pose recording. Linux build and deploy of this state not done (Windows session).
- **Package:** dist/OBVR-0.3.0-beta8.zip, 4,589,505 bytes, 36 files, no backslash in any entry. OBVR.dll SHA-256 d82e8fdcdd6e3809, the same DLL as in Plugins and in the zip, built 20:53 from 4b2be37's sources (nothing under src/ changed since). 224 unit tests green.
- **Tests:** Harness PASS on this DLL: torch-block-sheathed, torch-blow-sheathed, torch-blow, torch-block, strike-skills-hands, torch-parry. The other changes' harness runs (kick-aim, kick-hit, kick-look-up, kick, yield, head-turns-view-only, headlook-on/off, dismember-corpse, -killing-blow, -hand, strike-skills, body-wrist-outward, analog-walk, pose-record, pose-replay) passed on the builds of their own commits.
- **Posting:** still not posted. Nadi says when.
- **The post below** gains the lines on the kick, the skills, the torch, the seated option and the recording.

The post is about 3,000 characters: two parts without Nitro, split at "Please try".

> **OBVR Full VR - beta 8** (OBVR-0.3.0-beta8.zip, attached)
>
> Same install as always: unzip over `Data`. Your own `OBVR.ini` keeps working - new settings
> take their defaults when they are missing.
>
> **Safer**
> - **Closing SteamVR no longer kills the game.** Quitting from SteamVR's dashboard, or
>   closing SteamVR while you play, now ends Oblivion the way its own Quit does instead of
>   SteamVR killing it a few seconds later. Unsaved progress is still lost - save first.
> - **Crashes leave a trace.** If the game crashes, the last lines of `OBVR.log` now say
>   where (starting with `CRASH:`). Please always send that log with a crash.
> - **Loading a save** no longer draws the second eye while the world is being replaced -
>   one suspect of a crash when loading from inside a dungeon.
> - **Handing a weapon to the other hand is off for now** - it could crash the game. If you
>   want to try it anyway: `[Hands] HandoverReachMetres=0.12`.
>
> **New**
> - **Walk with the stick like Blade & Sorcery:** push a little to walk, all the way to run;
>   stick pressed in (or swing your arms) to sprint.
> - **Room-scale body:** step around your room and your body follows; lean over a wall and
>   it stays a lean. Water no longer flickers when you turn your head - the body used to
>   follow in jumps, and the reflection jumped with it.
> - **Kick** with the right B. The kick goes where you look - at a head, a chest or the
>   legs. The pause menu is now the left B held (a ring fills).
> - **Shield bash, pommel strike, torch block:** drive your shield or your weapon's pommel
>   into someone, or raise a torch to block like a shield. The torch hits and blocks even
>   with your weapon put away.
> - **Every hit trains a skill:** shield bash trains Block, pommel and hilt Blunt, punches
>   and slaps Hand to Hand. Shoving someone is no longer a crime. Cutting off a head or a
>   hand gives extra skill.
> - **Seated play:** new option "Headset turns the view only" under Looking - the mouse aims,
>   the headset just looks around.
> - **Bug reports made easy:** Help / "Save the last minute" saves your last 60 seconds of
>   head and hand movement. Send that file with your log and I can replay what you did.
> - **Half-swording:** hold a two-handed sword by its blade with the other hand.
> - **Dismemberment:** the killing blow through the neck cuts the head off, and a blade swept
>   through a dead body's neck or wrist cuts too - with blood and wound caps, and it stays
>   cut after a save and load.
>
> **Please try** (all of it new to a headset):
> - Close SteamVR while the game runs - the game should end on its own within seconds.
> - Load a save from inside a dungeon, a few times.
> - Walk, run and sprint with the stick; step around your room; kick.
> - Shield bash, pommel strike, a torch block, half-swording, a cut.
> - Turn your palms up and out - do the wrists still look right?
> - From beta 7, still waiting for a headset: pull a weapon to your hand and then holster
>   it; drop a torch, take another and holster it; the loading dome; the start guide.
>
> **Reports** as before: `OBVR.log` and `OBVR.log.prev` (or the one from `OBVR-logs`),
> headset, controllers, GPU, Windows or Linux/Proton, what you did and saw.

## The Discord post for beta 9 (draft 2026-11-16)

Written from the commits 6d61e74..d17edf5 (beta 8's source to the day's HEAD).
**Packed 2026-11-16 23:26 from ce777e9** (Nadi: "pack it, linux 8000, arme flackern noch + usw das
beheben wir in der nexten beta"): dist/OBVR-0.3.0-beta9.zip, 12,898,030 bytes, 73 files, no
backslash in any entry, zip SHA-256 4060e9a1a3359d3f. OBVR.dll SHA-256 e4c8a9dcbdc44cd8, the same
DLL in Plugins on Windows (deployed with the 8192 dome's files); OBNG.dll e9ecf43bd664e1dc (OBNG
3707a23's player INI). The loading dome is 8192 under Linux, 12288 on Windows (ce777e9). Unit tests
284/284 on Windows. Not deployed on Linux (Windows session). Not posted: Nadi posts. Without
Nadi's headset round on this exact DLL - the open bugs below go to the next beta.
- **New in the archive:** OBNG (single pass is the default; the players' OBNG.ini carries Nadi's
  play set of 2026-11-16, OBNG 3707a23) and four plugins of their own, pinned in
  tools/release-companions.json: FoliageAA 1.0 at 2 passes for leaves and grass, WaterAA as
  Nadi plays it (no GitHub release yet; the DLL from its build), Oblivion Frame Fixes 1.0 and
  Sep2026LoadingCrashFix 0.2.0. Walkers stays separate.
- **Seen in the headset:** the intro film on the cinema screen, the stow page of the guide, the
  comfort page, the eyes in the body during the game's own animations ("fast perfekt"), the
  male hands after the race menu. Everything else in the post below is harness or unit tests
  only, or a fix of something seen in the headset that was not seen again.
- **Open from Nadi's headset run of 2026-11-16, not announced as fixed:** arms flicker on
  equip or pick-up; a weapon picked up from the ground sometimes lands in the hand instead of
  being equipped; throwing an equipped weapon does not always throw; no swing sound on an arrow
  stab.
- The version stays 0.3.0 (CMakeLists.txt). Three parts without Nitro, split at "Combat" and
  at "Please try".

> **OBVR Full VR - beta 9** (OBVR-0.3.0-beta9.zip, attached)
>
> Same install as always: unzip over `Data`. Your own `OBVR.ini` keeps working - new
> settings take their defaults when they are missing.
>
> **Faster and in the box**
> - **One pass for both eyes.** The world is now drawn once for both eyes instead of twice -
>   about 2 ms a frame back. It comes with OBNG, which is in the zip.
> - **Four helpers in the zip:** FoliageAA (leaves and grass stop shimmering), WaterAA (calm
>   reflections on far water), Oblivion Frame Fixes (smoother frame pacing) and the Loading
>   Crash Fix (the crash right after the main menu on Windows 11 with update KB5124010).
> - Fewer stutters with many people around, and a stutter every few frames on Windows is gone.
>
> **Start and menus**
> - **VR Options** and **VR Guide** now live in the game's Options menu (main menu and pause;
>   under LINK's "Mods" if you use LINK). Insert still opens the settings, Delete recenters.
> - The start guide got a welcome page, a dark dome, its own music and a comfort page (walk
>   direction, teleport fade or glide, no knockdown). It no longer starts every time once
>   you finished it.
> - Little hints over your hand the first few times: shield bash, kick, parry, throw, draw,
>   stow, eat and drink, doors, yield, potion belt. "Show hints again" under Start & help.
> - The intro film plays on the cinema screen.
> - Settings sorted by topic, plainer words, they reopen where you left them.
> - Laser grabs slider knobs - LINK's sliders work now.
> - Install check: run `OBVR-doctor.bat` (Windows) or `obvr-doctor.py` (Linux) if something is off.
>
> **Controls**
> - **Right B jumps again.** Kick is now a flick up on the right stick. Left B held is the pause
>   menu, its ring shows after a moment.
> - **Quick save:** hold A+B on the left hand.
> - Every button can be rebound in `OBVR_Controls.ini`.
> - **Lockpicking by hand:** point at a tumbler, nudge with the stick, set it with the trigger or A.
> - **Doors:** grab the handle and pull or push.
>
> **Combat**
> - **Blades go in:** cuts and blood where you hit, stabs stick - push deeper or pull out
>   (switch "Stabs stick" under Combat). Slashes slide off along the body.
> - **More dismemberment:** forearm, whole arm, lower leg and feet, with skin; heads keep
>   their face.
> - Thrown weapons and torches hit people. Harder hits knock down harder.
> - **Two hands on a handle** like Alyx: the other hand snaps to the grip.
> - Half-sword: which end hurts depends on how you hold it; choke up on maces, axes, hammers.
> - **Potion belt:** potions sit at your weapon places. Grab a sheathed weapon right at its
>   hilt on your body; the places show faintly when you hold something near.
> - **Yield is easier:** palms angled or facing each other count, a shield or torch in the
>   other hand too - wave instead of rocking.
> - Fixed: swings passing through people at low frame rates, a two-hander that would not hit
>   until you swapped weapons, arrows flying beside the line with your head tilted, a crash
>   when cutting a hand off a wounded body.
>
> **View and body**
> - The view matches your real height.
> - Sitting, falling and getting on a horse: your eyes stay in your body's head, with a soft
>   vignette.
> - On a horse on slopes your view stays upright. Your body no longer slides along walls.
> - Male characters' hands no longer vanish in first person.
> - Scenes with black bars (the new game's start) no longer go black.
> - Grass distance and density are settings now.
>
> **Turned off:** the blade slicing out of people when angled, and the buzz on touch, scrape
> and parry (the buzz on a landed blow stays).
>
> **Known, fixed in the next beta:** the arms can flicker when you draw or pick up a weapon; a
> weapon picked up from the ground sometimes lands in your hand instead of being readied;
> throwing a readied weapon does not always throw; no swing sound when you stab with an arrow.
>
> **Please try** (almost all of it new to a headset):
> - The Options menu's VR Options and VR Guide, the start guide and its hints.
> - Jump, kick on the stick, quick save, the pause ring.
> - Lockpicking by hand, a door by its handle.
> - Stab and pull out, cut a limb, throw a weapon, two hands on a handle, the potion belt.
> - Yield to a guard with your hands up.
> - Sit, fall and ride up a slope - does the view feel right?
> - Big towns and crowds: smoother than beta 8?
>
> **Reports** as before: `OBVR.log` and `OBVR.log.prev` (or the one from `OBVR-logs`),
> headset, controllers, GPU, Windows or Linux/Proton, what you did and saw. Help / "Save the
> last minute" saves your last 60 seconds - send that file too.

## The Discord post for beta 10 (draft 2026-11-29)

Written from the commits ce777e9..78c7aa9 (beta 9's source to the day's head of
test3-1128-win; 258 commits without the merges).
**Packed 2026-11-29 19:30 from test3-1128-win 78c7aa9** (Nadi: "pack mal lieber die neue beta
plus texte ... obvr mit obng wateraa foliageaa frame fixes crash oder engine fixes alles in eine
zip"): dist/OBVR-0.3.0-beta10.zip in the worktree D:\Modding\OBVR-wt-test-win, 13,198,594 bytes,
73 files, no backslash in any entry, zip SHA-256 ece5b267a8d7c1cc. Every DLL in it is the file
in Nadi's Plugins folder on Windows, compared by SHA-256: OBVR.dll 2e305c3882e37f89, OBNG.dll
9168b201074f2ebc, FoliageAA c6b0b8a2, WaterAA c81e0e3f, Oblivion Frame Fixes 408f84f9,
Sep2026LoadingCrashFix e3581a50, openvr_api ab696e4f. Unit tests 368 of 370 on Windows (the two
Python tests without numpy fail as always). Not deployed on Linux (Windows session). Not posted:
Nadi posts.
- **Packed again 2026-11-29 21:06 from fd8f274** after a crash in the first zip's DLL (2e305c38):
  a held weapon taken and readied crashed the row under held things (hud-on-hands-spec 14.x).
  The zip is now 13,198,765 bytes, SHA-256 806aecac1a3dfefd, OBVR.dll dafed7ec1df72a8e (again the
  file in Nadi's Plugins folder); everything else in it is unchanged. Unit tests 368 of 370.
  The first zip was never handed out.
- **Packed a third time 2026-11-29 21:50 from bafb602**, after Nadi's headset run of the second
  zip's DLL: "der crash fix ging! hab getestet. obng genau so wie ichs hatte. und auch
  lateposewait". So OBNG stays as packed (his DLL and his INI, Lighting30Kinds=1 with it), and
  LatePoseWait is 1 by default now, in the code and in the shipped OBVR.ini. The zip is 13,198,752
  bytes, SHA-256 a17db075830310aa, OBVR.dll 138cd77620be5428 (the file in his Plugins folder). The two
  points "Nadi's call" below are decided by this. Seen in that run and noted for later: a few
  blue patches behind the prison's bars (next-up.md).
- **The "Smoother" section (added 2026-11-29 at Nadi's question how to mention OBNG's gains):**
  what it rests on. OBNG's routes since beta 9's build (OBNG 3707a23 to 155501cd, 105 commits),
  on in the shipped INI: FileFindCache, LooseFileList, ArchiveLooseCheck, PoolPageRelease,
  TextureLockSkip, BodyTexturePreload and -Premake, AnimationPauseBatch, -LazyAppend and
  -NameArena, MusicAsync, QuestTargetDefer, TaskEndBudget, SoundFileCache, PoolScan,
  FaceGenLoadOutside - each measured or verified in OBNG's own rides on Linux (its commit
  messages). [M, Nadi's Windows headset run of 2026-11-26, 90 Hz, LatePoseWait=1] 292 frames at
  half rate in 8 episodes, against 2575 in 20 on 2026-11-23 and 6868 in 81 on 2026-11-22. [M,
  OBNG f5f8c81, stand-in Dream Air on Linux, as played] the Gold Road misses at most 0.35 % of
  the beats; the Market District 0.6 - 1.5 % standing and 6 - 10 % while the head turns. No
  number in the post: the runs differ in place and day, and "90 Hz on the road, a town still
  dips" is what they carry. The switch named for the blue patches (OcclusionCull=0) is where
  to look first, not a measured cause.
- **Not from main.** main is 4806b0b; everything since the evening of 2026-11-28 is on
  test3-1128-win only (four cloud branches whose commits carry attribution lines, and every
  branch merged after them). The beta's source is that branch's head.
- **OBNG as played, not OBNG's head.** The packer wants OBNG's build-plugin/OBNG.dll, which is
  build de14f6e2 of 2026-11-27 (ab2e5338) - newer than what runs in Nadi's Windows game and
  with routes built since that he has not played. Packed instead through --obng-dir from a
  staging folder: artifacts/builds/155501cd/OBNG.dll (9168b201, the DLL in his game since
  2026-11-26, the one of the "flawless at 90 Hz" runs) and his game's own OBNG.ini with
  VoiceDecodeTestMissing=0, as beta 9 did with his play set. That INI is kept beside the zip as
  OBVR-0.3.0-beta10.obng.ini. It differs from OBNG's plugin/OBNG-player.ini of 2026-11-16 in 37
  keys: sixteen routes on that the player INI does not name (file and sound caches, the
  animation, body texture and FaceGen routes, MusicAsync, PoolScan, TaskEndBudget ...) and two
  probes on - HangWatch=1 and **Lighting30Kinds=1**, which its own comment calls "not accepted
  yet". **Nadi's call:** ship his play set as it is (packed so), or with Lighting30Kinds=0, or
  OBNG's own player INI.
- **The four plugins of their own** are the pinned ones of beta 9, unchanged
  (tools/release-companions.json): FoliageAA 1.0 at 2 passes, WaterAA, Oblivion Frame Fixes 1.0,
  Sep2026LoadingCrashFix 0.2.0. "Crash oder engine fixes" is read as the Loading Crash Fix: the
  other engine-fix plugins in his game are other authors' and are not bundled. Walkers stays
  separate.
- **The start guide comes back once** (kGuideRevision 2, the record now "2 -beta10"; raise it to
  3 before beta 11). New switches not on a guide page: "Name of what you hold", "Menus in front
  of you", "Dome in the main menu", the mirror's rows. The guide and the controls card do not
  mention A on a held book.
- **Defaults Nadi does not play with:** the shipped OBVR.ini has LatePoseWait=0 (its comment
  still says "not yet tried in a headset"); his game has had 1 through the runs he called
  flawless. Not changed for the beta - his call.
- **Seen in the headset (Nadi, 2026-11-27 to 2026-11-28):** the hand menu with the gesture, the
  hand that keeps it, the finger, the laser yielding to the finger, the texts on it, the map,
  the character's tab; books and letters in the hand and the left B closing them; the mirror
  (dust, depth, water, sky, steady, while running); the shield held to the hand, the shield
  bash, the weight of shield, bow, staff and torch; the draw sound; the view not stepping at a
  menu; the dome round the main menu; menus in front of the body; texts following the view;
  the letters' fringes gone; the body after a chair, a knockdown and third person; the head
  between the feet; "Back to first person"; 90 Hz.
- **Built and never seen in a headset:** everything of 2026-11-29 - a held book or scroll read
  with A, the name under a held thing, bare fists without the blade's body, first person after a
  knockdown that ends in a conversation, a controller's dropout held, the legs in a jump, the
  hips at a look down, the mirror's face on the headset, the five flicker fixes. And from
  before: charged spells on Windows, the handover between the hands, the grip toggle, blocking
  by contact (one log read, no verdict on the feel), the bow by the other hand, creatures'
  heads.
- **Main menu dome on Linux: not run.** It holds the scene off the headset the way the guide's
  stage does, and that hold made the guide vanish on Linux in 2026-11 (cause open). The post
  names the switch.
- The version stays 0.3.0 (CMakeLists.txt). Four parts without Nitro, split at "Combat", at
  "Menus and HUD" and at "Known".

> **OBVR Full VR - beta 10** (OBVR-0.3.0-beta10.zip, attached)
>
> Same install as always: unzip over `Data`. Your own `OBVR.ini` keeps working - new settings
> take their defaults when they are missing. The start guide shows up once more so you see the
> new switches.
>
> **Smoother**
> - **OBNG got a lot faster under the hood.** Fewer hitches when you cross into a new area, when
>   people walk into view, when the music changes and when a menu opens or closes. The game
>   now looks files up once instead of asking the disk every time, loads skin textures at the
>   loading screen and starts music tracks in the background.
> - **Frames wait for your head later.** The game's own work in a frame no longer makes the
>   frame late.
> - On my machine (RTX 4090, 90 Hz) the open road now holds 90 Hz. A busy town still drops a
>   frame now and then, mostly when you turn your head.
> - The `OBNG.ini` in the zip is the one I play with. It includes a new one-pass lighting that
>   is still a test: if lights look off, set `Lighting30Kinds=0` under `[Probe]` in `OBNG.ini`.
>
> **Your menus in your hand**
> - **The hand menu.** Inventory, magic, map and stats sit in your off hand like a tablet, and
>   the world keeps running. Left B opens it. Or bring both empty hands together in front of
>   you, close both grips and pull them apart: it unrolls like a scroll and stays in the hand
>   that keeps holding on.
> - Point at it with the laser or just tap it with your finger. Drag to scroll, right stick
>   left and right flips the pages, and you can walk with it open.
> - Your character has a tab of its own. Messages, item counts and other mods' texts show up
>   on the page.
> - Rather have the old floating inventory? "Traditional inventory" in the guide or the settings.
> - **Books, notes and letters** are read in your hand as well. Swipe to turn the page, left B
>   closes.
> - **Pick a book up and press A** to read it right there, without pocketing it. Scrolls too.
> - **A mirror.** The last tab is a real mirror: you, and the world behind you, with a little
>   dust on the glass.
>
> **Combat**
> - **Blocking is physical.** Shield, blade, torch, staff, bow and your forearms block what
>   they are actually in the way of. No block pose any more.
> - Shields, bows, staffs and torches have weight now, like your weapons.
> - The shield bash lands when the shield really hits them.
> - **Charged spells:** tap the trigger to cast as before, or hold it - the spell waits in your
>   palm, gets stronger and dearer in two more steps, and goes when you let go.
> - **Hand it over:** pass your weapon, bow, torch or shield to the other hand, and draw with
>   either hand.
> - **Grip toggle** (Combat settings): grip once to keep your weapon, grip again to let go.
> - One-handers can sit at your shoulders too, and what you keep on your body really hangs
>   there: weapons, shield, torch, potions.
> - A bow is pulled with the other hand's grip.
> - Creatures lose their heads too.
> - A thrown torch flies and keeps burning.
>
> **Body and view**
> - Your body stands straight under you, and it is back in place after a chair, a knockdown or
>   third person.
> - Arms no longer flicker when you draw or pick something up, or when a controller loses
>   tracking for a moment.
> - Your legs stay calm when you jump.
> - The view no longer steps when a menu opens.
> - Stuck looking at yourself from outside? "Back to first person" under Start & help. After a
>   knockdown OBVR does it for you.
>
> **Menus and HUD**
> - Pop-ups and the pause menu open in front of your body and come along when you turn.
> - Notices and subtitles follow where you look, up and down as well.
> - The dome now surrounds the main menu.
> - What you hold shows its name below it.
> - Less flicker: the hand menu held close to your face, the guide's pages, a trigger held
>   while a menu opens.
>
> **From your reports - thank you**
> - Bare fists no longer carry an invisible sword that swept tables clean.
> - Quest and other controllers that are not an Index: a fist is the trigger now, the trigger
>   no longer draws a sheathed weapon, the grip takes an arrow stuck in a target, and a punch
>   no longer picks up a training dummy.
> - The crash when a guard arrests you, talking to people counting as theft, a dagger that
>   kept following your open hand.
> - The crash or freeze at the new game's intro film.
> - A blurry picture at 60 Hz on some Windows machines.
> - Cast can be put on a button of its own (`OBVR_Controls.ini`).
> - From beta 9's list: flickering arms, a picked-up weapon that landed in the hand, throws
>   that did not throw, the silent arrow stab.
>
> **Known**
> - The mirror: your reflection does not quite meet your eyes, and it does not blink.
> - The HUD can pop in after a loading screen.
> - The grip toggle does not catch a weapon drawn from its place while your fists are up.
> - Swimming with your arms is not in yet.
> - Now and then a blue patch shows behind bars or a grate (seen in the prison). If it bothers
>   you, set `OcclusionCull=0` under `[Route]` in `OBNG.ini`.
> - Linux: the dome round the main menu has not run there. If the main menu looks wrong, set
>   `MainMenuDome=0` under `[Render]` in `OBVR.ini`.
>
> **Please try** (a lot of it is new to a headset):
> - The hand menu: the gesture, tapping, scrolling, walking with it, the mirror.
> - A book from a shelf: pick it up, press A, turn pages, Exit and Take.
> - Blocking with whatever you hold - and bare forearms against fists.
> - Charged spells, short and long.
> - Handing your weapon to the other hand, the grip toggle.
> - Jumping on the spot, looking down at yourself, sitting down and getting up.
> - Quest: fists by the trigger, and whether empty hands still knock things over.
>
> Also from me, if you like this kind of thing: Oblivion Walkers, an early zombie mod for the same
> game, and a few Blade & Sorcery mods like Slam Disarm and Throat Balls - all free on my GitHub:
> https://github.com/Naragorn

The last paragraph (added 2026-12-01 at Nadi's "say in one sentence also something about the walkers mod and
the BAS mods"): only the repositories known public are named (Walkers v0.1.0, Slam-Disarm, Throat-Balls 0.7.0);
DMCS and Achilles Tendon are left out until their links are confirmed. The same sentence closes the Reddit post.
