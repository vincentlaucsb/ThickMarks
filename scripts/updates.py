"""Build Velopack assets from the same Qt tree used for the portable archive."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

import release

RESOURCES = release.ROOT / "app/resources"
TARGETS = {
    "win32": ("win", "ThickMarks-win-Setup.exe"),
    "linux": ("linux", "ThickMarks.AppImage"),
    "darwin": ("osx", "ThickMarks-osx-Setup.pkg"),
}


def pack_version(version):
    date, patch = release.parse_version(version)
    return f"{date.year}.{date.month * 100 + date.day}.{patch}"


def layout(stage, work):
    if sys.platform == "darwin":
        return stage / "ThickMarks.app", ["--runtime", "osx-arm64", "--signAppIdentity=-",
                                          "--noPortable"]
    if sys.platform == "win32":
        # Velopack expects its entry point at the root. Preserve Qt's relative
        # plugin and QML trees, adjusting their prefix only in this copy.
        root = work / "app"
        shutil.copytree(stage, root)
        for item in (root / "bin").iterdir():
            item.rename(root / item.name)
        (root / "bin").rmdir()
        (root / "qt.conf").write_text("[Paths]\nPrefix = .\n", encoding="ascii")
        release.smoke_test(root / "ThickMarks.exe")
        return root, ["--runtime", "win-x64", "--icon", RESOURCES / "mark.ico", "--noPortable",
                      "--framework", "vcredist143-x64"]

    # Keep the Linux executable's $ORIGIN/../lib and qt.conf intact.
    root = work / "ThickMarks.AppDir"
    shutil.copytree(stage, root / "usr", symlinks=True)
    shutil.copyfile(RESOURCES / "mark.svg", root / "ThickMarks.svg")
    (root / ".DirIcon").symlink_to("ThickMarks.svg")
    (root / "ThickMarks.desktop").write_text(
        "[Desktop Entry]\nType=Application\nName=ThickMarks\nExec=ThickMarks\n"
        "Icon=ThickMarks\nCategories=Utility;\n", encoding="ascii")
    run = root / "AppRun"
    run.write_text('#!/bin/sh\nexec "$(dirname "$0")/usr/bin/ThickMarks" "$@"\n',
                   encoding="ascii")
    run.chmod(0o755)
    return root, ["--runtime", "linux-x64"]


def validate(folder, version, platform):
    channel, installer = TARGETS[platform]
    feed = folder / f"releases.{channel}.json"
    suffix = "" if channel == "win" else f"-{channel}"
    name = f"ThickMarks-{version}{suffix}-full.nupkg"
    package = folder / name
    assets = json.loads(feed.read_text(encoding="utf-8-sig"))["Assets"]
    full, = [a for a in assets if a["Type"] == "Full"]
    if (full["PackageId"] != "ThickMarks" or full["Version"] != version
            or full["FileName"] != name or full["Size"] != package.stat().st_size):
        raise ValueError("Unexpected Velopack feed")
    with package.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != full["SHA256"].lower():
            raise ValueError("Velopack checksum mismatch")
    if not (folder / installer).stat().st_size:
        raise ValueError("Empty installer")
    return feed, package, folder / installer


def build(stage, output):
    version = (release.ROOT / "VERSION").read_text().strip()
    release.check_stage(stage, version)
    package_version = pack_version(version)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        source, options = layout(stage, work)
        dest = work / "releases"
        subprocess.run(["vpk", "pack", "--packId", "ThickMarks", "--packVersion", package_version,
                        "--packAuthors", "Vincent La", "--packDir", source, "--outputDir", dest,
                        "--delta", "None", *options], check=True)
        for path in validate(dest, package_version, sys.platform):
            shutil.copy2(path, output / path.name)


if __name__ == "__main__":
    build(Path("build/stage").resolve(), Path("build/dist").resolve())
