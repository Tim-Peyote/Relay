# Relay

A live sequencer for Linux handhelds. Build a set from clips and drum patterns, cue another project and crossfade into it while the first one plays.

**[Download Relay](https://github.com/Tim-Peyote/Relay/releases/tag/portable-021-alpha.19)** · [Quick start](docs/portable-preview.md#play-live) · [Hear the instruments](preview/instruments.wav)

[![Master Performance on the TRIMUI Brick Pro beside the RG DS Plus mixer and touch sends](preview/handheld-performance.png)](preview/handheld-performance.png)

*TRIMUI Brick Pro, left. RG DS Plus, both displays at right.*

- **Sequence.** 12 tracks, 24 scenes, independent 1–128-step clips, a step tracker and a polyphonic piano roll. Assign an instrument per track or per step.
- **Sound.** 27 engines and 359 Relay presets. Warp two imported tables in Prism WT or combine analog, harmonic, FM and wavetable layers in Alloy. Play seven-saw stacks on JP-8000, house organ on Club PCM, six-operator FM, SID and multisampled drum machines. The JP-8000 library includes 384 additional Roland programs. Load your own instrument banks and samples. [Supported instruments and bank formats](docs/portable-preview.md#hardware-program-banks).
- **Perform.** Punch in live FX, blend two projects and record the stereo master. Each track has an insert rack and four sends.

Open **Projects → Demos** to play six editable sets spanning acid techno, synthwave, darksynth, jungle, chiptune and organ house. Press **START** to hear the arrangement. The eight sections are editable. Hear the 303 switch from saw to pulse in Redline Ritual, or open Last Lift to play the organ bass and its short upper fifth. Local .rly arrangements in `projects/demos/` appear in the same list. [Last Lift · organ house](preview/demos/last-lift.m4a) · [Six-demo reel](preview/demo-reel.wav)

| FM patch editor | Sampler |
| --- | --- |
| [![Six-operator FM routing and preset browser](preview/fm-preset-bank.png)](preview/fm-preset-bank.png) | [![Sample waveform with editable slice markers](preview/sampler-slices.png)](preview/sampler-slices.png) |

## Install

Relay detects the handheld, screens and controls at startup. Projects move between devices with their samples.

| Handheld | Download |
| --- | --- |
| TRIMUI Brick Pro · stock Linux | [Brick app ZIP](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.19/Relay-021-alpha19-TRIMUI-Brick-Pro.zip) |
| Anbernic RG DS Plus · BananaOS | [Native Apps package](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.19/Relay-021-alpha19-BananaOS-Apps.tar.gz) |
| RG40XX H, RG CubeXX, RG35XX Plus · Linux preview | [AArch64](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.19/Relay-021-alpha19-Linux-aarch64.tar.gz) · [ARM hard-float](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.19/Relay-021-alpha19-Linux-armhf.tar.gz) · [Firmware requirements](docs/devices.md) |

[Install and update](docs/portable-preview.md#install-a-preview) · [Brick controls](docs/brick-pro.md) · [Руководство на русском](docs/brick-pro.ru.md) · [Stable Brick build 020](https://github.com/Tim-Peyote/Relay/releases/tag/build-020)
