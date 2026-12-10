# Factory bank sound checks

Relay 021 alpha 36 played 2,081 programs in 28 installed banks on a TRIMUI Brick Pro. Every program produced finite audio on MIDI notes 48 and 72 at velocity 100. Individual reference tests below use the audio written by the console's sequencer and mixer. These digital recordings end before the headphone amplifier and speaker.

## Demo playback on the handheld

In alpha 39 the Brick Pro rendered all four complete factory sessions at 48 kHz. A clean Linux installation and an upgrade from earlier factory files produced identical WAVs for each session. In ten-second excerpts from the Brick and Linux renders, Confusion and Show Me Love matched bit for bit. Control and The Logical Song differed by at most one 16-bit quantization step. The [demo preview](../preview/demo-sessions.m4a) uses the Brick recordings.

For Show Me Love, bass and drum stems from the club recording supplied a common timing reference. The kick fell about 104 ms later than the previous transcription grid. The revised organ part moves the pickups earlier against Relay’s kick. Across ten two-bar passages, the mean correlation of the 43–140 Hz amplitude envelope with the reference bass stem rose from 0.20 to 0.61. This comparison includes the kick in the Relay mix and measures phrasing. The sequencer also preserves a delayed single note’s gate when the note crosses a step boundary.


A 60-second run of Show Me Love from bar 36 used the stock TRIMUI Apps launcher, the direct ALSA output and a 512-frame buffer. All 5,625 callbacks finished within their 10.67 ms budget. The mean was 2.11 ms and the slowest was 7.36 ms. No callback interval exceeded 16 ms. During the sampled portion the CPU ran at 816 MHz. To repeat the measurement with a visible session, pass `--profile-demo "Show Me Love" 36 60` to the launcher.

## Hardware recordings

Published performances provide an independent reference for the oscillator spectrum. The comparison uses segments where one sounding pitch accounts for most of the signal power. Keyboard velocity, filter movement, effects, and recording chains can differ. The measurements cover individual sounds and registers. Agreement for an entire bank requires additional reference recordings.

