# Relay on TRIMUI Brick Pro

**Projects → Demos** includes four factory arrangements: *Confusion*, *Control*, *Show Me Love* and *The Logical Song*. Press **START** to play. **New project** offers an empty session and your saved templates.

In the piano roll or drum grid, select a note and press **MENU** to edit that step's velocity, gate, chance, repeats and timing. **X** opens the optional **Tracker** view of the same pattern. **SELECT** cycles through a chord's notes. **B** returns to the roll after leaving edit mode. Drum kits show pad names and the sliced sampler shows slice numbers. On the DS Plus, tap **Step controls** or **Tracker** below the grid. The button shortcut for step controls on this model is **SELECT + Up**.

**SEQ** arranges scenes across tracks. For example, set scene 1 to four bars and scene 2 to eight, then enable **Song chain** to play them in order.

[Install the current portable preview](portable-preview.md#install-a-preview) · [Check for an update in Relay](portable-preview.md#language-and-updates)

## Install stable build 020

1. Download the ZIP from the [build 020 release](https://github.com/Tim-Peyote/Relay/releases/tag/build-020). Extract it and copy the **Relay** folder to `/mnt/UDISK/Apps/` on internal storage. The launcher should be at `/mnt/UDISK/Apps/Relay/launch.sh`.
2. When updating, quit Relay, back up its folder and merge the new files into it. Keep your projects, samples, recordings, templates and user presets. If the copy loses executable permissions, run `chmod +x /mnt/UDISK/Apps/Relay/launch.sh /mnt/UDISK/Apps/Relay/relay` on the console.
3. Open **Apps → Relay**. The Projects screen shows the build number. Choose **New project → Empty Session** for a blank project, or pick a factory template for instruments and sends with empty patterns. Your saved setups live under **My templates**.

To verify the download on macOS, put the release's **SHA256SUMS.txt** beside the ZIP and run `shasum -a 256 -c SHA256SUMS.txt`.

### Curve shaper

Open **FX → + Add effect → Curve shaper** on a bass or pad. The **Preset** row starts on **Pump**. Press **A** to browse the 14 shapes, or use left and right on the row to hear each one as the song plays. **Depth** controls the strength and **Cycle** sets the musical duration.

**Filter wobble** opens and closes a low-pass filter, **Auto pan** moves the sound between speakers, and **Beat repeat** catches the preceding sixteenth note. Add another Curve shaper slot to combine movements with independent curves and rates. The same presets are available on sends and the master bus.

## Make a loop

1. Choose **New project → Deep House**. In Session, select a clip on the FM keys track and press **X**. Use the D-pad to choose a pitch and step. Press **A** to add a note. Add more pitches in that column for a chord. On a drum track the same editor opens a drum grid.
2. Press **MENU** twice to set 1–128 steps. Press **A** to apply. In the editor, **X** switches to the numerical tracker. **SELECT + X** undoes a clip edit.
3. Return to Session. **START** controls the transport. **A** on a filled cell launches the clip from step one, including when you press it again. **SELECT + ↓** queues a stop for that track at the next grid boundary. The **STOP** flag shows which track is waiting. **A** in the scene column launches the row.
4. Open **Y** in Session to change the track name, instrument or color. In Track mode clips share the track instrument. Free mode lets steps select their own patch.

![Session showing a queued clip stop](../preview/clip-stop.png)

## Instruments and sampling

In **INST**, choose an engine and open its editor. **Factory** and **User** belong to that engine. Choose a factory sound, edit its parameters and save a variation in its user bank. Six / FM exposes operator routing and envelopes. Vector WT lets you shape the wavetable position, unison width and modulation. SID Trio gives you three oscillators. Each Drum kit voice has its own pitch, decay and level.

- **Import a WAV.** Choose **Session → Y → Load WAV on track** or browse from inside Sampler. In the WAV browser **X** switches between internal storage and the SD card. In Free mode the clip receives the selected patch.
- **Chop a break.** In **Sampler → Source**, select **Beat warp**, enter the number of beats, then use **Slice grid** and **Detect attacks**. For a two-bar loop in 4/4, set **Loop beats** to **8**.
- **Build a kit.** In **Drum kit → Drum voices**, choose the pad, select **Velocity layer → Soft / Hard → Assign WAV** and set the split. Sampler also supports nine keyboard zones with two velocity layers each.
- **Record or resample.** In **Sampler → Source**, choose **Sample microphone** or use **Record from** and **Resample audio** to capture the master, a track or a return. **A** keeps the take and assigns it to the patch. **B** cancels.

## Mix and perform

| Task | Brick Pro controls |
| --- | --- |
| Balance a channel | **F1** opens Mixer. **← / →** select a channel, **A** cycles through Level, Pan and configured sends A–L, **↑ / ↓** change the value. **X** mutes and **Y** solos. |
| Add an insert | Open **Track FX** or **Master**, select a slot with **A**, open **Device** and confirm the effect. Select a parameter with **↑ / ↓** and adjust with **← / →**. **B** returns to the rack. |
| Share a reverb | In **Sends**, load Reverb on a return. Use **X / Y** to choose a source track, **Send from track** for the amount and **Return level** for the bus. **F2** jumps to the selected track's send levels. |
| Play master FX | In Session, **SELECT + R** opens Performance. **↑** filter, **→** beat repeat, **↓** tape brake, **←** reverse slip, **X** echo throw, **Y** grain scatter. **SELECT** switches Toggle/Punch. In Punch mode release the button to lift the effect. |
| Cue the next project | In Session press **B**, select a saved project and press **Y** to cue deck B. In Transition, select 1–16 bars and press **A**, or use **← / →** to ride the fader. **SELECT + L** opens Transition from Session. |

## Save, record and connect

- **Projects and templates.** Save your song from Project. **Save as template** stores the instruments, mixer, effects, sends and tempo for a new empty session. In Projects, **X** on a saved song opens the delete dialog. Confirm with **A** to delete it permanently.
- **Take a project with you.** **Export project pack** writes a `.relay` folder into `exchange/` with the project and its referenced WAVs. Copy the entire folder and open it with **Import project pack**. **Record master WAV → Finish WAV take** writes a 48 kHz, 16-bit stereo file in `recordings/`.
- **External control.** The **Relay / Session** ALSA MIDI port receives notes on channels 1–12, one per track. CC7 controls level, CC10 pan, CC91 Send B and CC93 Send A. In **Master → Audio / MIDI**, choose the mic track and gain to monitor through that track's rack and sends.
- **Leave the app.** Choose **Exit Relay** in Projects or hold **SELECT** and press **START**. When there are unsaved changes, **A** saves and exits, **B** returns to the session and **X** discards the changes.

## Build from source

The Brick Pro build uses Zig 0.13, SDL2 and ALSA. Set `SDL_INCLUDE` to the SDL2 header directory, `ALSA_INCLUDE` to the stock SDK's `usr/include` and `TRIMUI_LIB` to the directory containing the target's `libSDL2.so` and `libasound.so`. Set `ZIG` if Zig is outside your PATH. Run `./build.sh` from the repository root. The resulting ARM64 executable is `app/relay`; the contents of `app/` form the installable folder.

[Brick Pro hardware test log (Russian)](../REVIEW.md) · [Full build 020 reference (Russian)](brick-pro.ru.md) · [Third-party notices](../app/licenses)
