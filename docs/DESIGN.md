# Palettz — design notes

Modelled on the Roland JD-800: four tones over a common section, 108 waves in the published internal order, chorus / delay / reverb / EQ. This is an original instrument. It does not contain the factory wave ROM or factory patch bytes.

Tone3000: not applicable. The instrument makes the notes.

## Signal

Per partial, per note: wave (mip-mapped wavetable, or PCM) → FXM chop → optional bit bend → TVF → amp envelope → pan.

The mix then runs chorus → delay → reverb → 3-band EQ → width → optional clock hold and DAC word → level → soft clip.

24 voices. Same note and partial retriggers. Solo and unison are mono with glide. Portamento glides from the last note. Octave and pitch bend are applied while the note plays; they are not written into the stored note. Sustain (CC 64) holds the release. CC 1 adds to vibrato. CC 7 is a separate MIDI volume, so it does not fight parameter 0.

Pitch, filter coefficients and the FXM rate are checked every 8 samples and recomputed only when their input changed. Envelope one-pole coefficients, pan gains and the EQ are recomputed only when a knob moves. Voices run one after the other in chunks of 64 samples.

## Waves

Index 0 is wave 1, "Syn Saw 1", through index 107, "Wind Chime". The names are the published list.

Generated material (replaced the moment a user file is found):

- Synth, organ, vox and wind slots that are periodic are 512-sample wavetables, five mips (256 down to 16 harmonics). The mip is chosen from the number of harmonics that fit under 0.45 × sample rate.
- FAT Saw and FAT Square store a second read a few cents sharp (`wideRatio`), so the detune is a multiply, not an exp2 per sample.
- Basses, guitars and plucks are Karplus PCM with a loop taken from the first quarter onward, so the loop is still the note and not the silence at the end of a dead string.
- Bells are FM. Keys are additive with a loop on the last quarter. Attacks are short one-shots. Noise slots are seamless loops.

User files, read in the constructor only:

- `001.wav`–`108.wav` in `Content/Waves`, and in `Palettz Samples` / `Palettz Samples/Waves` (plugin folder, two parents up, the drive root, and `/media/*/Palettz Samples` on device).
- A `smpl` loop is honoured. Otherwise a file longer than 8000 frames loops its last quarter. Cap is 6 seconds.
- Optional `waves.pcm` (int16 LE) + `waves.idx` (`index offset samples rate root loopA loopB`). A WAV overrides PCM, which overrides the generated slot.

`mpc::contentPath()` and `mpc::pluginFolder()` are not used. The folder is computed once with `mpc::detail::computePluginFolder()` and files are opened with `fopen` / `FindFirstFile` / `opendir`. No `stat` on arm32.

## Envelopes and the filter

Times are `0.004 × 2^((t/100)×11)` seconds, about 4 ms to 8 s. That is our curve, not a measured ROM table.

Cutoff is `30 × 2^((cut/100)×9 + envDepth×4 + key follow)`, with resonance 0–100 mapped to 0–0.90 on the first SVF only. Low-pass is two cascaded SVFs (24 dB). Band-pass and high-pass are one stage. The second low-pass stage sits at resonance 0.15.

FXM, our reading: amount `fxm/100`, chop rate `30 × 2^(amount×7)`. The wave is attenuated on half the cycle. Amount 0 skips the chop entirely.

## Effects

Chorus is a short Hermite delay with quadrature sines (`fastSin01`). Delay is three taps with a one-pole tone in the feedback. Reverb is four combs and two allpasses per channel (Room / Hall / Plate, plus a gate that follows the input). EQ is the SDK cookbook low shelf, peak and high shelf. A band at 0 dB is a bypass, not a multiply. An effect whose level is 0 is not run.

Width 50 leaves the stereo image alone. Above that the side signal opens up.

## Sysex

Roland DT1: `F0 41 dev model 12 addr data checksum F7`. Model 0x3A and 0x3D are both accepted. Checksum is `(128 − (sum & 127)) & 127` over the address and the data. Data bytes above 127 are rejected. A bad checksum drops the message.

A body whose length is a multiple of 384 is a run of patches. Otherwise only the first 384 bytes are taken, when the body is at least 384.

The 72-byte tone blocks sit at linear offsets 96, 168, 240 and 312. This is the published 384-byte exclusive map. It is internally consistent at 384 bytes. It may actually be the JD-990 layout; treat loaded dumps as "our reading" until someone compares them with a machine. FXM, wave gain and pan are not in the map: a dump leaves FXM at 0, gain at 0 dB and pan centred.

