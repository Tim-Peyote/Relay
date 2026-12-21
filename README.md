# Relay

A live sequencer for Linux handhelds. Build a set from clips and drum patterns, cue another project and crossfade into it while the first one plays.

**[Download Relay](https://github.com/Tim-Peyote/Relay/releases/tag/portable-021-alpha.50)** · [Quick start](docs/portable-preview.md#play-live) · [Hear the instruments](preview/instruments.wav) · [Compare 23 instruments](preview/voice-comparison.m4a)

| Single-screen controls | RG DS Plus · both displays |
| --- | --- |
| [![All twelve mixer channels on RG40XX H](preview/compact-mixer.png)](preview/compact-mixer.png)<br>[![Live effects on a square display](preview/square-performance.png)](preview/square-performance.png) | [![Mixer and touch sends on RG DS Plus](preview/touch-mixer.png)](preview/touch-mixer.png) |

*Relay interface rendered at handheld resolutions.*

- **Sequence.** 12 tracks, 24 scenes, independent 1–128-step clips, a step tracker and a polyphonic piano roll. Assign an instrument per track or per step.
- **Sound.** 27 engines and 359 Relay presets. Warp two imported tables in Prism WT or combine analog, harmonic, FM and wavetable layers in Alloy. Play seven-saw stacks on JP-8000, house organ on Korg M1, six-operator FM, SID and multisampled drum machines. The JP-8000 library includes 384 additional Roland programs. Load your own instrument banks and samples. [Supported instruments and bank formats](docs/portable-preview.md#hardware-program-banks).
- **Sample.** [Record into Granular](docs/portable-preview.md#play-a-sample-as-grains) from a microphone, track, return or master. Scrub and freeze the sound with buttons, touch or MIDI.
- **Perform.** Punch in live FX, blend two projects and record the stereo master. Build each track or master rack with up to 16 inserts. Mix into up to 12 shared returns.

Open **Projects → Demos** and press **START** to play. The four editable sessions are *Confusion*, *Control*, *Show Me Love* and *The Logical Song*. [Hear four bars from each session rendered by Relay](preview/demo-sessions.m4a).

| FM patch editor | Sampler |
| --- | --- |
| [![Six-operator FM routing and preset browser](preview/fm-preset-bank.png)](preview/fm-preset-bank.png) | [![Sample waveform with editable slice markers](preview/sampler-slices.png)](preview/sampler-slices.png) |

## Install

Relay detects the handheld, screens and controls at startup. Projects move between devices with their samples.

| Handheld | Download |
| --- | --- |
| TRIMUI Brick Pro · stock Linux | [Brick app ZIP](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.50/Relay-021-alpha50-TRIMUI-Brick-Pro.zip) |
| Anbernic RG DS Plus · BananaOS | [Native Apps package](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.50/Relay-021-alpha50-BananaOS-Apps.tar.gz) |
| RG40XX H, RG CubeXX, RG35XX Plus · Linux preview | [AArch64](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.50/Relay-021-alpha50-Linux-aarch64.tar.gz) · [ARM hard-float](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.50/Relay-021-alpha50-Linux-armhf.tar.gz) · [Firmware requirements](docs/devices.md) |

[Install and update](docs/portable-preview.md#install-a-preview) · [Brick controls](docs/brick-pro.md) · [Руководство на русском](docs/brick-pro.ru.md) · [Stable Brick build 020](https://github.com/Tim-Peyote/Relay/releases/tag/build-020)
