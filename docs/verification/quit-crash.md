# A crash after Exit Game, with OBNG beside OBVR, 2026-12-31

Reported as [OBNG issue 4](https://github.com/Naragorn/OBNG/issues/4): the game quits, then ends in an access
violation at Oblivion.exe+33A5E8, `this` null. Saves are not affected.

## Cause

1. OBVR keeps a reference on each model it hangs in the scene: what the hips keep, the spell in the hand, the arrow,
   the reins, the alchemy bench. Until this fix nothing let go of them when the game quit.
2. The game's clean-up takes the scene apart. Such a model stays, and with it the shader it is drawn with. The engine
   knows the case: `BSShaderManager::Free` (0x007B8530) has a warning for it, "Shader %i is leaking", and goes on.
3. `Lighting30Shader` still held keeps its 54 passes. The C runtime's exit destroys that array (0x00A27880), each pass
   goes back to the pass pool (0x00B42044), and the pool is gone: `AddUnique` (0x0073A5E0) on null.
4. The engine draws little with that shader. OBNG's `[Probe] Lighting30Kinds=1`, on for players, moves most of the
   scene to it, OBVR's models too.

A leftover reference to `ShadowLightShader`, which these models have without OBNG, does no harm (measured; why its own
pass array survives the exit is not read). So the leftover was there before OBNG, unseen.

## Fix

`game/QuitRelease.cpp` reroutes the first call after the main loop (0x0040F4A5, `MoviePlayer::Shutdown`): each holder
takes its models off while the scene still stands, then the engine carries on. It goes in with the first model held.
Every way out passes there, since all of them only set `quitGame`. If the call is not the one read, nothing is changed
and the log says so.

## Measured

Linux, headless light slots, stand-in headset, OBNG 0.1.5 with its player INI, the console's `qqq`. References and
passes read from outside the process until it ended. "Before" is OBVR.dll `eea6f7efdb3cae41`, "after" `6b7d9697f1078c22`.

| Quit with | before: left over | before | after: left over | after |
|---|---|---|---|---|
| a weapon at the hip, a charged spell | 2, all 54 passes | crash | 0 | clean, 2 of 2 |
| the arrow in the hand | 3, all 54 passes | crash | 0 | clean |
| the reins on the horse | 2, all 54 passes | crash | 0 | clean |
| a weapon at the hip, a charged spell, no OBNG | - | - | 0 | clean |

One run each unless said. The address and the call chain are the report's.

Taken apart on a build of `main` of 2026-12-26, before the fix, a weapon at the hip:

- with OBNG: crash, 2 of 2. With `ShowKeptWeapons=0`, or OBNG's `Lighting30Kinds=0`: clean, one run each.
- without OBNG: clean, 2 of 2. 2 references left over, on `ShadowLightShader` (counted in one of the two).
- without OBNG and without such a model, one reference to `Lighting30Shader` added by hand: the same crash.

On `main` with the fix (OBVR.dll `07cecacc1baa3b84`, the same OBNG): the three quits are clean, nothing left over, one run each.

In play, with the fix on 0.3.0's code (`release-0.3.1`): `kept-on-body`, `spell-orb-fingers`, `bow-by-hand` and `reins-drawn` pass.

Repeat with [quit-hip-spell.txt](../../tools/hand-scripts/quit-hip-spell.txt), `quit-bow.txt` and `quit-reins.txt`, OBNG
beside OBVR.

## Not covered

- A real headset, Windows, and a click on Exit Game in the pause menu. That it sets the same byte as `qqq` is read.
- A quit at the alchemy bench. Its models are let go at the same place, not run.
- Whether the reporter had such a model at the quit. Their `OBVR.log` would say "Kept on body: the ... hip shows".
- Anything else that leaves a reference to `Lighting30Shader`, another mod for one, still ends in this crash.
