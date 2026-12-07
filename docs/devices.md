# Relay on other handhelds

Build 020 is the stable TRIMUI Brick Pro release. The portable preview shares its synths, effects, decks and song format. Relay reads the firmware's model identifiers, then queries SDL for display geometry, touch devices and game controllers. Unrecognized hardware uses the generic Linux profile. [Preview controls and packages](portable-preview.md) · [Firmware model file conventions](https://github.com/PortsMaster/PortMaster-GUI/blob/main/PortMaster/device_info.txt)

| Device | Preview behaviour | Verification |
| --- | --- | --- |
| TRIMUI Brick Pro | Original 1024 × 768 layout, raw controls and audio configuration | Physical Brick Pro, identified as TG4040. The stable install and the preview use separate test libraries. [Brick Pro guide](brick-pro.md) |
| Anbernic RG40XX H | Four visible Session tracks at 640 × 480, both sticks supported when mapped | ARM Linux builds, compact software-rendered layout. Physical input, audio and firmware launch pending. [Specifications](https://win.anbernic.com/product/439.html) |
| Anbernic RG CubeXX | Four tracks and eleven scene rows at 720 × 720, taller live pads and X/Y area | 720 × 720 software-rendered layout. Physical verification pending. [Specifications](https://win.anbernic.com/product/486.html) |
| Anbernic RG35XX Plus | Button-only FX access and fine deck fader control | Verified with input events and a compact software surface. Physical mapping and audio pending. [Specifications](https://anbernic.com/products/rg35xx-plus) |
| Anbernic RG DS Plus | Upper Session or mix overview. Lower touch piano roll, drum lanes, Performance, a mixer channel, EQ or a parameter editor. One-stick and D-pad controls. | Installed the published alpha 2 package in Ports on a physical RG DS Plus and verified the files over BananaOS file sharing. Tested separate, stacked and side-by-side SDL layouts in software with the 0.6.0.1 firmware libraries. Physical panels, stylus alignment, lid resume and audio latency pending. [Specifications](https://win.anbernic.com/product/763.html) · [Firmware panel implementation](https://github.com/JorreFog/BananaLinux/blob/v0.6.0.1/buildroot/patches/sdl2/0001-banana-panels.patch) |

One transport, audio callback and project serve both displays. Audio and project files retain the same engine IDs, step and chord data, instrument assignments and routing across profiles. Buttons and touch write to the same clip and parameter storage. On a smaller display the instrument, insert and return editors can focus on the selected parameter. Other pages currently keep their original four-to-three layout. [Rendering](../src/display.c) · [Touch input](../src/live_surface.c) · [Project format](../src/project.c)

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
