# Palettz

![Palettz](docs/screenshots/palettz.png)

A four-tone palette instrument for the Akai MPC. Each note can sound up to four partials. Each partial has its own wave, pitch, filter and two envelopes. On top of the mix: chorus, delay, reverb, a three-band EQ and a width control. The BENT page slows the clock, requantises the wave, scrambles its address, leaks the envelope, cross-modulates, starves the filter, and shortens the DAC word.

Four tones over a common section, a list of 108 waves, and it loads a sysex patch dump you supply yourself. The waves you hear with nothing installed are original. No factory ROM and no factory patch bytes are included.

## Install

1. Copy the folder `GreasyCratez - VST - Palettz` into a `VST2 Plugins` folder on a drive the MPC can see.
2. The MPC must be on **MPC OS 3.10.1 or later**.
3. Turn on external plugins: **Preferences → Enhancements (Beta) → Enable Enhancements and External Plugin Support**.
4. This is an **instrument**. It does not run on the MPC Sample.

Your own waves: name them `001.wav` through `108.wav` (wave 1 is `001.wav`) and put them in `Content/Waves` inside the plugin folder, or in a folder called `Palettz Samples` on the same drive (also `Palettz Samples/Waves`). Optional `waves.pcm` plus `waves.idx` live in the same place. A numbered WAV wins.

Your own presets: `.syx` or `.sysex` files in `Content/Presets`, or in `Palettz Samples/Presets`. They are appended after the 70 built-in programs, up to 48. The plugin reads them when it loads.

`python tools/package.py plugins/Palettz` from the SDK makes the zip.

## What you can play

| Page | What it holds (four groups of four sliders, left to right) |
|---|---|
| PALETTE | Level, cutoff, resonance and attack, each across tones A B C D. Program-mode Q-Link page. |
| OSC | Per tone: waveform, pitch coarse, pitch fine, Chop (chops the wave at audio rate; the rate rises with the amount). |
| FILTER | Per tone: cutoff, resonance, envelope depth, filter mode. Sub-page FILTER ENV: attack, decay, sustain, release. |
| AMP | Per tone: level, pan, LFO rate, vibrato. Sub-page AMP ENV: attack, decay, sustain, release. |
| FX | Chorus, delay, reverb (with type) and EQ plus width. |
| SETUP | Key mode, portamento, bend range, tune, master level, wave gain per tone, effect sends. |
| BENT | Clock, Bits, Addr, Leak, Xmod, Starve, DAC word size, and the Bend switch. Bend off is the stock instrument, sample for sample. |

Seventy programs, starting at **Opening Stack**. The four `Bent:` programs (17-20) are the same engine with one bend turned up. Programs 21-70 are listed below.

Level (parameter 0) is the master volume. The MPC nudges it on load. It does not change the patch.

## 0.2.4

Your own .syx files can go in `Content/Banks` in the plugin folder. `Content/Presets` still works. Updating the plugin replaces that folder, so keep a copy of your files. Tested on the MPC Key 61 (MPC OS 3.11.0.12).

## 0.2.3

Factory preset volumes evened out, so this plugin matches the other GreasyCratez instruments. Saved projects keep their volume.

## 0.2.2

Lighter on the CPU, same sound. Eight held notes run about 42 % fewer instructions on the 32-bit MPCs (counted under an emulator, not timed on an MPC): pan, wave choice, pitch, filter and envelope values are worked out again only when something changes. The output is bit-identical to 0.2.1 on 32-bit and 64-bit ARM. Fixed: a tone's Pan at centre could show junk characters in place of "Center". Parameters, programs and Q-Links unchanged. Tested on the MPC Key 61 (2026-12-30); CPU load not timed there.

## 0.2.1

Sounds mode tile and Track Edit icon added. Sound, parameters and Q-Links unchanged. 0.2.1 only adds the tile and icon to 0.2.0, which was tested on the MPC Key 61 (2026-12-17); 0.2.1 itself has not been on an MPC.

## Fifty more programs — 0.2.0

Programs 21-50 go after the kinds of sound the original workstation is known for. They are our own patches on our own waves: nothing was copied or converted from a factory bank, and they will not match it note for note. 51-70 are current sounds.

| Programs | |
|---|---|
| 21-28 Keys | House Piano 92, Crystal Tines, Metal Tines, Throat Clav, Wave Keys, Doo Organ, Garage Organ, Cathedral Stops |
| 29-38 Pads | Thousand Years, Heavy Pad, Pulse Weather, Long Breath, Northern Lights, Frozen Lake, Planet Dust, Slow Bells, Classic Sweep, Fantasy 91 |
| 39-42 Basses | Acid Daydream, Meat Bass, Rave Bass, Modular Low |
| 43-47 Leads, brass, strings | Crying Wire, Fusion Lead, Pipe Solo, Analog Horns, Hybrid Bows |
| 48-50 Bells and plucks | Spun Sugar, Nylon Voices, Log Village |
| 51-55 Modern basses | Slide 808, Reese Weather, Growl Bass, Amapiano Log, Neon Bass |
| 56-61 Modern chords and plucks | Future Stack, Hyper Pluck, Afterlight Pluck, Drill Bells, Phonk Cowbell, Deep House Stab |
| 62-64 Modern leads | Neon Lead, Melt Lead, Rave Hoover |
| 65-70 Modern keys and textures | Lofi Keys, Felt Room, Cloud Choir, Night Drive, Cinema Horns, Broken Toy |

