#!/usr/bin/env python3
"""Package Relay for GitHub Releases and the in-app updater."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import stat
import subprocess
import tarfile
import tempfile
import zipfile

def verify_demo_content(archive, prefix, expected):
    def check(files):
        if files != expected:
            missing = sorted(expected.keys() - files.keys())
            changed = sorted(name for name in files.keys() & expected.keys() if files[name] != expected[name])
            raise ValueError(f"{archive.name}: incomplete demo content (missing={missing}, changed={changed})")

    if archive.suffix == ".zip":
        with zipfile.ZipFile(archive) as package:
            check({name: hashlib.sha256(package.read(prefix + name)).digest()
                   for name in expected if prefix + name in package.namelist()})
    else:
        files = {}
        with tarfile.open(archive, "r|gz") as package:
            for member in package:
                if not member.isfile() or not member.name.startswith(prefix):
                    continue
                name = member.name[len(prefix):]
                if name in expected:
                    files[name] = hashlib.sha256(package.extractfile(member).read()).digest()
        check(files)


def verify_banana_archives(app_path, runtime_path, entry_script):
    with tarfile.open(app_path) as app, tarfile.open(runtime_path) as runtime:
        files = {f.name for f in runtime if f.isfile()}
        if not files or any(not name.startswith("Relay/") for name in files):
            raise ValueError("BananaOS updater archive needs a single Relay directory")
        tile = "store/tiles/Relay.sh"
        icon = "store/tiles/media/box/Relay.png"
        expected = {"store/apps/" + name for name in files} | {tile, icon}
        if {f.name for f in app if not f.isdir()} != expected:
            raise ValueError("BananaOS installation must contain the Apps tile, icon and application")
        for name in files:
            first = app.extractfile("store/apps/" + name).read()
            second = runtime.extractfile(name).read()
            if first != second:
                raise ValueError(f"BananaOS Apps and updater disagree on {name}")
        if app.extractfile(tile).read() != entry_script.read_bytes():
            raise ValueError("BananaOS Apps launcher does not match Relay")
        if app.extractfile(icon).read() != runtime.extractfile("Relay/icon.png").read():
            raise ValueError("BananaOS Apps icon does not match Relay")
        executables = (tile, "store/apps/Relay/relay", "store/apps/Relay/relay-update", "store/apps/Relay/launch.sh")
        for name in executables:
            if not app.getmember(name).mode & 0o111:
                raise ValueError(f"BananaOS cannot execute {name}")


root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("tag")
parser.add_argument("output", type=Path)
parser.add_argument("--aarch64", "--arm64", dest="arm64", type=Path, required=True)
parser.add_argument("--armhf", type=Path, required=True)
# Accept the old flags when they point to the common AArch64 application.
parser.add_argument("--brick", type=Path)
parser.add_argument("--banana", type=Path)
args = parser.parse_args()
for legacy in (args.brick, args.banana):
    if legacy and legacy.read_bytes() != args.arm64.read_bytes():
        parser.error("Brick and BananaOS must package the same --aarch64 executable")
stable = re.fullmatch(r"build-(\d{3,6})", args.tag)
preview = re.fullmatch(r"portable-(\d{3,6})-alpha\.(\d{1,5})", args.tag)
if not (stable or preview):
    parser.error("Expected build-NNN or portable-NNN-alpha.N")
version = stable[1] if stable else f"{preview[1]}-alpha.{preview[2]}"
prefix = f"Relay-build-{version}" if stable else f"Relay-{preview[1]}-alpha{preview[2]}"
out = args.output.resolve()
out.mkdir(parents=True, exist_ok=True)
if any(out.iterdir()):
    parser.error("Choose an empty output directory")
assets = {"brick": "TRIMUI-Brick-Pro.zip", "banana": "BananaOS-RG-DS-Plus.tar.gz",
          "arm64": "Linux-aarch64.tar.gz", "armhf": "Linux-armhf.tar.gz"}
factory = root / "app" / "factory"
sessions = sorted((factory / "sessions").glob("*.rly"))
required_demos = {"Confusion", "Control", "Show Me Love", "The Logical Song"}
found_demos = {path.stem for path in sessions}
if found_demos != required_demos:
    parser.error(f"Factory arrangement mismatch: missing={sorted(required_demos - found_demos)}, extra={sorted(found_demos - required_demos)}")
demo_files = sessions + sorted((factory / "session-samples").glob("*.wav"))
demo_hashes = {path.relative_to(root / "app").as_posix(): hashlib.sha256(path.read_bytes()).digest()
               for path in demo_files}
checksums = []
for platform, suffix in assets.items():
    binary = (args.armhf if platform == "armhf" else args.arm64).resolve()
    data = binary.read_bytes()
    machine = 40 if platform == "armhf" else 183
    if data[:4] != b"\x7fELF" or int.from_bytes(data[18:20], "little") != machine or ("Relay build " + version).encode() not in data:
        parser.error(f"Wrong executable or build number for {platform}")
    asset = out / (prefix + "-" + suffix)
    if platform == "brick":
        with tempfile.TemporaryDirectory() as work:
            stage = Path(work)
            subprocess.run([root / "tools/build-updater.sh", platform, args.tag, stage], check=True)
            tracked = subprocess.check_output(["git", "-C", root, "ls-files", "-z", "app"]).decode().split("\0")
            with zipfile.ZipFile(asset, "w", zipfile.ZIP_DEFLATED) as z:
                for path in filter(None, tracked):
                    name = path.removeprefix("app/")
                    src = binary if name == "relay" else stage / name if name in ("relay-update", "release.id") else root / path
                    mode = 0o755 if name in ("relay", "relay-update", "launch.sh") else 0o644
                    entry = zipfile.ZipInfo("Relay/" + name)
                    entry.create_system = 3
                    entry.external_attr = (stat.S_IFREG | mode) << 16
                    entry.compress_type = zipfile.ZIP_DEFLATED
                    z.writestr(entry, src.read_bytes())
    else:
        env = dict(os.environ, RELAY_TAG=args.tag, RELAY_PLATFORM=platform)
        subprocess.run([root / "tools/package-linux.sh", binary, asset] + (["banana-update"] if platform == "banana" else []), env=env, check=True)
    if platform == "banana":
        app = out / (prefix + "-BananaOS-Apps.tar.gz")
        subprocess.run([root / "tools/package-linux.sh", binary, app, "banana"], env=env, check=True)
        verify_banana_archives(app, asset, root / "ports/banana/Relay.sh")
        verify_demo_content(app, "store/apps/Relay/", demo_hashes)
        checksums.append(f"{hashlib.sha256(app.read_bytes()).hexdigest()}  {app.name}")
    verify_demo_content(asset, "Relay/", demo_hashes)
    checksums.append(f"{hashlib.sha256(asset.read_bytes()).hexdigest()}  {asset.name}")
(out / "SHA256SUMS.txt").write_text("\n".join(sorted(checksums, key=lambda x: x.split()[1])) + "\n")
