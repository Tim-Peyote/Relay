#!/usr/bin/env python3
"""Build full offline installers containing an owner's instrument library."""
import argparse
import hashlib
from pathlib import Path
import tarfile
import tempfile
import zipfile


def digest(path):
    with path.open("rb") as source:
        return hashlib.file_digest(source, "sha256").hexdigest()


def build_installer(source, dest, files):
    if source.suffix == ".zip":
        with zipfile.ZipFile(source) as src, zipfile.ZipFile(dest, "x", zipfile.ZIP_DEFLATED) as out:
            for entry in src.infolist():
                out.writestr(entry, src.read(entry))
            for name, path in files.items():
                out.write(path, "Relay/banks/" + name)
        with zipfile.ZipFile(dest) as out:
            for name, path in files.items():
                if out.read("Relay/banks/" + name) != path.read_bytes():
                    raise ValueError(f"Bank mismatch: {name}")
    else:
        prefix = "store/apps/Relay/banks/" if source.name.endswith("-Apps.tar.gz") else "Relay/banks/"
        with tarfile.open(source) as src, tarfile.open(dest, "x:gz") as out:
            for entry in src:
                out.addfile(entry, src.extractfile(entry) if entry.isfile() else None)
            for name, path in files.items():
                out.add(path, prefix + name, recursive=False)
        with tarfile.open(dest) as out:
            for name, path in files.items():
                if out.extractfile(prefix + name).read() != path.read_bytes():
                    raise ValueError(f"Bank mismatch: {name}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("release", type=Path, help="directory produced by package-release.py")
    parser.add_argument("banks", type=Path, help="instrument directories containing the owner's bank files")
    parser.add_argument("output", type=Path, help="new directory for personal installers")
    args = parser.parse_args()
    files = {path.relative_to(args.banks).as_posix(): path for path in sorted(args.banks.rglob("*"))
             if path.is_file() and not path.is_symlink() and path.suffix.lower() in
             (".mid", ".midi", ".syx", ".sysex", ".wav", ".mdp", ".csv", ".303")
             and not any(part.startswith(".") for part in path.relative_to(args.banks).parts)}
    if not files or args.output.exists():
        parser.error("Supply a populated bank library and a new output directory")
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as temp:
        stage = Path(temp) / "edition"
        stage.mkdir()
        checks = []
        for line in (args.release / "SHA256SUMS.txt").read_text().splitlines():
            expected, name = line.split()
            if not name.endswith(("-Brick-Pro.zip", "-BananaOS-Apps.tar.gz", "-Linux-aarch64.tar.gz", "-Linux-armhf.tar.gz")):
                continue
            source = args.release / name
            if digest(source) != expected:
                raise ValueError(f"Installer mismatch: {name}")
            dest = stage / name.replace("Relay-", "Relay-With-Banks-", 1)
            build_installer(source, dest, files)
            checks.append(f"{digest(dest)}  {dest.name}")
        if len(checks) != 4:
            raise ValueError("Expected complete installers for all four targets")
        (stage / "SHA256SUMS.txt").write_text("\n".join(checks) + "\n")
        (stage / "BANKS.sha256").write_text("".join(f"{digest(path)}  {name}\n" for name, path in files.items()))
        stage.rename(args.output)


if __name__ == "__main__":
    main()
