# Portable preview

Launch clips from the upper screen of an RG DS Plus while editing notes or shaping the mix below. On a single-screen handheld, the D-pad and face buttons can play all six master effects and take a second project into the mix. [Download the preview](https://github.com/Tim-Peyote/Relay/releases/tag/portable-021-alpha.2)

| Session and touch piano roll | Live controls on a square display |
| --- | --- |
| [![Relay Session above its touch piano roll](../preview/touch-piano-roll.png)](../preview/touch-piano-roll.png) | [![Relay Performance on a square display with Reverse slip held](../preview/square-performance.png)](../preview/square-performance.png) |

These frames come from the preview's SDL renderer at the target resolutions. [Hardware test status](devices.md)

## Play live

| Action | Controls |
| --- | --- |
| Open Performance or Decks | SELECT + R opens the FX pads. SELECT + L opens Decks. |
| Punch an effect during Session or a transition | On portable profiles, hold R and press ↑ Filter sweep, → Beat repeat, ↓ Tape brake, ← Reverse slip, X Echo throw or Y Grain scatter. Release the pad to return to the previous sound. A tap of R retains its navigation action. Brick Pro uses its existing quick-live button. |
| Launch or stop a clip | A launches the selected clip or restarts it from step one. SELECT + ↓ queues the selected track to stop on the grid. |
| Blend another project | On Decks, Y opens the project picker. Once the incoming deck is ready, use ←/→ for five-point moves or SELECT + ←/→ for single-point moves. A starts the timed fade. A mapped analog stick can ride the fader continuously. |
| Perform by touch | Touch a pad, drag X/Y to shape the effect, or drag the fader from its handle. Punch and Toggle are available. The fader engages where you pick it up. |

## Edit below the Session

Select a clip with the D-pad. The lower display follows the clip. Touch **Live FX** to play effects and **Notes** to return. The scene-launch column gives the lower screen to Performance.

- **Melodic and MIDI notes.** Tap an empty cell to write, tap a note to select, and drag its body to move it in time and pitch. Drag right from an empty cell to write a longer note or drag the right edge of an existing note to resize it. The velocity slider changes the selected voice of a chord. Delete and Undo are available on the lower display.
- **Pattern range.** Choose eight or sixteen steps per page. The step arrows navigate the clip's actual length, up to 64 steps. Octave buttons shift the pitch range.
- **Drums.** Kits use named voice lanes with additional pads where the kit provides them. Kick, Snare and Hi-hat instruments use one lane. In Free mode, touching a step with a different instrument family first switches the editor to its lanes.
- **Effects and instruments.** In an open EQ drag a band for frequency and gain, then adjust Q with its slider. Pin the EQ to keep shaping that insert while selecting other tracks above. Instrument, insert and return parameters expose their value and range below. Prev and Next select a parameter. Controls that open a bank or a file browser stay in the main editor.

## Mix and edit a synth on the lower display

Open Mixer and select a track. The lower display follows the channel with level, pan, four named send destinations, mute and solo. Pick a fader up at its current position. Moving to another channel releases the old gesture. The instrument envelope editor has three handles for attack, decay/sustain and release. SID Trio and Ladder Mono show the oscillator bank beside the parameter controls. [Mixer on both panels](../preview/touch-mixer.png)

## Language and updates

In a project, open **FILE** and scroll below **Display theme**. Choose **Language** for English or Russian. **Auto-check updates** controls a daily background check. **Check for updates** checks immediately on Wi-Fi. Both paths use the GitHub release for the installed package and firmware architecture. A preview accepts a newer preview or stable version. A stable build accepts stable releases.

Relay shows the available version. **A (Update)** downloads it and verifies its SHA-256 against the GitHub release asset. **B (Later)** returns to the project. During a set the automatic check only shows a notice. Open FILE to review the offer. A downloaded version starts on the next launch. If it fails before opening its interface and audio output, the next launch uses the last working version.

The updater stages program files, fonts, licenses and factory sounds in `.relay-updates/`. Projects, drafts, recordings, user samples, templates, presets, exported packs and settings stay in the application folder. Start Relay through its launcher for update activation. Builds up to 021 alpha 1 need a one-time manual installation of this updater. When upgrading an existing folder, copy `relay`, `relay-update`, `release.id`, `launch.sh`, `text.atlas`, `factory/` and `licenses/` from the package for that device. The top-level BananaOS port entry is `Relay.sh`.

## Install a preview

| Package | Where it runs |
| --- | --- |
| TRIMUI Brick Pro ZIP | For a separate install, extract the Relay folder into an empty directory on internal storage, e.g. `/mnt/UDISK/Apps/Relay-Preview`. Run its launcher. The folder contains its own projects, samples and settings. |
| RG DS Plus BananaOS archive | On BananaOS 0.6.0.1, extract both `Relay.sh` and the `Relay` directory under `/data/roms/ports`. Launch Relay from Ports. The launcher restores the lower panel and selects the firmware's stacked SDL driver. |
| Linux AArch64 or ARM hard-float archive | Choose the architecture of the firmware userland. Extract into a writable directory and run `./Relay/launch.sh`. These test builds need SDL2, ALSA and glibc. Menu integration and sound routing depend on the firmware. |

Run `./relay --device-info` from the program directory to print the chosen model, SDL displays, touch count and controller capabilities. For a firmware port with unusual wiring, the launcher can supply `RELAY_PROFILE`, `RELAY_SD_ROOT`, `RELAY_CONTROLLER_DB`, `RELAY_MAIN_DISPLAY` and `RELAY_TOUCH_DISPLAY`. The two display variables take SDL indices. The normal launcher uses automatic detection. [Device profiles](../src/handheld.c)

## Checks on the first portable preview

The Brick Pro run covers all 14 sound engines, 255 factory presets, six drum kits, sampler editing, two-deck transitions, master FX, microphone recording and ALSA MIDI loopback. The layout and gesture suite covers note placement and duration, chord velocity, moving and undoing, drum lanes, step-specific instruments, overlapping key/touch presses, fader pickup and EQ pinning. Physical touch accuracy, speaker routing, lid recovery and sustained performance on Anbernic hardware still need an on-device run.

| Check | Result |
| --- | --- |
| Brick audio comparison | All five diagnostic WAV files matched build 020 byte for byte. |
| Brick master Performance | 380 punch press/release events during background loading, automatic fade and manual return. Zero late render blocks out of 1,265. Maximum render time 5.83 ms. |
| Brick callback stress | On the shared ALSA output at 48 kHz and 512 frames, two of 2,100 blocks exceeded the 10.67 ms budget. Maximum 10.90 ms. In the separate Performance run, the longest command-to-first-callback interval was 74.88 ms. Physical button-to-speaker latency still needs measurement. |
| Project interchange | Migrated the bundled Liquid DnB file to RELAY017, then read and saved it through the production serializer on ARM64, ARM hard-float under emulation and ARM64 again. The three resulting files matched byte for byte. |
| RG DS Plus firmware | The packaged executable started with BananaOS 0.6.0.1 libraries under emulation and SDL dummy video/audio. The layout suite separately exercised two independent renderers and one combined window in each panel orientation. |

## Alpha 2 checks

The BananaOS AArch64 application ran on a Linux VM with the 0.6.0.1 firmware libraries. Tests exercised language persistence, the Update/Later actions, touch mixer and envelope gestures, the sound library, sampler, project round-trips and two-deck Performance. On all four package formats or targets, updater tests passed for a changed release, a damaged download, activation after a readiness signal and crash recovery. Test projects, templates, recordings, presets, samples and preferences remained byte-identical.

A clean install on a physical RG DS Plus put `Relay.sh` beside PortMaster in `/data/roms/ports`. The app and its factory content matched the published package after transfer. For a first installation over Wi-Fi, enable **Settings → Network → File sharing** in BananaOS, open its `banana` share on your computer and copy the extracted files into `roms/ports`. Open **Ports → Relay** on the handheld.

A test updater configured with the previous version number fetched this release from public GitHub after approval. The downloaded program started on the firmware libraries in a Linux VM. Checksums matched for the project, sample, recording, template, preset and settings before and after the first launch.

The accelerated `--setcheck` rendered a 30-minute set (86,400,000 stereo frames at 48 kHz), reopened saved projects and completed 30 deck transitions with the master recorder running. `--stage-soak` runs the same musical test against a real-time audio callback and needs about 350 MB of writable space. `--performancecheck` reports median and p95 punch latency plus separate maxima for lock wait, edit time and the next callback. Physical speaker latency and DS Plus touch alignment still require an on-device measurement.

### Publishing an update

Build the four Relay executables with their firmware SDKs. Set `RELAY_BUILD` in the source to the new version before building. Run `tools/package-release.py` with the release tag, an empty output directory and `--brick`, `--banana`, `--arm64`, `--armhf` binary paths. It builds static update helpers with Go and writes the four named archives plus SHA256SUMS.txt. Publish those files as GitHub release assets on the matching tag. Stable tags take the form `build-022` and preview tags `portable-022-alpha.1`.
