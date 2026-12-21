# Portable preview

Launch clips from the upper screen of an RG DS Plus while editing notes or shaping the mix below. On a single-screen handheld, the D-pad and face buttons can play all six master effects and take a second project into the mix. [Download the preview](https://github.com/Tim-Peyote/Relay/releases/tag/portable-021-alpha.51)

| Session and touch piano roll | Live controls on a square display |
| --- | --- |
| [![Relay Session above its touch piano roll](../preview/touch-piano-roll.png)](../preview/touch-piano-roll.png) | [![Relay Performance on a square display with Reverse slip held](../preview/square-performance.png)](../preview/square-performance.png) |

These frames come from the preview's SDL renderer at the target resolutions. [Hardware test status](devices.md)

On Linux firmware without ALSA Sequencer, Relay also checks for raw MIDI ports every two seconds. Connect a class-compliant interface in USB host mode. This requires the firmware to expose a raw MIDI device. The fallback uses the first available input and output.

## Play live

| Action | Controls |
| --- | --- |
| Open Performance or Decks | SELECT + R opens the FX pads. SELECT + L opens Decks. In Session the clip menu also has **Two decks / transition**. |
| Punch an effect during Session or a transition | On portable profiles, hold R and press ↑ Filter sweep, → Beat repeat, ↓ Tape brake, ← Reverse slip, X Echo throw or Y Grain scatter. Release the pad to return to the previous sound. A tap of R retains its navigation action. Brick Pro uses its existing quick-live button. |
| Launch or stop a clip | A launches the selected clip or restarts it from step one. SELECT + ↓ queues the selected track to stop on the grid. |
| Blend another project | On Decks, press Y, choose a saved project or enter **Demos**, and confirm with A. ↑/↓ selects the timed fade length from 1 to 16 bars. Once the incoming deck is ready, use ←/→ for five-point moves or SELECT + ←/→ for single-point moves. A starts the timed fade. A mapped analog stick can ride the fader continuously. |
| Perform by touch | Touch a pad, drag X/Y to shape the effect, or drag the fader from its handle. Punch and Toggle are available. The fader engages where you pick it up. |

In Session, hold **SELECT** and press **Left** to mute the selected clip or **Right** to solo it. Press the same shortcut again to restore its previous state. A soloed clip loops while the arrangement advances. In Mixer, **X** mutes the selected track and **Y** solos it. Solo follows your selection when you solo a different track. Muting the soloed track ends its solo.

Press **A** in Mixer to cycle through level, pan and the sends that have an effect. On 640 × 480 and square displays the mixer shows two rows of six channels. Square screens also show all twelve send levels for the selected channel.

To restore the full mix, hold **SELECT** on its own for a moment and release it in Session or Mixer. This clears clip and track mutes and solos while playback continues. The clip menu and the DS Plus mixer also have a **Reset all M/S** button.

With a clip selected in Session, press **Y** for pattern actions. Open, stop, mute, solo, copy, paste, clear and length sit above the divider. Paste onto an occupied clip or clear a pattern to open the confirmation.

## Play the demo projects

Relay lists the bundled sessions alongside personal additions in `projects/demos/`. To remove an autosaved session, open **Live drafts**, select the draft, and press **X → A**. Confirmation deletes the draft file. Saved projects also use **X → A** from the project list. On RG DS Plus, select the draft and tap **Delete**. In **Projects → Demos**, **START** opens and plays the highlighted session from its first scene. **A** opens it stopped. To cue on deck B, select it with **A** in the deck B library. Save from **Project** to keep an editable copy. Both decks use the same catalog.

The preview includes editable arrangements of Confusion, Control, Show Me Love and The Logical Song with their sample dependencies. Control and Confusion lock the repeating riff to the drum phrase. Show Me Love uses M1 Organ 2. Its pickups can begin before a downbeat, and a delayed step keeps its programmed gate across the next step. The Logical Song pairs the JP-8000 lead with offbeat hats.

In **INST**, Analog, Wavetable and Vector WT have a velocity-sensitive filter envelope with depth, attack and decay. Drum Kit’s **Stick accent** changes the attack with velocity and **Kit drive** adds soft saturation. Chip’s **Pitch drop** and **Pitch fall time** shape electronic percussion and pitch-swept leads.

### Arrangement sources

| Session | Source and scope |
| --- | --- |
| Confusion | Pump Panel's Reconstruction Mix uses a vocoded refrain, TR-909 and TB-303. The Relay bass uses the holds, rests and octave changes from two hardware transcriptions, with their register and timing checked against the mix. [Tim Taylor interview](https://iumag.co.uk/tim-taylor-exclusive-interview/) · [First 303 transcription](https://djjondent.blogspot.com/2014/01/tb-303-new-order-confusion-blade-movie.html) · [Second 303 transcription](https://djjondent.blogspot.com/2020/04/famous-303-bassline-patterns-page-1.html) |
| Control | The reference is the 1994 Juno Reactor Instrumental. The guitar adaptation documents three figures: an intro, a chromatic main riff and a verse. Relay voices these electronically and follows the recording for section placement. [Label recording and credits](https://www.youtube.com/watch?v=Oawgws1Prl0) · [Tablature](https://www.guitartabs.cc/tabs/t/traci_lords/control_tab.html) |
| Show Me Love | StoneBridge identifies Korg M1 program 17, chorus strings and a Yamaha TX81Z intro. Relay plays the syncopated organ line with the M1 preload program Organ 2. The intro uses FM synthesis. The short MIDI reference covers part of the arrangement; the club recording supplies the longer structure. [StoneBridge interview](https://funktasy.com/exclusive-interviews/stonebridge/) · [Hit Trax MIDI reference](https://www.mididb.com/s-robin/show-me-love-midi/) |
| The Logical Song | The reference is Scooter's *Ramp!*. The longer fan sequence carries the melody and independent synth parts; the Hit Trax excerpt supplies a second check on the opening melody. The 143-bar session follows the recorded edit at 144 BPM. The JP-8000 Super Saw plays the lead. A quieter answering voice handles overlapping phrases, with chords and offbeat bass on separate tracks. [Scooter MIDI archive](https://www.scootertechno.ru/midi.htm) · [Hit Trax excerpt](https://www.mididb.com/scooter/the-logical-song-midi/) · [GEERDES score details](https://geerdes.media/apps/midifile/ramp-the-logical-song-scooter-21453.00.html) |

## Build a drum kit and an effects rack

**FX**, **Sends**, and **Master** show the active devices and a single **+ Add effect** row. Press **A** on that row to open the effect picker. Open any device and select **Remove effect** at the bottom of its controls. Each track and the master can hold 16 inserts. Sends can hold up to 12 shared stereo returns.

To set send levels, select **Track sends** in the track’s FX view. On Brick Pro, press **F2** to open it. On RG DS Plus, tap **Track sends** in the lower mixer. Each configured return has one level for the selected track. Press **A** on a return to open its effect controls. **Manage returns** opens the Sends rack. Saved projects keep their existing return assignments.

In **INST → Drum Kit → Kit model**, choose **User WAV** for a blank nine-pad kit. In **Drum voices**, select a pad, choose the soft or hard velocity layer and use **Assign WAV**. Set its split and choke group. Empty pads are silent. Save the finished instrument as a user preset. The dedicated Kick, Snare and Hi-hat instruments offer separate synthesis controls and a mixer strip when a single hit needs independent processing.

On the five hardware kits, **Voice path** selects recorded hits or machine processing. In Machine mode the 606 and 808 combine pitched resonators, metal oscillators and recorded attacks. The 909 combines synthesized shells with recorded cymbals. The 707 and Linn play PCM through different output and quantization stages. Individual WAV assignments take priority. These are Relay models.

**FX** edits the selected track. **MSTR** edits the stereo mix. Each rack offers 16 serial inserts. Select **+ Add effect** and press **A** to add a device. In its editor **Y** moves it to the next position with its settings. On the DS Plus the rack list pages on the touch screen. **Drive → Circuit** selects soft clip, diode pair or valve preamp. **Compressor → Circuit** selects clean VCA, fast FET or optical compression. Optical release slows after sustained peaks. Multi-head echo uses three taps and a filtered feedback path. The plate has an extra diffusion stage and chorus has two moving taps.

## Play a sample as grains

1. Open **INST → Granular → Source**. Choose a WAV with Left/Right or **Browse WAV**. Press **X** to hear the source at its root note.
2. To make a new take, use **Sample microphone** or choose **Record from** and **Resample audio**. The source can be the stereo master, a track or a return. **START** toggles transport during resampling. **A** saves a new WAV and assigns it to the patch. **B** cancels and leaves the previous source in place. In Sampler, saving a take turns off **Keyboard zones** so the new WAV plays immediately. Turn zones on again to restore the previous mappings. Recording requires an audio capture device exposed by the firmware.
3. In **Grains**, set the position and size, vary the scan speed independently from pitch, or freeze the scan and scatter grains around the playhead. Drift adds a different pitch offset to each new grain. The overlap control selects two, four or six simultaneous grains per voice.
4. Save the project to recall these edits. Keep the recorded WAV in the samples folder.

On DS Plus, touch the lower waveform to move through the trimmed region. The thin markers show the active grains. Drag the three sliders while holding a note. Tap **Freeze** to hold the scan position. Use **WAV**, **Mic** or **Resample** to change the source.

| MIDI CC | Granular control on the track's channel |
| --- | --- |
| 16 | Position within the region |
| 17 | Grain size |
| 18 | Scan speed, 0 to 200% |
| 19 | Scatter |
| 80 | Freeze at 64 or above, resume below 64 |

[![Granular source controls and touch waveform on DS Plus](../preview/granular.png)](../preview/granular.png)

## Hear the synths

[Compare the instruments on one MIDI phrase](../preview/voice-comparison.m4a). Each plays for two seconds at matched loudness with the track sends off. The opening twelve seconds move through SID Trio, TB-303, Minimoog D, JP-8000, Six / FM and Korg M1. JUNO-60 and JUNO-106 follow at 0:12 and 0:14.

Open **INST**, choose **Ladder Mono → Round ladder bass**, **Six / FM → Porcelain keys** or **Vector WT → Orbit pad**. X auditions a patch. Press SELECT once in a factory bank to hear its four **Classics**. Filter by role with subsequent presses. Use MENU to pin a favorite.

The 56 Classics are original Relay programs. Studio Tines uses three FM pairs with separate attack and velocity responses. Three VCO Solo detunes two saws against an octave pulse. Poly Brass 1-1 uses the Analog saw/pulse mix and a short brass swell. The drum kits have individual tune, decay and level settings for all nine pads. Design references include the [Yamaha DX7 retrospective](https://yamahasynth.com/learn/behind-the-synth/dx7-retrospective/), [Prophet-5 factory patch sheets](https://sequential.com/wp-content/uploads/2020/10/Original-Prophet-5-Patch-Sheets-1.1.pdf), [Minimoog Model D manual](https://api.moogmusic.com/sites/default/files/2022-11/Minimoog_Model_D_Manual.pdf) and [Roland TR-909 history](https://www.roland.com/uk/promos/roland_tr-909/).

In **Vector WT → Oscillators**, set **Osc A pitch** and **Osc B pitch** over two octaves in either direction. Fine tuning is in cents. Try **Rave Octaves** for an octave stack or **Reese Pair** for a bass with beating oscillators.

In **SID Trio → Counter melody**, one held key cycles through three pitches at 50 Hz. The three oscillators have independent pulse widths and share the PWM LFO. The TB-303 instrument has a dedicated resonant filter, slide and accent controls. Choose Rubber sequence for the square wave. In the step editor, **Accent** raises velocity above the accent threshold (104) and **Slide to next** extends the gate into the following note when legato is enabled. Accents open the filter and increase the level, and the filter envelope carries across a slide.

[Hear the 12-second dry recording](../preview/chip-acid-sampler.wav). The three four-second sections are level-matched for listening. Counter melody plays first. Dry acid starts at 0:04, with accents and slides at 0:06. The sampler plays a stereo WAV imported at 44.1 kHz from 0:08 and reverses individual slices at 0:10. External WAVs are copied to the sample library. The source view shows the filename, waveform and active region. Gate loops support optional zero-crossing alignment. Tune, loop endpoints, crossfade and stereo can be adjusted while a note is held.

In the [24-second dry comparison](../preview/voice-comparison.wav), the bass starts at 0:00, keys at 0:08 and pad at 0:16. Each phrase plays first from alpha 6, then from alpha 7. Both passes use the same MIDI notes, velocities and gates. Each excerpt is matched to −20 LUFS.

## Prism WT and Alloy

In **INST**, choose **Prism WT** for two importable tables. Each oscillator can play straight, bend phase, use phase modulation or change the balance of odd and even harmonics. In Odd / even mode, Detail at 50% preserves the original spectrum. **Alloy** lets you select Analog, Harmonic, Phase FM or Wavetable independently for layers A and B. Each instrument has twelve factory sounds.

Use **Oscillators** to set layer pitch, color, detail and balance. **Envelope** has separate bloom and decay controls for the layers. **Modulation** has bipolar layer motion, an LFO, cross modulation and two assignable routes. Route velocity, envelopes, LFO, mod wheel or pressure to a layer, the mix or the filter. **Source** imports tables A and B. Save a sound from the instrument's own preset browser. The project keeps its wave cycles and layer settings.

[Hear Prism WT and Alloy in a 25-second phrase](../preview/prism-and-alloy.m4a). Undertow Reese opens alone, Polar Ribbon joins on the third bar, Felt and Wire enters on the fifth and Glass Horizon on the seventh. All four parts play through the Relay mixer.

## Hardware program banks

In **INST**, highlight a synth and press **A** to open its front panel. Reopening the assigned instrument keeps your edits. Choose a section to adjust its controls. **Y** or the **Banks** row opens the instrument’s library. Choose **Instrument banks** for hardware programs, **Relay** for the built-in sounds or **User** for your saved sounds. **X** auditions the assigned patch from the bank selector. **B** returns to the section you were editing. Applied programs store their parameters in the project. Personal WAV sources must be present on each device that plays the project.

| Instrument in Relay | Program library |
| --- | --- |
| JP-8000 | Three original Roland expansion banks ship with Relay. Grab Bag, Techno 1 and Techno 2 each contain 128 programs. The seven-saw oscillator, oscillator sync, cross modulation, chorus and stereo patch delay respond to program data. The internal power-on ROM bank is a separate collection. |
| Korg M1 | 100 Programs from the Korg preload, including two-oscillator programs and drum maps. The 100 multi-timbral Combinations are not implemented. |
| Yamaha DX7 | ROM 1–4, sides A and B, 32 programs each. Six operators, 32 algorithms and velocity scaling. |
| D-50 LA | 64 original internal programs. Four partials, partial structures, pitch and level per tone, five-stage amplitude and filter envelopes. |
| JUNO-60 and JUNO-106 | JUNO-60 factory cassette banks A and B, 56 tones each. JUNO-106 SysEx banks A and B contain 128 slots. All 128 programs produced output in both registers tested on the Brick Pro. |
| Jupiter-8 | 64 tones from the factory data cassette. Original cassettes display the printed sound names. VCO-1 can hard-sync VCO-2. The VCO modulation switch routes the LFO and envelope to either or both oscillators. The filter follows the selected contour and slope. |
| JX-8P | Both 32-program ROM banks (64 total). All 32 parameter blocks from bank I matched an independent JX-8P SysEx dump byte for byte. |
| Prophet-5 and OB-6 | 200 Prophet-5 Rev4 programs and 500 OB-6 programs from the manufacturers’ restore banks. |
| Minimoog D | 25 Model D sound charts ship as editable oscillator, mixer, contour and filter settings. Open the charts with **R**. The original Model D stores sounds on paper. |
| TB-303 | Monophonic saw or square oscillator, resonant filter, accents and slides. Three offline banks hold 28 editable panel settings. Roland Manual contains the four sound examples on pages 34–35 of the original owner’s manual, with dial positions estimated from the drawings. Bass Panels and Acid Panels contain twelve Relay patches each. The original TB-303 stores note patterns. Loading a panel changes the sound and preserves the clip, its slides and its accents. [Roland TB-303 manual](https://cdn.roland.com/assets/media/pdf/TB-303_OM.pdf) |
| Drum Kit | TR-606, TR-707, TR-808, TR-909 and LinnDrum LM-2 kits use recordings of hardware hits. The 606 includes accent pairs, and the 808 includes different bass drum decays. [Recording credits and kit coverage](../app/licenses/Drum-recordings.txt) |

**Wave sources.** Programs marked **Relay waves** use original Relay waveforms. The M1 and D-50 models include an independently synthesized source library covering their internal oscillator and percussion selections. This makes the complete tested preload banks playable. To substitute personal samples, put 16-bit PCM WAVs in `banks/PCM/M1/NNN.wav`, `banks/PCM/M1-Drums/NNN.wav` or `banks/PCM/D-50/NNN.wav`. M1 oscillator and D-50 file numbers start at 000, M1 drum numbers at 001. WAV `smpl` metadata supplies the root key, fractional tuning and forward loop. Reopen Relay after adding WAVs. These synths approximate the hardware signal paths.

**Alpha 36 audio comparisons.** Measurements cover factory banks on a physical TRIMUI Brick Pro, same-note tests with five software instruments and published hardware recordings. [Read the results by instrument](instrument-measurements.md)

**Offline installers with personal banks.** Run `python3 tools/package-bank-edition.py RELEASE_DIRECTORY BANK_DIRECTORY OUTPUT_DIRECTORY` after packaging a release. Each resulting full installer contains the bank files under the corresponding instrument. A clean installation works offline. The checksum manifest lists every included bank.

**Acid V panels.** Convert a locally installed Acid V factory directory with `python3 tools/import-acid-v.py SOURCE NEW_DIRECTORY`. Copy the resulting `.303` files into `banks/TB-303/`. **INST → TB-303 → Banks → Instrument banks** opens the personal bank when installed. The factory browser also offers the original Relay panels. A loads the panel sound. X loads the sound and its first pattern cycle into an empty clip. The importer carries the six panel controls, sub oscillator, drive and wet mix. Imported patterns retain notes, rests, accents and slides at the Relay step rate. Acid V modulation, effect chains and sequencer clock modes can sound different.

**Personal banks.** Copy the original SysEx, MIDI or cassette WAV files into the app’s `banks` folder. Instrument subfolders are `DX7`, `M1`, `JUNO-60`, `JUNO-106`, `JX-8P`, `Jupiter-8`, `D-50`, `OB-6` and `Prophet-5`. For personal JP-8000 banks, open its **User** list and press **R**. The updater preserves this directory. The public download includes the three redistributable Roland JP-8000 expansions and the Model D panel settings. [Korg M1 preload](https://www.korg.com/us/support/download/software/1/139/3374/) · [Roland D-50 restore file](https://www.roland.com/us/support/by_product/all/general_apps_tools/24899a73-2733-4079-b91b-6f1015249f8b/) · [Roland cassette recordings](https://sunshine-jones.com/roland-factory-data-cassettes/) · [Model D sound charts](https://mphtower.net/minimoog-sound-charts-expanded/)

## Browse by touch on RG DS Plus

The lower display opens saved projects by name, tempo and clip count. Selecting a project with the D-pad shows its track-by-scene clip map above. Tap **Demos** for installed demo sessions or **New project** for Empty Session and your own templates. Use **Previous** and **Next** to page through larger collections. When replacing an edited set, tap the same choice again to confirm. The lower display also opens live drafts and deleted projects when those folders contain entries.

| Touch library | Application settings |
| --- | --- |
| [![Demo project library on the lower display](../preview/rg-ds-plus-project-library.png)](../preview/rg-ds-plus-project-library.png) | [![Japanese settings and the native language picker](../preview/rg-ds-plus-settings.png)](../preview/rg-ds-plus-settings.png) |

## Edit below the Session

Select a clip with the D-pad. The lower display follows the clip. Touch **Live FX** to play effects and **Notes** to return. The scene-launch column shows twelve track pads and a separate launch button. Tap a track to open its note grid. Use Select + R for live effects from any editor.

- **Melodic and MIDI notes.** Tap an empty cell to write, tap it again to remove just that pitch, hold it to select, and drag its body to move it in time and pitch. Drag right from an empty cell to write a longer note or drag the right edge of an existing note to resize it. The velocity slider changes the selected voice of a chord. Delete and Undo are available on the lower display.
- **Step editing.** Select a note in the piano roll or drum grid. Open **Step controls** for its velocity and the shared step timing, chance and repeats. Use **Tracker** for numerical entry in the same clip. Both actions are available below the DS Plus touch grid. **X** opens the tracker with buttons. **SELECT + Up** opens step controls on DS Plus and **MENU** opens them on Brick.
- **Pattern range.** The 8/16 control sets the grid zoom. Tap the clip header for the length picker or press the editor menu shortcut twice. Choose any length from 1 to 128. Left/right changes one step and L/R jumps between common lengths. Choose **Apply** to commit. Each track loops independently. Octave buttons shift the pitch range.
- **Drums.** Tap to add a hit and tap it again to remove it. Hits on other lanes at the same step survive. Hold a hit to select it for velocity editing. Kits use named voice lanes with additional pads where the kit provides them. Kick, Snare and Hi-hat instruments use one lane. In Free mode, touching a step with a different instrument family first switches the editor to its lanes.
- **Effects and instruments.** Highlight an insert or synth section above to open its touch controls below. Drag EQ nodes to set frequency and gain, then adjust Q. Pin an EQ to keep it on screen. Drive maps horizontal movement to gain and vertical movement to bias, with a separate mix or return-level fader. Curve Shaper lets you drag eight individual points and set depth. On DX7, the envelope graph edits the current operator or pitch envelope in four stages. Touch **Banks** in the synth editor to change sounds. [Drive on both displays](../preview/dual-drive.png).

## Sequence scenes

In **SEQ**, **X/Y** select a position. **Insert live scene** inserts the scene selected in Live after that position, initially for one bar. **Duplicate position** copies the scene and its bar count. **Move earlier/later** moves both together, including during playback. The list shows the bar range of each entry and marks the playing position. On DS Plus the lower screen selects positions and provides move, insert, duplicate and bar-length controls.

## Mix and edit a synth on the lower display

Open Mixer and select a track. The lower display follows the channel with level, pan, mute and solo. Tap **A–D**, **E–H** or **I–L** to reach any of the twelve sends. An empty return stays dim until you add an effect. Tap **Track sends** to edit the routing. Pick a fader up at its current position. Moving to another channel releases the old gesture. The instrument envelope editor has three handles for attack, decay/sustain and release. SID Trio and Ladder Mono show the oscillator bank beside the parameter controls. [Mixer on both panels](../preview/touch-mixer.png)

Factory instruments have independent output trims in **Instrument → Envelope → Output trim**. The half-dB control is saved with the project and with user presets. Earlier projects and user sounds keep their saved drum settings. A session with a remodeled drum saves as RELAY021 and a custom preset with that voice saves as RELAYPS7. Both open in alpha 10 and later. Other sessions continue to use RELAY019 or RELAY020 according to their factory IDs.

**Kick, Snare and Hi-hat.** Open the instrument's factory bank and move between sounds to hear a regular hit, a ghost and an accent. In the voice editor, **Drum model** selects the sound source. Use **Drum tune** for pitch and the instrument’s **Decay** for the tail. Kicks have a separate pitch sweep and beater tone. Snares have shell time and wire tone, with dedicated clap, rim, brush and gated models. Hats have independently tunable metal decay and tone, including pedal, ride and shaker models. A pedal hit closes an open hat on the same lane, including when a Free step selects another patch. [Hear the three dry patterns before and after the update](../preview/drums-before-after.wav). Each pair starts with alpha 9, then alpha 10, at matched loudness.

## Language and updates

**SET** opens Relay’s application settings from the main tab strip. Press **Select + Menu** (on RG DS Plus, **Select + F**) inside an instrument, piano roll or mixer to open Settings directly. **B** returns to the editor and selection you left. From Projects or New project, press **Select**. On DS Plus you can also tap **Settings** on the lower screen. The theme row shows Phosphor, Studio / Ivory and Midnight together. A project can keep playing while Settings is open.

**Interface** contains the theme and seven languages: English, Russian, Simplified Chinese, Korean, Japanese, Czech and French. The lower display previews the theme or offers language selection in each language’s own script. **Updates** contains the daily automatic check and **Check for updates**. Both use the GitHub release for your installed package and architecture. A preview accepts a newer preview or stable version. A stable build accepts stable releases.

Relay shows the available version. **A (Update)** downloads it and verifies its SHA-256 against the GitHub release asset. **B (Later)** returns to Settings. An automatic check during a set only shows a notice. From alpha 6 the confirmation opens a transfer view with byte counts, verification and extraction. Press B to continue working during installation. A downloaded version starts on the next launch. If it fails before opening its interface and audio output, the next launch uses the last working version.

On **021 alpha 2–4**, open **FILE → Check for updates** once to get this version.

The updater stages one candidate in `.relay-updates/`. A failed first boot falls back to the last working build on the next launch. Once the candidate has opened its audio and interface, a normal exit installs its verified files into the app folder and reclaims the stage and older runtimes. Exiting during an approved download waits for verification. A separate pending update is kept for the next launch. Projects, drafts, recordings, user samples, templates, presets, exported packs and settings stay in the application folder. Start Relay through its launcher for update activation. Builds up to 021 alpha 1 need a one-time manual installation of this updater. When upgrading an existing folder, copy `relay`, `relay-update`, `release.id`, `launch.sh`, `text.atlas`, `factory/` and `licenses/` from the package for that device. On BananaOS the entry lives in `store/tiles/Relay.sh`.

## Install a preview

The Brick, BananaOS Apps and Linux AArch64 packages carry the same Relay executable and launch script. At startup Relay reads the firmware's board identifier and queries SDL for screens, touch and controls. The 32-bit ARM hard-float package builds the same source for that ABI. Device-specific files register the application in the firmware menu.

| Package | Where it runs |
| --- | --- |
| TRIMUI Brick Pro ZIP | Extract `Relay/` to `/mnt/UDISK/Apps/` on internal storage. Open **Apps → Relay**. To update build 020, quit Relay and merge the program files listed above into your existing Relay folder. |
| RG DS Plus · BananaOS Apps | Merge the contents of the [Apps package](https://github.com/Tim-Peyote/Relay/releases/download/portable-021-alpha.51/Relay-021-alpha51-BananaOS-Apps.tar.gz) into the data partition or its `banana` network share. The program lives in `store/apps/Relay`, its launcher in `store/tiles/Relay.sh`. Open **Apps → Relay**. |
| Linux AArch64 or ARM hard-float archive | Choose the architecture of the firmware userland. Extract into a writable directory and run `./Relay/launch.sh`. These test builds need SDL2, ALSA and glibc. Menu integration and sound routing depend on the firmware. |

Run `./relay --device-info` from the program directory to print the chosen model, SDL displays, touch count and controller capabilities. For a firmware port with unusual wiring, the launcher can supply `RELAY_PROFILE`, `RELAY_SD_ROOT`, `RELAY_CONTROLLER_DB`, `RELAY_MAIN_DISPLAY` and `RELAY_TOUCH_DISPLAY`. The two display variables take SDL indices. The normal launcher uses automatic detection. [Device profiles](../src/handheld.c)

## Alpha 6 sound and compatibility checks

Relay’s `--levels` command plays each of the 255 factory programs at velocity 105 through a fresh project’s track, pan and master. It measures the stereo peak and the loudest 50 ms RMS window before browser-preview normalization. Across hi-hat presets the median RMS rose from −42.1 to −26.8 dBFS, snares from −35.3 to −23.5, and plucked strings from −37.6 to −24.2. The loudest individual peak in the new run was −6.54 dBFS. These are digital output levels. Speaker loudness also depends on the handheld’s volume and hardware.

The sequencing checks wrote and reopened a 97-step clip with a chord on its last step, then ran independent 127- and 128-step loops through their wrap points. A separate offline set on an ARM64 VM rendered 30 minutes at 48 kHz and completed 30 deck changes. Fourteen of 168,750 blocks took longer than the 512-frame audio budget in that run. Physical device latency remains a separate measurement.

The ARM hard-float binary ran with Debian’s 32-bit SDL and ALSA under emulation. The touch-layout suite, settings restart checks and playback of all 255 factory programs passed. A project saved on ARM64, reopened and saved on ARM hard-float, then reopened on ARM64 produced identical files on all three saves.

## Checks on the first portable preview

The Brick Pro run covers all 14 sound engines, 255 factory presets, six drum kits, sampler editing, two-deck transitions, master FX, microphone recording and ALSA MIDI loopback. The layout and gesture suite covers note placement and duration, chord velocity, moving and undoing, drum lanes, step-specific instruments, overlapping key/touch presses, fader pickup and EQ pinning. The RG DS Plus hardware results below cover input drivers, screen output and real-time playback. Physical touch accuracy, acoustic latency and lid recovery are still open.

| Check | Result |
| --- | --- |
| Brick audio comparison | All five diagnostic WAV files matched build 020 byte for byte. |
| Brick master Performance | 380 punch press/release events during background loading, automatic fade and manual return. Zero late render blocks out of 1,265. Maximum render time 5.83 ms. |
| Brick callback stress | On the shared ALSA output at 48 kHz and 512 frames, two of 2,100 blocks exceeded the 10.67 ms budget. Maximum 10.90 ms. In the separate Performance run, the longest command-to-first-callback interval was 74.88 ms. Physical button-to-speaker latency still needs measurement. |
| Project interchange | Migrated the bundled Liquid DnB file to RELAY017, then read and saved it through the production serializer on ARM64, ARM hard-float under emulation and ARM64 again. The three resulting files matched byte for byte. |
| RG DS Plus firmware | The packaged executable started with BananaOS 0.6.0.1 libraries under emulation and SDL dummy video/audio. The layout suite separately exercised two independent renderers and one combined window in each panel orientation. |

## Alpha 2 checks

The BananaOS AArch64 application ran on a Linux VM with the 0.6.0.1 firmware libraries. Tests exercised language persistence, the Update/Later actions, touch mixer and envelope gestures, the sound library, sampler, project round-trips and two-deck Performance. On all four package formats or targets, updater tests passed for a changed release, a damaged download, activation after a readiness signal and crash recovery. Test projects, templates, recordings, presets, samples and preferences remained byte-identical.

For Wi-Fi installation, turn on **Settings → Network → File sharing** in BananaOS and open its `banana` share on the computer. Copy the application, tile and cover into the matching folders, keeping other apps in place. If moving an alpha 2 installation, exit Relay and move its **whole** `roms/ports/Relay` directory to `store/apps/Relay` before updating the program files. Once the Apps tile works, remove the old `roms/ports/Relay.sh`. All personal projects, settings, templates and recordings move with the directory.

A test updater configured with the previous version number fetched this release from public GitHub after approval. The downloaded program started on the firmware libraries in a Linux VM. Checksums matched for the project, sample, recording, template, preset and settings before and after the first launch.

The accelerated `--setcheck` rendered a 30-minute set (86,400,000 stereo frames at 48 kHz), reopened saved projects and completed 30 deck transitions with the master recorder running. `--stage-soak` runs the same musical test against a real-time audio callback and needs about 350 MB of writable space. `--performancecheck` reports median and p95 punch latency plus separate maxima for lock wait, edit time and the next callback.

## Native RG DS Plus controls in alpha 3

The Apps tile leaves both panels active. The upper panel shows projects, Session or a mix overview. The lower panel offers project actions, the piano roll or drum grid, the mixer, EQ and live pads. In Projects, tap **Exit Relay** below. The confirmation can save an edited project or return to the session. Hold **Select** and press **Start** to reach it from an editor. The Back button goes up a level on a tap and opens the exit dialog on a hold. The firmware retains its volume, power and lid controls.

| Control on RG DS Plus | Action |
| --- | --- |
| D-pad and A / B | Move the selection, open it or go back. In Session, A launches the selected clip. |
| L / R and L2 / R2 | Change pages with the shoulders. The triggers select the previous or next track. |
| Analog stick | Shape the current Performance effect on X/Y, or ride the crossfader in Decks. |
| Start and Select | Start controls transport. Hold Select and press L for Decks, R for Performance, Y for Mixer, or Start for exit. |
| F and Back | F opens exit confirmation. Tap the separate Back button to return or hold it for 0.7 seconds to open exit. |

| Session and touch drum grid | Mixer and channel sends |
| --- | --- |
| [![Physical RG DS Plus Session and drum editor](../preview/rg-ds-plus-session.png)](../preview/rg-ds-plus-session.png) | [![Physical RG DS Plus mixer and touch channel](../preview/rg-ds-plus-mixer.png)](../preview/rg-ds-plus-mixer.png) |

These are the two active KMS framebuffers read from the RG DS Plus running BananaOS 0.6.0.1. DSI-2 and DSI-1 each scanned a separate 1024 × 768 framebuffer. Input events delivered through the handheld's gamepad, Goodix touchscreen and dedicated Back input exercised clip editing, the mixer, exit confirmation and return to BananaOS. The normal application opened ALSA at 48 kHz with a 512-frame buffer. The firmware did not expose an ALSA sequencer endpoint in this test.

In the 380-event Performance probe, time from the command to the first audio callback was 5.79 ms at the median, 9.50 ms at p95 and 10.24 ms at maximum. All 422 audio blocks in that probe met their render deadlines. The separate UI session reported 29,272 audio blocks, a worst render of 2.88 ms and zero render deadline misses. These timings end inside Relay. Acoustic latency requires a speaker measurement.

An isolated copy of the published alpha 2 updater on the handheld offered alpha 3, waited for approval, downloaded it from GitHub and activated it on the next launch. Checksums matched for the test project, preset, recording, sample, template and settings before and after the update.

The real-time 30-minute set on this RG DS Plus recorded 86,400,000 stereo frames at 48 kHz with 12 tracks and 30 deck transitions. All 168,750 render blocks met their 10.67 ms budget. The maximum was 9.369 ms and the master peak was 0.715. The test recorded the mix and sent silence to the speakers.

## Common runtime in alpha 4

The Brick, BananaOS Apps and Linux AArch64 archives contain byte-identical copies of `relay` and `launch.sh`. On a stock TRIMUI Brick Pro, opening the installed app from **Apps → Relay** detected the TG4040, one display and one controller, and opened Mali video and ALSA audio at 48 kHz with 512-frame buffers. Select + R opened Performance and Select + Start opened the exit dialog. A USB update from build 020 preserved the existing library and preferences. [Physical screen captures](../preview/handheld-performance.png)

## Publishing an update

Build Relay for AArch64 and ARM hard-float against their compatible SDL2 and ALSA SDKs. Set `RELAY_BUILD` in the source to the new version before building. Run `tools/package-release.py` with the release tag, an empty output directory and the `--aarch64` and `--armhf` binary paths. It builds static update helpers with Go and writes five archives plus SHA256SUMS.txt. The BananaOS Apps archive contains the shelf entry and art. The separate BananaOS RG DS Plus runtime archive lets existing updaters install the same executable. Publish those files as GitHub release assets on the matching tag. Use a temporary output directory and remove the local archives once their published SHA-256 digests match. Stable tags take the form `build-022` and preview tags `portable-022-alpha.1`.
