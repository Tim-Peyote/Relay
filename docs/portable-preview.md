# Portable preview

Launch clips from the upper screen of an RG DS Plus while editing notes or shaping the mix below. On a single-screen handheld, the D-pad and face buttons can play all six master effects and take a second project into the mix. [Download the preview](https://github.com/Tim-Peyote/Relay/releases/tag/portable-021-alpha.1)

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

## Install a preview

| Package | Where it runs |
| --- | --- |
| TRIMUI Brick Pro ZIP | For a separate install, extract the Relay folder into an empty directory on internal storage, e.g. `/mnt/UDISK/Apps/Relay-Preview`. Run its launcher. The folder contains its own projects, samples and settings. |
| RG DS Plus BananaOS archive | On BananaOS 0.6.0.1, extract both `Relay.sh` and the `Relay` directory under `/data/roms/ports`. Launch Relay from Ports. The launcher restores the lower panel and selects the firmware's stacked SDL driver. |
| Linux AArch64 or ARM hard-float archive | Choose the architecture of the firmware userland. Extract into a writable directory and run `./Relay/launch.sh`. These test builds need SDL2, ALSA and glibc. Menu integration and sound routing depend on the firmware. |

Run `./relay --device-info` from the program directory to print the chosen model, SDL displays, touch count and controller capabilities. For a firmware port with unusual wiring, the launcher can supply `RELAY_PROFILE`, `RELAY_SD_ROOT`, `RELAY_CONTROLLER_DB`, `RELAY_MAIN_DISPLAY` and `RELAY_TOUCH_DISPLAY`. The two display variables take SDL indices. The normal launcher uses automatic detection. [Device profiles](../src/handheld.c)

## Checks in this build

The Brick Pro run covers all 14 sound engines, 255 factory presets, six drum kits, sampler editing, two-deck transitions, master FX, microphone recording and ALSA MIDI loopback. The layout and gesture suite covers note placement and duration, chord velocity, moving and undoing, drum lanes, step-specific instruments, overlapping key/touch presses, fader pickup and EQ pinning. Physical touch accuracy, speaker routing, lid recovery and sustained performance on Anbernic hardware still need an on-device run.

| Check | Result |
| --- | --- |
| Brick audio comparison | All five diagnostic WAV files matched build 020 byte for byte. |
| Brick master Performance | 380 punch press/release events during background loading, automatic fade and manual return. Zero late render blocks out of 1,265. Maximum render time 5.83 ms. |
| Brick callback stress | On the shared ALSA output at 48 kHz and 512 frames, two of 2,100 blocks exceeded the 10.67 ms budget. Maximum 10.90 ms. In the separate Performance run, the longest command-to-first-callback interval was 74.88 ms. Physical button-to-speaker latency still needs measurement. |
| Project interchange | Migrated the bundled Liquid DnB file to RELAY017, then read and saved it through the production serializer on ARM64, ARM hard-float under emulation and ARM64 again. The three resulting files matched byte for byte. |
| RG DS Plus firmware | The packaged executable started with BananaOS 0.6.0.1 libraries under emulation and SDL dummy video/audio. The layout suite separately exercised two independent renderers and one combined window in each panel orientation. |
