# NuReel v1.0.1 — Phase 1 build (Victor, code)

2-inch reel-to-reel tape character for vocals. "NuReel by Nu Legacy",
NuWorld Inc. VST3 + Standalone (AU on macOS). AAX comes later through the
established Avid/PACE path, same as NuVox/NuMic/NuVerb.

Built from the approved written spec (Nia's v4 face check, Dec 9 2026) and
Sonny's build note: the HISS control — only a printed label in the v4 art —
is a **real rotary knob** in the built strip, same size and style as DRIVE /
TONE / WOW-FLUTTER / OUTPUT, wired to the hiss parameter and bench-proven.

## Controls
- **DRIVE** (-6..+12 dB, opens at +4.2) — tape saturation: asymmetric tanh
  harmonic saturation + low-end head bump (90 Hz peaking, grows with Drive)
  + gentle soft-clip glue. Small-signal gain is normalised, so Drive adds
  harmonics and compression rather than raw level.
- **TONE** (-50..+50, opens at "Warm") — tilt of the tape path: warm cuts
  the top shelf (6 kHz) and adds low body (220 Hz shelf); bright reverses it.
- **WOW / FLUTTER** (0..100%, opens OFF) — modulated-delay pitch wobble
  (0.6 Hz wow + 5.7 Hz flutter, up to ~4.5 ms swing). At 0 the delay path is
  bypassed entirely — measurably off.
- **HISS** (0..100%, opens at 15% = "- LOW") — shaped tape hiss added
  post-saturation. Exactly silent at minimum; squared knob law.
- **SPEED** — 15 ips (opens lit) / 30 ips. 15 = stronger head bump and
  earlier top rolloff (~12 kHz); 30 = cleaner, wider top (~18 kHz).
- **TAPE CHARACTER** (preset pill) — saturation voicings: Classic (drive
  x1.00, asymmetry 0.08), Rich (x1.30, asym 0.18 — fatter, more 2nd
  harmonic), Grit (x0.85, asym 0.03 + harder glue knee).
- **TEXTURE** (preset pill) — hiss/wow character: Smooth (hiss x0.7, wow
  x0.7), Grain (hiss x1.3, wow x1.0), Worn (hiss x1.8, wow x1.6, rolloff
  pulled to x0.7).
- **OUTPUT** (-12..+12 dB, opens 0.0) — level-match trim, with live VU and
  L/R peak meters beside it.
- **BYPASS** — true bypass, bit-exact (bench-proven).

## Transport row — state display only
REW / PLAY / STOP / REC / F.FWD + counter follow the host transport through
AudioPlayHead; the buttons take no clicks and never drive the DAW. PLAY
lights and **the reels actually rotate** while the host plays (30 ips turns
them twice as fast); STOP lights and the reels halt when it stops; REC
lights only when the host reports the track record-armed. In the
standalone there is no host transport, so PLAY/STOP are real controls
driving an internal transport (v1.0.1 — in v1.0.0 the standalone's PLAY
could never engage and the reels never turned outside a DAW); the
counter then accumulates from the audio clock while playing. Honest limits: VST3 hosts report play/stop/record reliably, but
REW/F.FWD scrub states and a true tape counter are NOT exposed by the
AudioPlayHead API — REW/F.FWD therefore never light in v1, and the
counter shows the host's playhead time when the host provides it, else
time accumulated while playing.

## Face
The accepted v4 art is embedded and drawn full-face; the reels' pack,
spokes and hubs are redrawn over the art's reel centres at the live
rotation angle, and the bottom strip is rebuilt as real black-and-gold
controls (including the HISS knob the art lacked) over the art's strip.
Header "NuReel / by Nu Legacy", footer chain
"NuMic > NuVox > NuReel > NuShine", version footer "NuReel v1.0.1 • by Nu
Legacy". No third-party names anywhere.

## Bench verification
`NuReelTest` (Tests/TestMain.cpp) — measured checks: bypass bit-exact,
Drive THD rise + level-matched head bump, HISS floor min/default/max,
15-vs-30 ips spectrum, wow/flutter timing modulation, tone tilt, character
and texture preset separation, stability soak. `NuReelRender` writes the
level-matched A/B renders of the house test vocal (renders/).
`NuReelShot` snapshots the real built editor, stopped and playing
(face-pass-shots/).

## Build (Linux dev tree)
JUCE 8 from `../JUCE` or the shared dev-tree checkout. On this VM the X11
dev headers live in the pro-tools-plugin-src/x11-dev folder — export
C_INCLUDE_PATH / CPLUS_INCLUDE_PATH / LIBRARY_PATH pointing at it before
configuring (house pattern, same as NuVerb).

## Names
All product/character names are working names pending Evelyn's written
clearance. No third-party brand names appear on the face or in copy.
