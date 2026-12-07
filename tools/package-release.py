#!/usr/bin/env python3
"""Package the four Relay binaries for GitHub Releases and the in-app updater."""
import argparse
import hashlib
import os
from pathlib import Path
import re
import stat
import subprocess
import tempfile
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("tag")
parser.add_argument("output", type=Path)
for platform in ("brick", "banana", "arm64", "armhf"):
    parser.add_argument("--" + platform, type=Path, required=True)
args = parser.parse_args()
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
checksums = []
for platform, suffix in assets.items():
    binary = getattr(args, platform).resolve()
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
        checksums.append(f"{hashlib.sha256(app.read_bytes()).hexdigest()}  {app.name}")
    checksums.append(f"{hashlib.sha256(asset.read_bytes()).hexdigest()}  {asset.name}")
(out / "SHA256SUMS.txt").write_text("\n".join(sorted(checksums, key=lambda x: x.split()[1])) + "\n")
