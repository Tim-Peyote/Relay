# Device support

Relay uses one codebase for its sequencer, audio engine and interface. The Brick Pro, RG DS Plus and generic AArch64 packages ship the same application binary. Relay reads the firmware's model identifiers, then queries SDL for display geometry, touch devices and game controllers. Unrecognized hardware uses the generic Linux profile. [Preview controls and packages](portable-preview.md) · [Firmware model file conventions](https://github.com/PortsMaster/PortMaster-GUI/blob/main/PortMaster/device_info.txt)

| Device | Preview behaviour | Verification |
| --- | --- | --- |
| TRIMUI Brick Pro | Original 1024 × 768 layout, raw controls and audio configuration | Physical Brick Pro, identified by its TG4040 board identifier. [Brick Pro guide](brick-pro.md) |
| Anbernic RG DS Plus | Upper Session or mix overview. Lower touch piano roll, drum lanes, Performance, a mixer channel, EQ or a parameter editor. One-stick and D-pad controls. | On BananaOS 0.6.0.1, the Apps tile opens both 1024 × 768 panels. Read both active KMS framebuffers and checked Session, clip editing, Mixer and exit using the physical input drivers. Lid resume and speaker latency need further testing. [Specifications](https://win.anbernic.com/product/763.html) · [Firmware panel implementation](https://github.com/JorreFog/BananaLinux/blob/v0.6.0.1/buildroot/patches/sdl2/0001-banana-panels.patch) |
| Anbernic RG40XX H | Four visible Session tracks at 640 × 480, both sticks supported when mapped | ARM Linux builds, compact software-rendered layout. Physical input, audio and firmware launch pending. [Specifications](https://win.anbernic.com/product/439.html) |
| Anbernic RG CubeXX | Four tracks and eleven scene rows at 720 × 720, taller live pads and X/Y area | 720 × 720 software-rendered layout. Physical verification pending. [Specifications](https://win.anbernic.com/product/486.html) |
| Anbernic RG35XX Plus | Button-only FX access and fine deck fader control | Verified with input events and a compact software surface. Physical mapping and audio pending. [Specifications](https://anbernic.com/products/rg35xx-plus) |

One transport, audio callback and project serve both displays. Audio and project files retain the same engine IDs, step and chord data, instrument assignments and routing across profiles. Buttons and touch write to the same clip and parameter storage. On a smaller display the instrument, insert and return editors can focus on the selected parameter. Other pages currently keep their original four-to-three layout. [Rendering](../src/display.c) · [Touch input](../src/live_surface.c) · [Project format](../src/project.c)

## What to verify on a new handheld

- Launch a clip, stop it on the grid, edit a chord and a drum lane, then save and reopen the project with its WAVs. Check controls, focus and gestures at the display’s native resolution.
- Run `--selftest`, `--soundcheck`, `--livecheck`, `--audiocheck`, `--performancecheck` and `--midicheck` in a test library. Exercise the instrument bank, inserts, sends, deck transitions and live FX. Test speakers, headphones, capture, external MIDI and suspend on the device.
- Run `--stage-soak` on the real audio device with room for a 350 MB stereo recording. Report the negotiated buffer, maximum render time and missed deadlines over the 30-minute set. Measure physical control-to-speaker latency separately.
- Install a release over an existing library. Verify projects, recordings, presets, samples, templates and settings, then confirm normal launch and exit through the firmware menu.

[Diagnostic commands](../src/main.c) · [Device test results](portable-preview.md#native-rg-ds-plus-controls-in-alpha-3) · [Build 020 hardware log in Russian](../REVIEW.md)