Signed fields are byte−50 or, for coarse, byte−48. Wave number is `(msb & 1)×128 + (lsb & 127)`. A card source (tone byte 0x0E ≠ 0), or a wave number past 107, turns that partial off. Wave 0 is a real partial.

Bias level is byte−10. A stored 10 is no bias. A zero byte is −10 dB per octave, which is what the map says, and it will quiet a note played far from the bias point. Key follow uses the same idea: byte 10 is none, and our scale is `(byte−10)×0.1`.

ToneEx (key range, pitch envelope, LFO wave, filter and amp LFO, key follow, velocity curve, bias) is not a host parameter. It is stored with each user program and applied when `currentProgram()` changes. Factory programs use the silent defaults (bias 0, pitch levels 0), which do not touch the stock path.

Live MIDI sysex is ignored. Files are parsed in the constructor.

## Bends

Bend off does not read the bend knobs. Bend on with every knob at 0 is the same path. The DSP test compares those three renders sample for sample.

- Clock: playback increment `× (1 − 0.72×knob)`, then a sample-hold on the mix.
- Bits: quantise the wave to `2^(16 − knob×12)` steps.
- Addr: XOR the sample index.
- Leak: the amp release floor is `knob×0.16`, so it never quite reaches 0.
- Xmod: added to the FXM amount.
- Starve: cutoff exponent `− knob×3`, resonance `+ knob×0.45`.
- DAC: 12-bit (2048 steps) or 8-bit (128). 24-bit is stock.

The board is REV GC-81, graphite mask, four faders in the copper.

## UI reference and MPC adaptation — 2026-12-13

0.1.1 is a UI-only overhaul. Reference photos: [Roland's product page](https://www.roland.com/us/products/rc_jd-800/), [front panel](https://static.roland.com/products/rc_jd-800/images/jd-800_section_before.png) and [close-up of the sliders](https://static.roland.com/products/rc_jd-800/images/jd-800_section_06.jpg). Local reference copies and source notes are in `briefs/Palettz-ref/` at the SDK root. These are reference-only photographs and are not shipped in the plugin.

Observed: grey chassis, black slider slots and ribbed black caps, pale section print, black section strips, amber section names and LCD, red LEDs. The old all-green LCD and silver faders were replaced. All shipped art is drawn in Pillow; the only logo is our Greasy.wtf mark.

MPC adaptation: use the whole 1280 × 628 edit area, omit the keyboard, expand the 16 edit cells into four vertical banks. The PALETTE page exposes Level / Cutoff / Resonance / Attack with A–D top to bottom in each bank. TONE uses WG / PITCH, TVF, LFO / FXM and TVA ENV. ENV uses TVF ENV, TVA ENV, TVF and TVA / PAN. Wave/coarse/fine use black encoders; the continuous panel controls use calibrated sliders. Their drag orientation is vertical. Filter and reverb type switches follow the continuous controls. Wide live value windows and 46-pixel choice buttons support touch use. A–D tone switches are bound to the existing On parameters above the banks on every workstation page.

All twelve pages remain under six function keys. All screen maps use Column; Program Mode duplicates PALETTE. The skin generator checks 120-parameter coverage and frame containment and exports both clean and framed previews. The BENT page keeps the family board renderer, with a graphite mask and corrected supersampled fader mascot and maker-mark placement. No DSP, program or parameter changes.

## Identity

uid `Pltz`, slug `palettz`, 120 parameters, 70 factory programs. Unreleased: the name can still change. After a release, ids and order are permanent; new parameters append.

Parameter 0 is Level.

## 0.1.2 slider pages — 2026-12-13

User request: recreate the original slider layout, one page per panel section, a small LCD under each slider no larger than the slider's slot, and break the vertical-column rule where accuracy needs it. `tools/make_skin.py`: `PAGES` is now groups of four (by tone, or by parameter on PALETTE). A slider is a `Slider` / `TrackAndThumb` with `thumb.png` as the cap (track and scale are in the page background); its value label is drawn in dark ink on an amber LCD in the background. Choice and bool parameters become stacked lamp buttons. Wave slots are 1.7 times wider so wave names fit. Q-Links: `Bank Direction RowTopDown`, group g slider i = Q-Link 13 - 4g + i. Program-mode Q-Links follow PALETTE the same way (Level A-D on Q-Links 13-16). Wave gain moved to SETUP; the four On switches are only in the header.
