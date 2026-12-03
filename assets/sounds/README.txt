OBVR's own sounds, shipped as Data/OBSE/Plugins/OBVR_Sounds/.

slap.wav - the slap in the face (game/Shove.h). Two CC0 recordings by
Joseph Sardin, BigSoundBank (released by their author under CC0, public
domain equivalent: free to copy, edit and redistribute, no attribution
required), mixed 2026-10-07:
- "Slaps", sound number 597 (https://bigsoundbank.com/slaps-s0597.html):
  the slap at 4.80 s, at 0.6;
- "Whip crack #1", sound number 2949
  (https://bigsoundbank.com/whip-crack-1-s2949.html): the crack at 0.213 s,
  at 1.0 - the snap that makes it a cartoon slap.
Both onsets aligned 8 ms in, 0.5 s long, normalised to 0.95 of full scale,
an 80 ms fade out, 16-bit mono 48 kHz.

shutter.wav - the camera's snap when a photo is taken on the hand menu's
Mirror tab (render/MirrorCameraPass.cpp, docs/mirror-spec.md 20), and
timer-tick.wav - the self-timer's tick once a second while it counts
(camera/hands/MirrorCameraOut.cpp). No recordings: both synthesised by
tools/make-shutter-sound.py, so there is no source and no licence to carry.
The snap (remade 2026-12-03, Nadi: "der schnappschuss sound ist schlecht"):
a phone camera's mechanical "ch-chk" - two clicks 62 ms apart, each a struck
small metal part (damped resonances from 1.6 to 9.6 kHz rung by a 1.5 ms
noise burst) over a short low knock, a faint whirr between them, two early
reflections and a low-pass at 11 kHz; 0.17 s, silent after 0.12 s, peak 0.9,
its loudest 50 ms at 0.16 RMS against the slap's 0.32. The tick: one smaller,
higher click, 0.06 s, 0.08 RMS. 16-bit mono 48 kHz. Made again with that
script; `--check` says whether the files are what it makes.

The exhaustion's gasps and pants (game/ExhaustionLogic.h) are the game's
own sounds, NPCHumanGaspMale and NPCHumanGaspFemale, played through its
sound system - nothing shipped for them (the waves of 2026-10-13 morning,
breath.wav and gasp.wav, were taken out the same day: "so nah wie möglich
an vanilla").
