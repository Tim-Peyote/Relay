#!/usr/bin/env python3
"""Convert local Acid V sounds and editable step sequences into Relay TB-303 banks."""
import argparse
from pathlib import Path
import math
import re
import tempfile
import unicodedata

CONTROLS = ("Osc303_Waveform", "FilterEnv303_Cutoff", "Filter303_Resonance",
            "FilterEnv303_EnvMod", "FilterEnv303_Decay", "VCAEnv303_AccentAmt")
NUMBER = rb"([-+]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][-+]?[0-9]+)?)"


def settings(source):
    data = source.read_bytes()
    if not data.startswith(b"22 serialization::archive "):
        raise ValueError(f"{source.name}: unsupported preset format")
    fields = {key.decode(): float(value) for key, value in re.findall(
        rb"(?:^| )\d+ ([A-Za-z][A-Za-z0-9_]+) " + NUMBER + rb"(?= )", data)}

    def unit(key):
        value = fields.get(key)
        if value is None or not 0 <= value <= 1:
            raise ValueError(f"{source.name}: invalid or missing {key}")
        return value

    def scaled(key, maximum):
        return math.floor(maximum * unit(key) + .5)

    panel = [1 if unit(CONTROLS[0]) < .5 else 2, *(scaled(k, 100) for k in CONTROLS[1:])]
    panel += [scaled("Osc303_SubOsc_Waveform", 2), scaled("Osc303_SubOsc_Octave", 2),
              scaled("Osc303_SubOsc_Volume", 100), scaled("Distortion_Disto_Drive", 100),
              scaled("Distortion_DryWet", 100)]
    # Store a single pass in programmed order. The editor can then transpose
    # notes, change gate lengths and move accents like any other Relay clip.
    length = 1 + scaled("Sequencer_SeqLength", 63)
    global_octave = scaled("Sequencer_GlobalOctaveShift", 3) - 1
    gate = max(1, scaled("Sequencer_GateLength", 100))
    pattern = bytearray()
    for i in range(length):
        def step(lane):
            period = length
            if unit("Sequencer_PolyMetryOn") >= .5 and lane in ("Pitch", "Octave", "Slide", "Velocity"):
                control = "Accent" if lane == "Velocity" else lane
                period = 1 + scaled("Sequencer_PolyMetrySeqLength" + control, 15)
            return "Sequencer_ArpSeq_" + lane + str(1 + i % period)
        note = 48 + scaled(step("Pitch"), 12) + 12 * (global_octave + scaled(step("Octave"), 3) - 1)
        if unit(step("State")) < .5:
            note = 0
        pattern.extend([note, 118 if unit(step("Velocity")) >= .5 else 84,
                        101 if unit(step("Slide")) >= .5 else gate])
    return [*map(str, panel), pattern.hex()]


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path, help="directory containing individual Acid V presets")
    parser.add_argument("output", type=Path, help="new directory for the converted panel banks")
    args = parser.parse_args()
    if args.output.exists() or not args.source.is_dir():
        parser.error("Choose an existing preset directory and a new output directory")
    rows = []
    used = set()
    for path in sorted(args.source.iterdir(), key=lambda p: p.name.casefold()):
        if not path.is_file() or path.name.startswith("."):
            continue
        name = unicodedata.normalize("NFKD", path.name).encode("ascii", "ignore").decode()
        base = " ".join(name.split())[:23] or "Acid panel"
        label = base
        suffix = 2
        while label.casefold() in used:
            tag = f" {suffix}"
            label = base[:23-len(tag)] + tag
            suffix += 1
        used.add(label.casefold())
        rows.append("\t".join([label, *settings(path)]))
    if not rows:
        parser.error("No presets found")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        stage = Path(temp) / "banks"
        stage.mkdir()
        for start in range(0, len(rows), 64):
            path = stage / f"Acid V Panels {start//64+1:02}.303"
            path.write_text("TB303 PANEL 2\n" + "\n".join(rows[start:start+64]) + "\n", encoding="ascii")
        stage.rename(args.output)
    print(f"{len(rows)} sounds and first-pass sequences converted.")


if __name__ == "__main__":
    main()
