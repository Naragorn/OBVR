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
Mirror tab (render/MirrorGlassPass.cpp, docs/mirror-spec.md 20). No
recording: synthesised by tools/make-shutter-sound.py (two clicks of
band-limited noise 70 ms apart, a low thump under the first, a short ring
on the second; 0.16 s, normalised to 0.8 of full scale, 16-bit mono
48 kHz), so there is no source and no licence to carry. Made again with
that script; `--check` says whether the file is what it makes.

The exhaustion's gasps and pants (game/ExhaustionLogic.h) are the game's
own sounds, NPCHumanGaspMale and NPCHumanGaspFemale, played through its
sound system - nothing shipped for them (the waves of 2026-10-13 morning,
breath.wav and gasp.wav, were taken out the same day: "so nah wie möglich
an vanilla").
