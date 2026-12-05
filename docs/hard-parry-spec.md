# The hard parry (specified 2026-12-05, parked)

Status: **parked** (Nadi, 2026-12-05: "leg das in ne spec und wir parken das").
Nothing is built. When it is picked up, build stages 1 and 2 on their own branch
and bring them to main after the 0.3 release (0.3.1), so the release candidate
stays quiet. Stage 3 only after a measurement.

Labels: [R] read in the code or the EXE, [D] derived from what was read,
[G] guessed, to be measured or tuned.

## 1. Where it comes from

- Nadi asked on 2026-12-05 whether Perfect Block (Nexus 56868, an xOBSE plugin)
  could be installed beside OBVR. Its source answered it: it opens an 85 ms window
  when the player's Block action begins (`HighProcess::IsBlocking`, polled each
  frame) and turns a hit in that window into a "perfect block". With block by
  contact the player is never in the Block action (docs/block-by-contact-spec.md,
  section 1), so it never fires beside OBVR [D]. It hooks the OnHealthDamage
  vtable slot of the player, NPCs and creatures, which OBVR does not touch, so it
  does not crash either [R: no OBVR code at those slots]. Its files were deleted
  afterwards at Nadi's request; nothing of it is in OBVR.
- docs/physical-combat-spec.md section 12.3 already listed "parry/counter" as the
  cheapest felt gain (2026-10-27). This spec is that idea worked out.

## 2. What OBVR already has [R]

The parry, built 2026-10-09 (docs/controls-spec.md "The parry",
game/ParryLogic.h, game/Parry.cpp):

- While a foe attacks (process action 2 or 3), their blade is swept against the
  player's blade and torch (4 steps a frame, within 4 units, `BladesMeet`) and
  the worn shield's ball (`BladeMeetsBall`); `WhatMeetsTheirBlade` says which
  met them, the share of the frame and the point.
- The foe is then parried for 0.8 s (`kParryWindowSeconds`, `ParryLedger`):
  their blow in that window is stopped whole through the engine's own block
  path (the block check 0x005FF7DF, the cone 0x005FF83E, the share 0x005FF8C7),
  so the engine plays the block, gives Block experience and makes them recoil.
- A strong pulse on the hand that met them, the block sound by what met them
  (WPNBlockBlade/Blunt/ShieldLight), and `[Hands] ParryFatigue=10` spent in
  the next frame.
- Related pieces: the stagger's one start 0x005F4FD0 (game/PlayerStagger.h),
  the stagger to the side of the blow (game/StaggerSides, d51205b), the speeds
  at contact (`[Hands] StaggerSpeed=3`, `KnockdownSpeed=6` m/s, game/ImpactLogic.h
  with the measurements behind them), a blow struck as a power blow
  (`game::KickStrike` for a blow fast enough to knock down), the time
  multiplier the frame clock reads (0x00B06704, game/FrameClockLogic.h).

## 3. The rule

A parry is **hard** when the player's guard meets the foe's blade at
`StaggerSpeed` or faster (3 m/s by default) - struck into their blade, not only
held in its way. Every other parry stays as it is today.

- One number, not a new one: the speed at which the player's blows already
  stagger. Committed blows in the headset ran 5.3 to 5.7 m/s (2026-11-01), so a
  deliberate beat reaches it and a held guard does not [D].
- The speed is the guard's own, at the point where they met: for the blade and
  the torch, that point's move from the frame before to now along the swept
  segment, over the frame's real time. The shield needs its centre from the
  frame before, which `ParryGuards` does not keep yet [R].
- No timing window as in Perfect Block: that would need the moment the foe's
  blow lands, read from their animation's hit key - an engine unknown. In VR,
  striking into the blade is the natural move.
- The blade, the shield and the torch; not the fists (they do not parry today).
- Its own switch, `[Hands] HardParry=1`, and a settings row. With it off, every
  parry is an ordinary one.

## 4. What a hard parry does

1. **They stagger** instead of only recoiling: the stagger start 0x005F4FD0, to
   the side of the player's beat (StaggerSides). Called in the frame after the
   meeting, outside the hit handler, as the fatigue is [D].
2. **The counter:** the player's next blow on that foe within 2 s [G] is struck
   as a power blow, the path a knockdown-fast blow already takes. What a power
   blow multiplies for a *weapon* is not read (the 2.5 in ImpactLogic.h is the
   fist's, from UESP) - read it before promising a number.
3. **No fatigue** for a hard parry; an ordinary parry still costs `ParryFatigue`.
4. **Felt and heard:** the strongest pulse on the hand that met them, and a
   harder sound from Oblivion.esm's own (which one: to pick by ear) - no new
   asset.
5. **Later, behind its own switch, default off: a short slow motion** (about
   0.4 s [G]) through the time multiplier. The head stays in real time, as OBVR
   draws the headset's pose every frame [D]. The risk: the frame's seconds are
   multiplied by it (FrameClockLogic.h [R]), and OBVR's hand, blade and impact
   speeds may be computed against game time in places - under slow motion a
   blow could count several times as fast. Measure every speed path first.

## 5. Stages and cost

| Stage | What | Cost | Model |
| --- | --- | --- | --- |
| 1 | The rule, the stagger, no fatigue, pulse, sound, the switch | small: detection, speeds, stagger and pulse exist; new are the decision, the shield's last centre and the calls | Opus 5.5 medium - the stagger is started from the hit's aftermath, an engine call in a new place |
| 2 | The counter as a power blow | small, with a gap: how a weapon blow is made a power blow on this path is not read | Opus 5.5 medium |
| 3 | Slow motion | medium: every speed path under the multiplier measured, the feel | Opus 5.5 high - engine timing and physics unknowns |

## 6. Tests

- Unit (ParryLogic, the FrameLogic pattern): hard or ordinary for each guard at,
  below and above the speed; the shield with and without its last centre; the
  switch off; the counter's window opening, used once, expiring, and on another
  foe; no fatigue only when hard.
- Harness: the bandit of `blade-parry.txt` (with `CombatReach` 85), the blade
  met slowly once and beaten into theirs once - "hard" logged only for the
  second, their stagger seen, the next blow logged as a power blow.
- Headset: whether 3 m/s feels right as the line, and the sound.

## 7. Open

- The weapon power blow's factor and the path to strike one on purpose (stage 2).
- Which vanilla sound reads as "hard".
- Whether the foe's stagger right after the engine's own recoil looks right, or
  the recoil should be skipped for a hard parry.
- Every speed path under the time multiplier (stage 3).
