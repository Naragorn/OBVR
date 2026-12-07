# Multithreaded physics (written 2026-12-07, parked)

Status: **parked** (Nadi, 2026-12-07: "leg das in die specs für später"). Nothing is built.
It belongs to OBNG (the engine), not to OBVR: when it is picked up, step 1 runs from the
OBNG side and the finding goes into `../OBNG/knowledge/threading.md` (not written there on
2026-12-07: the Windows copy of OBNG was 31 commits behind and could not fetch).

Labels: [R] read in the EXE or a source, [M] measured in the game, [D] derived,
[G] guessed.

## 1. Where it comes from

Nadi asked whether something like **Multithreaded Physics NG** could be built for Oblivion.
That mod (Skyrim SE/AE/VR, SKSE plugin by ProxyNew, Nexus 200921, GPL-3.0, source on
github.com/ProxyNew/MultithreadedPhysicsNG; pages read 2026-12-07) [R]:

- switches on Skyrim's own multithreaded Havok step, which the game contains but never
  uses (Skyrim's `[HAVOK] iSimType`), with a pool of worker threads (`Workers`, default 2);
- then repairs what breaks: its changelog from 1.0.0 to 1.1.6 is almost all crash and
  freeze fixes (contact-listener lists tidied by two threads at once, other mods' contact
  callbacks run one at a time, the world lock lent to the workers, the solver's fixed
  4 MB buffer, a physics object destroyed on a worker while a cell loads, a time-speed
  change retuning the solver for one frame);
- gains only when many bodies move at once: 120 soldiers killed at once (about 2,200
  bodies) went from 42-45 to 91-124 fps, 2,160 dropped objects from 37-39 to 111-122 fps.
  "In a normal view, where drawing limits the frame rate, it gains nothing" (its README).

## 2. What Oblivion has [R, M]

All from `../OBNG/knowledge/threading.md` and `frame-clock.md`:

- The same switch exists. `[HAVOK] iSimType=4` maps to Havok simulation type 9 (setting
  0x00B11638, mapped by 0x008896F0 into 0x00B2E2DC); only for type 9 does the physics
  world's constructor 0x0088AEB0 start `iNumHavokThreads` workers (CreateThread in
  0x008BAF70, entry 0x008BADF0). `iNumHavokThreads` alone does nothing. Two INI lines, no
  code [R].
- Measured by OBNG on 2026-11-09 (runs obng-actors-count/20261109-232709 against -232937,
  quiet machine): type 9 with three workers runs the scenario without a crash, and the frame
  count does not move: 1500/1499 frames in 20 s on the empty road, 319/326 with 60 NPCs [M].
- Why: Oblivion's world step is tiny. `hkWorld::stepDeltaTime` 0x00898B70 took 0.001 to
  0.003 ms a step with three frozen bandits and 0.021 to 0.039 ms with fifteen longswords
  falling (OBVR `[Debug] PhysicsStepTimes`, 2026-11-20) [M]. Havok's 1 to 2.4 ms a frame is
  the character controllers (0x00896000, one call per actor from the actors' loop, 2.7 to
  3.0 ms with 119 actors) and casts, outside the world step [M]; type 9 does not spread
  them [D].
- Unread: whether the engine's own callbacks are safe under type 9 on PC. The path was
  probably used only by the Xbox 360 build [G].

## 3. The open case

Never measured in Oblivion: the case the Skyrim mod is built for, many ragdolls or a heap of
loose objects at once. In OBVR it happens in big fights, with dismemberment and thrown
things, but probably rarely in those numbers [G].

## 4. Steps when picked up

| Step | What | Cost | Model, effort |
|---|---|---|---|
| 1 | Measure: a harness scenario that kills 50 to 100 NPCs at once and drops about 1,000 objects, `iSimType` 1 against 4 (`iNumHavokThreads` 3), with `[Debug] PhysicsStepTimes` and the frame time, run exclusive | small: one scenario, INI only, the instrument exists; the risk is getting the heap to happen in the harness | Sonnet 5.5, medium |
| 2 | Only if step 1 shows the world step at several ms and type 9 cutting it: switch type 9 on and repair what breaks, as the Skyrim mod did | medium to large: the PC path probably never ran; the Skyrim code does not transfer (another EXE, another Havok build, GPL) | Opus 5.5, high |
| 3 | What would help crowds: the character controllers of the actors' loop in parallel | large: they share a result channel (0x00BA7A5C, cleared per substep, actor-frame-map.md), so it needs a job system of its own; at most about 2 ms with about 100 actors, nothing in normal play [D] | Opus 5.5, xhigh |

Without step 1 showing a gain, nothing is built.