| Instrument | Programs played | Results and remaining differences |
| --- | ---: | --- |
| Korg M1 | 100 | Corrected the two bass keygroups of Organ 2. On sounding MIDI 31, the hardware recording's second and sixth harmonics measure +1.3 and −3.0 dB relative to the fundamental. The Brick now measures +1.3 and −3.0 dB, formerly −2.4 and −10.7 dB. The same source recording informed the correction. The piano and other modeled multisounds still differ. [Hardware recordings](https://www.synthmania.com/m1.htm) |
| Yamaha DX7 | 256 | E.PIANO 1 retains the keyed FM attack. Its higher harmonics decay differently from the hardware performance on MIDI 37. Four ROM sides also have matching software programs for single-note tests. [DX7 recordings](https://www.synthmania.com/dx7.htm) |
| Roland JUNO-60 | 112 | Violine came closer than Strings 1 in the sustained tones examined. In the Strings 1 sample the fourth harmonic was roughly 17 dB weaker on the console. [Hardware recordings](https://www.synthmania.com/juno-60.htm) |
| Roland JUNO-106 | 128 | The captured Flutes and Brass programs show markedly different results. Across harmonics 2–7, the median level difference was about 4 dB for Flutes and 20 dB for Brass in the selected notes. [Hardware recordings](https://www.synthmania.com/juno-106.htm) |
| Roland Jupiter-8 | 64 | Compared factory performances and all 64 software counterparts. The sync sweep and the timing of its harmonic movement remain priorities. [Hardware recordings](https://www.synthmania.com/jupiter-8.htm) |
| Roland JX-8P | 64 | Fixed the VCA gate switch, DCO envelope selection, mixer envelope and LFO waveform decoding. Sync 2 now combines sync and cross modulation. Soundtrack still has weaker even harmonics in the bass register than the hardware recording. [Roland MIDI implementation](https://cdn.roland.com/assets/media/pdf/JX-8P_OM.pdf) · [Hardware recording](https://www.synthmania.com/jx-8p.htm) |
| Roland D-50 | 64 | Compared eight factory voices at matched sounding pitches. Fantasia was closer to its recording than PCM E-Piano. Relay supplies synthesized PCM sources, and the difference is particularly audible in attack transients. [Hardware recordings](https://www.synthmania.com/d-50.htm) |
| Roland JP-8000 | 384 | Corrected Super Saw detune and center-to-side levels using measured panel curves. The check covers the seven-oscillator source. The public Super Saw recording uses a different performance from the TECH1 Super Saw Soup program. [Oscillator measurements](https://www.adamszabo.com/internet/adam_szabo_how_to_emulate_the_super_saw.pdf) · [Hardware recording](https://www.synthmania.com/jp-8000.htm) |
| Minimoog Model D | 25 | Isolated comparable notes for twelve sound charts in a hardware performance. The bowed and plucked bass charts came closer than Clarinet, Bassoon and Trombone in the upper harmonics. [Tom Rhea charts played on a Minimoog](https://www.youtube.com/watch?v=S_FKXtwqJoQ) |
| Oberheim OB-6 | 500 | Matched six programs using the performer's published factory slot numbers. Factory 532 and 986 came closer in the sampled tone than 522. [Direct hardware recording and slot list](https://www.youtube.com/watch?v=b5-5nruXnmI) |
| Sequential Prophet-5 | 200 | Corrected the coarse pitch scaling, oscillator B fine tuning and editor range. On MIDI 60, the dominant Brass peak moved from about 275 Hz to 131 Hz. The older hardware recording also supplies a comparison for Brass, Sync I and four other programs. Brass still differs in its overtones. [Sequential MIDI specification](https://sequential.com/wp-content/uploads/2021/03/Prophet-5-MIDI-Implementation-1.4.pdf) · [Rev. 3 recordings](https://www.synthmania.com/Prophet-5%20%28Rev.3%29.htm) |
| Roland TB-303 | 184 | Four published Roland panel examples, 24 Relay panels and 156 locally converted Acid V panels. Alpha 39 also imports sub oscillator, drive and one pass of the programmed sequence. The six-knob converter was used for the software comparisons below. Relay’s own effects and sequencer can produce different results. Hardware accent buildup and slide timing still require matched pattern captures. [Roland panel examples](https://cdn.roland.com/assets/media/pdf/TB-303_OM.pdf) · [Hardware accent example](https://tinyloops.com/tb303/sound_accent.html) |

## Controlled software comparisons

Each pair receives the same note, velocity 100, a 1.536-second gate and stereo capture at 48 kHz. The Arturia host processes a warm-up interval before note-on. DX7 V, Jun-6 V, Jup-8 V4 and Prophet-5 V use MIDI 60. Acid V uses MIDI 48 with the preset's sequencer and effects as supplied. The public installer includes the Acid V conversion tool. Personal converted banks stay on the owner's devices.

The spectral metric divides the 50–750 ms interval into eight frequency bands with boundaries at 125, 250, 500, 1,000, 2,000, 4,000 and 8,000 Hz. Channel powers are summed and each spectrum is normalized. Overlap is the sum of the smaller energy share in each band. Two different waveforms can share exactly the same band energies. The timing metric measures the first 4 ms frame reaching 80% of the loudest held frame. [Individual measurements](instrument-plugin-measurements.csv)

| Software reference | Comparable programs | Median band-energy overlap | Median absolute difference in time to 80% |
| --- | ---: | ---: | ---: |
| DX7 V | 128 | 92.5% | 4 ms |
| Jun-6 V | 56 | 74.8% | 8 ms |
| Jup-8 V4 | 64 | 53.1% | 98 ms |
| Prophet-5 V | 37 | 75.5% | 16 ms |
| Acid V | 155 | 61.5% | 116 ms |

Of the 444 pairs recorded, three Prophet slots have different factory titles or programs in the two editions. Acid V's *Less Is More* provided insufficient signal in the measurement window. Those four are excluded from the table. Biggest remaining differences in the controlled test are Jupiter-8 envelope timing and Acid V performance presets. The M1 and D-50 also need more matched hardware attacks across registers and velocities.

To check another note, render it with `./relay --check-bank "banks/DX7/ROM 1 A.syx" 10 60`. The final two arguments select a zero-based program row and MIDI key. For a sustained tone with a known sounding pitch, compare its first seven harmonics with a 16-bit PCM reference using `python3 tools/compare-program-audio.py relay.wav reference.wav --note 60 --relay-start 0.2 --reference-start 0.2`. The comparison script requires NumPy. Choose offsets inside the same part of both notes.
