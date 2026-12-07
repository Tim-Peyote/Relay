# Relay on other handhelds

Build 020 ships for TRIMUI Brick Pro. The Anbernic ports below are design targets. Each needs a firmware-specific package and an on-device audio, input and project-compatibility check before it appears as a download. [Released builds](../README.md#devices)

## Target hardware

| Device | Display and controls | First hardware test |
| --- | --- | --- |
| TRIMUI Brick Pro | Current single-screen layout and button map | Use build 020 as the reference for sound, project files and live shortcuts. [Brick Pro guide](brick-pro.md) |
| Anbernic RG40XX H | 4″ landscape, 640 × 480, H700, Linux | First port. Launch on stock firmware, establish audio output and exercise the compact 4:3 UI. [Specifications](https://win.anbernic.com/product/439.html) |
| Anbernic RG CubeXX | 3.95″ square, 720 × 720, H700, Linux | Give the clip grid extra rows and keep the selected instrument or effect visible below its list. [Specifications](https://win.anbernic.com/product/486.html) |
| Anbernic RG35XX Plus | 3.5″, 640 × 480, vertical body, D-pad and buttons | Check type size on the smaller panel and play a full set without an analog stick. [Specifications](https://anbernic.com/products/rg35xx-plus) |
| Anbernic RG DS Plus | Two 4.3″ 1024 × 768 panels, lower capacitive touchscreen with stylus support, one stick, RK3568, 1 GB, Linux | Prove two independent outputs, touch coordinates and lid resume on stock firmware before building the two-screen editor. [Specifications](https://win.anbernic.com/product/763.html) · [Manufacturer comparison](https://anbernic.com/en-es/blogs/news/rg-ds-plus-vs-rg-ds) |

## One engine and project format

- **Sound and time.** Keep both decks, the transport, synthesis, samples and effects shared across targets. Give each edit a deck, track, slot and parameter address. Draw both displays from one consistent state snapshot. Neither rendering nor the number of displays should advance the transport. Keep disk reads, waveform analysis and display updates outside the audio callback. Compare the output before changing any DSP. [Engine](../src/engine.c) · [Mixer](../src/mix.c) · [Decks](../src/decks.c)
- **Device boundaries.** The current app opens one SDL window, draws at 1024 × 768 and knows the TRIMUI storage paths. Extract screen geometry, input bindings, audio routing, sample roots and launcher packaging behind a device profile. Probe available devices at startup and keep mappings outside song files. Record the exact firmware revision and audio backend with each package. [Main loop](../src/main.c) · [Renderer](../src/display.c) · [Library](../src/library.c)
- **Shared controls.** Use one definition for each parameter's ID, units, range, step and smoothing. The list, encoder-style button edit and touch gesture all write the same value. Derive wave, envelope and EQ plots from the patch or coefficients in use. Every engine and effect must retain a complete parameter list on every screen. [Instrument controls](../src/control.c) · [Rack controls](../src/studio.c) · [Delay and reverb parameters](../src/time_fx.c)
- **Song portability.** Build 020 writes a checksummed binary structure identified by `RELAY017`. Compare layout, endianness and offsets for each target ABI, then round-trip existing songs and exported packs with user WAVs. Preserve engine IDs, step data, clip assignments, routing and user patches. Keep missing-file paths available for relinking. An unavailable mic or MIDI endpoint should leave the rest of the session playable. [Project format](../src/project.c)

## How the editor should feel

On **640 × 480**, Session follows the selected track through a window of columns. Mixer has a 12-channel overview and a focused channel strip. Opening an insert gives it the screen. Back returns to the same rack slot. On **720 × 720**, show the rack above its editor and use the extra vertical space for more scene rows or drum lanes. Both layouts keep the selected parameter, its owner and its value visible. A border or symbol distinguishes playing, queued and stopping clips in each theme.

For the **DS Plus**, put Session, both decks or mixer meters on top. The lower screen follows the selected object. For example, select the snare on the mixer, touch an EQ band and drag horizontally for frequency and vertically for gain. Display Hz and dB beside the point. Give Q its own one-finger control and let the D-pad nudge the value. Pin that EQ to keep it under the fingers while launching clips above. A pin identifies the deck, track and slot. Replacing the slot, unloading the deck, losing focus or closing the lid must end the gesture.

Make every musical action reachable with the D-pad, face buttons and menus, including **Stop playing clip** on a full track, the four sends and a manual crossfade. Analog sticks and touch add continuous control. Keep clip selection silent until the player launches it. Performance mode gives six direct FX triggers with Punch and Toggle. Release all held pads and momentary effects on focus loss. Keep UI navigation and performance shortcuts in distinct input contexts.

## Musical checks for every port

| Area | Exercise on each layout |
| --- | --- |
| Session, tracker and piano roll | Launch a scene, restart a filled clip and queue its stop while a neighbour plays. Edit 1-step and 64-step patterns, note length, velocity, microtiming, chance, ratchets and per-step patches in Free mode. Check drum lanes, undo and scene chaining. |
| Analog, Ladder Mono and SID Trio | Check oscillator levels and tuning, pulse width, filter and envelope displays. Play a sustained note while editing. Verify SID sync/ring modulation and Ladder mono legato/glide. |
| FM pair, Six / FM, Wavetable, Vector WT and Plucked string | Follow the FM algorithm to an operator envelope. Move a wavetable position, check unison width and audition the plucked decay. Save an edited user preset, reopen it on another device and compare pitch, envelope and stereo output. |
| Sampler and Granular | Navigate the waveform, move loop and slice markers, audition a break in Beat warp and resample a return. Check reverse, stereo, key zones, velocity layers and grain position from a portable project pack. |
| Drum kit, Kick, Snare and Hi-hat | Audition each factory kit including the 606, 707, 808, 909 and Linn families. Check soft/hard layers, open-hat choke, individual voices and custom WAV assignments. |
| Mixer, inserts and returns | Add, reorder, bypass and remove inserts. Send two tracks to the same return, mute and solo independently, then save and reopen the project. Label the source and destination together, e.g. “Snare → B Plate”. |
| EQ, dynamics and utility | Edit all four EQ bands, then compare the response to the rendered audio. Exercise compressor, gate, de-esser, limiter and sidechain sources where supported. Verify stereo width, polarity, gain reduction and master peak. |
| Time, modulation and sound design FX | Run the rack device catalogue across its supported slots. Compare delay divisions/feedback, reverb models/tails, chorus, flanger, phaser, tremolo, ring modulation, diffuser, drive, bit crushing, wavefolding, pitch shifting and Curve Shaper. |
| Live decks and master performance | Load an arbitrary saved project in mid-set, ride the fader manually and run a quantized transition. Punch and release all six FX during the handover. A failed incoming load must leave the outgoing deck playing. |
| Files, audio and MIDI | Start blank or from a template, save/recover/delete, export/import and exit. Exercise speakers, headphones, any capture input, available USB-MIDI in/out, hotplug and suspend. Report hardware-specific gaps per firmware. |

## When a device earns a release

1. **Establish the reference on Brick.** Record representative sessions, preset renders and routing checks. Compare deterministic audio with a documented tolerance. For noise and granular sources, compare tuning, spectrum, envelope, stereo image and tails. [Build 020 hardware test log (Russian)](../REVIEW.md)
2. **Bring up RG40XX H, then the square and button-only layouts.** Run the same workflows at 640 × 480, 720 × 720 and 1024 × 768, in dark and light themes. On RG DS Plus, separately demonstrate simultaneous touch editing and playback, independent panel output, correct touch coordinates at all four corners, lid close/open and audio recovery.
3. **Run the regression suite in a test library.** Use `--selftest`, `--soundcheck`, `--livecheck`, `--audiocheck`, `--performancecheck` and `--midicheck` with the appropriate endpoints. Exercise all 14 engines, 255 factory presets and eight starting setups including Empty Session. Round-trip a project with its WAVs from Brick to the candidate and back. [Diagnostic entry points](../src/main.c)
4. **Measure a 30-minute set on hardware.** Exercise 12 tracks, active returns, two decks, live edits and master recording. Report the negotiated sample rate and buffer size, callback p99 and maximum, missed deadlines, audible dropouts, peak memory and physical input-to-output latency. At 48 kHz, 512 frames allow 10.67 ms per block. The acceptance target is zero missed deadlines, dropped notes or stuck FX in the stated session. If the screen takes too long to render, reduce analyzer refresh before changing the audio engine.
5. **Install the release archive and test an upgrade.** Publish the exact model and firmware, install steps, results for optional I/O and a checksum. Confirm existing user projects, presets and samples survive the upgrade.
