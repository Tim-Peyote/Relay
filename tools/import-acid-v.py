#!/usr/bin/env python3
"""Convert the six TB-303 panel controls from a local Acid V preset directory."""
import argparse
from pathlib import Path
import math
import re
import tempfile
import unicodedata

CONTROLS = ("Osc303_Waveform", "FilterEnv303_Cutoff", "Filter303_Resonance",
            "FilterEnv303_EnvMod", "FilterEnv303_Decay", "VCAEnv303_AccentAmt")
NUMBER = rb"([-+]?(?:[0-9]+\.?[0-9]*|\.[0-9]+)(?:[eE][-+]?[0-9]+)?)"
FIELDS = [re.compile(rb"(?:^| )" + str(len(key)).encode() + b" " + key.encode() +
                     b" " + NUMBER + rb"(?= )") for key in CONTROLS]


def panel(source):
    data = source.read_bytes()
    if not data.startswith(b"22 serialization::archive "):
        raise ValueError(f"{source.name}: unsupported preset format")
    values = []
    for key, field in zip(CONTROLS, FIELDS):
        hits = field.findall(data)
        if len(hits) != 1 or not 0 <= (value := float(hits[0])) <= 1:
            raise ValueError(f"{source.name}: invalid or missing {key}")
        values.append(value)
    return [1 if values[0] < .5 else 2, *(math.floor(100 * v + .5) for v in values[1:])]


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
        rows.append("\t".join([label, *map(str, panel(path))]))
    if not rows:
        parser.error("No presets found")
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        stage = Path(temp) / "banks"
        stage.mkdir()
        for start in range(0, len(rows), 64):
            path = stage / f"Acid V Panels {start//64+1:02}.303"
            path.write_text("TB303 PANEL 1\n" + "\n".join(rows[start:start+64]) + "\n", encoding="ascii")
        stage.rename(args.output)
    print(f"{len(rows)} panel settings converted. Pattern, modulation and effects stay in Acid V.")


if __name__ == "__main__":
    main()