- Basses and most leads are Solo with glide. Slide 808, the modern basses, Melt Lead and Rave Hoover bend 12 semitones. Deep House Stab plays a minor seventh from one key. Phonk Cowbell, Lofi Keys and Broken Toy use the BENT page.
- Each one is centred and matched in loudness (tone levels, so the master level stays at 74). Programs 1-20, parameter ids, their order and saved projects are unchanged.
- The built-in bell, mallet and some bass waves sound off the played note (Crystal 5 semitones sharp, Org Bell 15). Programs 21-70 correct for it in Coarse and Fine, so they play in tune. Programs 1-20 do not: Glass House, Wind Glass, Bell Pad and Bent: Crystal are affected, among others. If you replace one of those waves with your own correctly pitched WAV, a program that corrects for it will be off by that amount: set the tone's Coarse back.
- The programs are written in `tools/make_bank.py`, which also measures and trims them.

Built and measured on the PC. 0.2.0 was installed and run on an MPC Key 61 (MPC OS 3.11.0.12) on 2026-12-17.

## Sound fix — 0.1.5 (no pop on repeated hits, centred programs)

- Hitting a note again while it still sounds (hard repeated hits, note repeat) no longer pops. The
  voice used to restart from zero mid-waveform; it now keeps its level, wave phase and filter and
  attacks from where it is.
- The factory programs no longer lean left. Their loudest tone was panned left, so most programs sat
  1-4 dB left (Night Brass 4.4 dB). Each program's pans now carry a measured trim that centres it
  (within 0.2 dB) and keeps its stereo spread. Projects saved with an older version keep their old pans
  until the program is reloaded.

## UI update — 0.1.4 (plain page names)

The pages carried the original workstation's own abbreviations, which only its owners read at a glance. They now use the names every synth uses:

| Was | Now |
|---|---|
| WG | OSC |
| TVF, TVF ENV | FILTER, FILTER ENV |
| TVA, TVA ENV | AMP, AMP ENV |
| FXM (slider) | Chop |

The filter chip on the BENT board is printed FILTER as well. Parameter ids, order, programs, Q-Link maps and sound are unchanged; only page names and the one display name changed. Older sections below still use the old names.

Built and checked on this PC 2026-12-14: `tools/build_all.py` (DSP tests, arm32/arm64, validator, host_sim 19/19, preset report PASS) and the OSC, FILTER ENV and BENT previews looked at. Installed on the Key 61 the same day (100 files verified, app restarted); not yet seen or heard there. Whether "FILTER ENV" fits the MPC's own tab button is unchecked.

## UI update — 0.1.3 (wave windows, drawn hardware)

- **Wave names.** A wave now shows as its name alone ("FAT Saw", not "3 FAT Saw"), on the slider's LCD, on the Q-Link display and in the overlay. On the WG page each tone also has a wave window above its sliders: the name in dot-matrix letters, the wave's number, family and kind (TABLE, LOOP or SHOT), and a small drawing of the built-in wave (one cycle of a wavetable, or the outline of a sample). Drag the window up or down to step through the waves; the WAVEFORM slider and its Q-Link do the same. The WG sliders are a little shorter to make room.
- **The drawing is of the built-in wave.** If you drop your own `003.wav` in, the window still shows the stand-in's shape. The families (SYNTH, DIGITAL, BASS, ...) are our own grouping of the list.
- **Look.** Brushed metal chassis, moulded end cheeks and screws, slider wells with depth, moulded ribbed caps with a shadow, backlit amber LCDs behind glass, switch caps with real LEDs, a red LED page number, the main LCD in dot-matrix letters, a small envelope drawing on the ENV title strips, and the Q-Link numbers printed under each group.
- Parameter ids, order, programs, Q-Link maps and sound are unchanged. Only the wave's value text changed.

Built and checked on this PC 2026-12-14: `tools/build_all.py` (DSP tests, arm32/arm64, validator 0 errors / 0 warnings, host_sim 19/19, preset report PASS), all page previews looked at, and the desktop editor rendered all nine tabs with the wave windows live. Installed on the Key 61 the same day, not yet seen or heard there. Whether dragging a wave window feels right on the touch screen is untested.

## UI update — 0.1.2 (slider pages)

Every workstation page is now a bank of tall black sliders, with a small amber LCD under each slider that shows its value. One page per panel section (WG, TVF, TVF ENV, TVA, TVA ENV, plus PALETTE, FX, SETUP); each shows tones A to D side by side as four groups of four sliders. Choice switches (filter mode, key mode, wave gain, reverb type) are stacked lamp buttons in the slider's place. The tone switches A to D stay in the header of every page. No encoders any more.

