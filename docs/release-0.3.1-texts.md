# OBVR 0.3.1

Unpublished draft, 2026-12-30. Branch `release-0.3.1`, from the tag `v0.3.0`: 0.3.0, three fixes and the news
in the main menu, nothing else from `main` yet. The five other plugins and `OBVR_Controls.ini`
stay as in 0.3.0, `OBVR.ini` gains a comment and a test key (`PretendNews`). Nadi, 2026-12-30: perhaps wait for OBNG 0.1.6
(`release-0.1.6`, still open) and ship it along. The texts below still say 0.1.5.

| Fix | On main | Record |
| --- | --- | --- |
| Corpses hanging by the weapon hand in places with water | `e5d4add5` | [hanging-corpses.md](verification/hanging-corpses.md) |
| An enemy's weapon turning circles in a fight | the living-touch part of `e8714f68` | [enemy-weapon-turn.md on main](https://github.com/Naragorn/OBVR/blob/main/docs/verification/enemy-weapon-turn.md) |
| The crash after Exit Game with OBNG (OBNG issue 4) | `0657fb23` | [quit-crash.md](verification/quit-crash.md) |
| New: our news in the main menu, each shown once | `79488f59` | [news.md](news.md), the checks below |

## What else on main could go in

All of these together, on top of the two fixes, build and pass the same unit tests (2026-12-30, a throwaway copy).
The game runs are one each, Linux harness, no headset.

| Change | On main | 0.3.1 as it is, against with the change |
| --- | --- | --- |
| A guard's dialogue opens over the inventory, the inventory comes back after it | `0a746198` | `tablet-guard-arrest.txt`: FAIL, against PASS |
| The tablet's map jumps to and fro under a finger | `271aee0b`, `a905a7ff`, `8ab41567` | `tablet-map-finger.txt`, pan X over a steady stroke: 2251, 1155, 2251, 841, against 1951, 1885, 1788, 1778 |
| No log when the game is started twice | log part of `e8714f68` | unit test only |
| The off hand stopped by the own blade cannot take the handle | two-hand part of `e8714f68` | unit test only, needs a headset |

`271aee0b` also shows a spell's reticle only while cast is held, no longer while the hand is raised.
Not for a fix release: grips by shape, finger bodies, hands on walls (new features, two reports of 2026-12-19 on
them unconfirmed), and the reins' shorter pull (a matter of feel, no ride with a headset yet).

## Checks so far, 2026-12-30

Linux build of this branch, OBVR.dll `eea6f7efdb3cae41`, with the release's OBNG.dll 0.1.5. Repeat with the final list.

- 402 of 404 unit tests pass. The other two need numpy, which the Deck lacks. The sanitizer build does not link there.
- PASS: `hanging-corpses`, a fight in Fort Nikel, `enemy-weapon-turn` and `-hammer` (from `main`), `living-touch`,
  `living-hold-fight`, `bound-weapon-let-go`. No crash.
- `blade-parry` FAIL: its script lets the sword go before the sweep, corrected on `main`. `enemy-weapon-turn` had
  full parries in the same build.
- No package yet: the five other plugins are not on the Deck, they are in `OBVR-0.3.0.zip`.

With the quit fix, 2026-12-31, OBVR.dll `6b7d9697f1078c22`: 403 of 405 unit tests pass, the same two need numpy. The
three `quit-*` scenarios and `kept-on-body`, `spell-orb-fingers`, `bow-by-hand`, `reins-drawn` pass. The scenarios above
were not repeated.

With the news, 2027-01-01, OBVR.dll `8b0a00a6ca65fd48`, main menu only, Linux harness, no headset; the same starts pass with
`main`: 404 of 406 unit tests pass, the same two need numpy. `news-box` passes, its OK clicked with the laser. Also right:
no box at the second start; an update first, the news at the start after it, then the update again; the welcome window
before the news; OBNG's news and OBVR's one after the other; nothing asked with `CheckForUpdates=0`. A real `news.txt` on
GitHub came up once and stayed away at the second start, in a test build that asks in the harness too. Not tried: Windows,
a headset, the whole package.

## GitHub release notes

> **OBVR 0.3.1 fixes two bugs in Full VR fights and a crash when you quit.**
>
> - Dead or knocked down enemies no longer hang in the air by their weapon hand. It happened in places with water.
> - An enemy's weapon no longer spins in circles after you touch or block them.
> - The game no longer crashes when you quit with a weapon at your hip, an arrow in your hand or on a horse. Your saves
>   were never affected.
> - New: news about OBVR can now appear in the main menu, each only once. OBVR asks GitHub when the game starts and
>   sends nothing about you or your game. To turn off news and update notices, set `CheckForUpdates=0` under `[Updates]`
>   in `OBVR.ini`.
>
> **Updating from 0.3.0:** install `OBVR-0.3.1.zip` over the old version, in Mod Organizer 2 or in the
> game's `Data` folder. Keep your own `OBVR.ini` and `OBVR_Controls.ini`, they have no new settings.
> Everything else in the download is the same as in 0.3.0, including OBNG 0.1.5.
>
> **New to OBVR?** Follow the [setup guide](https://github.com/Naragorn/OBVR/blob/v0.3.1/README.md#what-you-need).
>
> If something goes wrong, please share `OBVR.log` and `OBVR.log.prev` from the folder
> containing `Oblivion.exe` on [Discord](https://discord.gg/8uZC5sxmSZ) or in
> [a bug report](https://github.com/Naragorn/OBVR/issues).

## The Discord post

> **OBVR 0.3.1 is out!**
> https://github.com/Naragorn/OBVR/releases/tag/v0.3.1
>
> Enemies no longer hang in the air by their hand when they die, their weapons no longer spin in circles,
> and the game no longer crashes when you quit. Install it over 0.3.0 and keep your own `OBVR.ini` and
> `OBVR_Controls.ini`.

## Nexus

**Version** 0.3.1

**Changelog**

- Fixed dead or knocked down enemies hanging in the air by their weapon hand in places with water.
- Fixed enemy weapons spinning in circles after a touch or a block.
- Fixed a crash when quitting the game.
- News about OBVR can now appear in the main menu, each only once.

**Main file description**

Full VR and Vanilla VR in one download. Install with MO2 or extract into Oblivion's Data folder. Includes OBNG 0.1.5, five fixes and openvr_api.dll. Updating from 0.3.0: keep your own OBVR.ini and OBVR_Controls.ini.

## On release day

1. Play once with a headset: a fight over water (Fort Nikel), touch and block the enemies, watch them fall.
2. Push the branch, wait for the Windows build on GitHub, tag `v0.3.1`, publish the zip with its `.sha256`.
3. On `main`: the version in `CMakeLists.txt`, and in the README the download link and the upgrade line.
   Not before, the link leads nowhere until then.
4. Nexus: the file, version and changelog above. The version in `docs/nexus-description.bbcode` too.