This breaks the house rule of vertical Q-Link columns on purpose, to stay close to the original: a group of four sliders is one Q-Link **row** (left to right = Q-Links 13 to 16 for the first group, then 9 to 12, 5 to 8 and 1 to 4), banked top row first. BENT keeps its board and its columns. Parameter ids, order, programs and sound are unchanged.

Built and checked on this PC 2026-12-13 (build_all: tests, arm32/arm64, validator, host_sim, preset report; the desktop editor rendered all nine tabs). Not yet seen, dragged or heard on the MPC.

## UI update — 0.1.1

The panel is redrawn with a grey chassis, black ribbed slider caps, black section strips, amber LCD and red switch lamps. All panel artwork is original. The keyboard is omitted to give the MPC's edit area to the controls.

Every screen bank runs **top to bottom**, matching the Key 61's four physical Q-Links. The PALETTE banks mirror the hardware's Level / Cutoff / Resonance / Attack palette targets, each with tones A–D down the column. TONE and ENV keep A–D as sub-pages under two function keys; there are still six function keys and twelve pages in total. The four tone switches are live buttons at a fixed position above every workstation page. Readouts have their own wide windows; wave names stay visible beside the encoder. Switches follow the continuous controls in their banks.

The BENT board has a graphite mask, a corrected four-fader copper motif and a relocated maker mark clear of the Q-Link frames. Parameter ids, order, defaults, factory programs, audio processing, uid and slug are unchanged. Program-mode Q-Links now follow the new PALETTE layout.

Verified on this Windows PC on 2026-12-13: `tools/build_all.py` (DSP tests, native, arm32, arm64, validator: 0 errors / 0 warnings, host_sim: 19/19, preset report: PASS). The Windows desktop editor rendered all twelve pages, none blank, and closed cleanly. An offscreen interaction check passed eighteen checks: all four header switches on every workstation page changed only their intended parameter; fader and encoder drags, filter/reverb choices and Bend worked and sent host automation. A separate UI audit confirmed unchanged parameter definitions and program names, all twelve vertical Q-Link maps, six function keys, 120-control coverage and all 108 wave names fitting their readouts. Clean and framed previews of every page were inspected. The Mac build, Ableton itself and the MPC hardware remain untested for 0.1.1.

## Waves

Slots 1–108 follow the published internal list (Syn Saw 1 through Wind Chime). With no files of your own, every slot is an original stand-in: wavetables for the synth and organ family, short PCM for basses, plucks, mallets, bells, keys and noise. They are not the factory recordings.

## CPU

A single note of Opening Stack is four partials plus chorus, delay and hall. A chord is up to sixteen. Pitch and filter coefficients update every eight samples, not every sample. Not measured on an MPC yet. On the PC that built it, a four-note chord took about 3.8% of one core (worst block about 7%) in the host simulator.

## Not done / not heard

- Tested on an MPC Key 61 (MPC OS 3.11.0.12) on 2026-12-17 with 0.2.0 and on 2026-12-30 with 0.2.2. Not tried on a 64-bit (Gen2) MPC or the MPC desktop software.
- 0.1.0 was installed on the Key 61 (internal drive) on 2026-12-13, but was not rescanned or heard. The 0.1.1 UI build was installed on the Key 61 on 2026-12-13 (not heard). 0.1.2 was never installed. 0.1.3 was installed on the Key 61 on 2026-12-14 (app restarted); not yet seen or heard. 0.1.4 was installed on the Key 61 on 2026-12-14 (app restarted); not yet seen or heard. 0.2.0 was installed on the Key 61 on 2026-12-16 (100 files verified, app restarted 2026-12-17); not yet heard.
- The sysex map is the published 384-byte exclusive layout. It may be the later model's layout rather than the original workstation's. Chop, wave gain and pan are not in that map, so a dump leaves those at 0 dB, centre, Chop off.
- Live sysex from a keyboard is ignored. Load a file.
- Tone3000 does not apply: this instrument makes the notes itself.

## Contact

Found a bug? Open an issue here with the plugin version, your MPC model and MPC OS version.
Anything else: [support@greasy.wtf](mailto:support@greasy.wtf). New releases and announcements:
[Discord](https://greasy.wtf/discord). Made something with it? We love being tagged:
[X @GreasyCratez](https://x.com/GreasyCratez) · [Instagram @greasy.wtf](https://instagram.com/greasy.wtf),
or post it in #show-and-tell on [Discord](https://greasy.wtf/discord).
All GreasyCratez plugins: [greasy.wtf/cratez](https://greasy.wtf/cratez) and [mpcplug.com](https://mpcplug.com).
The plugins are free. [Leave a tip](https://ko-fi.com/greazy).

## Licence

MIT. See [LICENSE](LICENSE). The fonts in `tools/fonts/` are OFL (Archivo Black, Barlow Semi Condensed, Montserrat, Sedgwick Ave). The dot-matrix letters on the LCDs are the common 5x7 character-display shapes, typed in by hand (`tools/pal_art.py`). The DSP is original, on top of the SDK's filters (`framework/dsp/svf.h`, `framework/dsp/biquad.h`).
