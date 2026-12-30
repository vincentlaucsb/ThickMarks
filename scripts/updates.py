"""Build Velopack assets from the same Qt tree used for the portable archive."""

import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
import zipfile

import release

RESOURCES = release.ROOT / "app/resources"
TARGETS = {
    "win32": ("win", "ThickMarks.Free-win-Setup.exe"),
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
        return root, ["--runtime", "win-x64", "--mainExe", "ThickMarks.exe",
                      "--packTitle", "ThickMarks Free", "--icon", RESOURCES / "mark.ico", "--noPortable",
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


def pack_id(platform):
    # Leave %LOCALAPPDATA%/ThickMarks (Qt's cache) and the dev shortcut alone.
    return "ThickMarks.Free" if platform == "win32" else "ThickMarks"


def validate(folder, version, platform):
    channel, installer = TARGETS[platform]
    feed = folder / f"releases.{channel}.json"
    suffix = "" if channel == "win" else f"-{channel}"
    name = f"{pack_id(platform)}-{version}{suffix}-full.nupkg"
    package = folder / name
    assets = json.loads(feed.read_text(encoding="utf-8-sig"))["Assets"]
    full, = [a for a in assets if a["Type"] == "Full"]
    if (full["PackageId"] != pack_id(platform) or full["Version"] != version
            or full["FileName"] != name or full["Size"] != package.stat().st_size):
        raise ValueError("Unexpected Velopack feed")
    with package.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != full["SHA256"].lower():
            raise ValueError("Velopack checksum mismatch")
    if not (folder / installer).stat().st_size:
        raise ValueError("Empty installer")
    return feed, package, folder / installer


def test_windows_update(package, work, version):
    # Simulate a previous install in Velopack portable mode. Never create
    # shortcuts, change uninstall registration, or use a live installation.
    root = work / "upgrade"
    root.mkdir()
    (root / ".portable").touch()
    current = root / "current"
    with zipfile.ZipFile(package) as archive:
        archive.extractall(root)
    (root / "lib/app").rename(current)
    updater = root / "Update.exe"
    shutil.copy2(current / "Squirrel.exe", updater)
    packages = root / "packages"
    packages.mkdir()
    staged = packages / package.name
    shutil.copy2(package, staged)
    manifest = current / "sq.version"
    original = manifest.read_bytes()
    manifest.write_bytes(original.replace(version.encode(), b"2000.101.0"))
    exe = current / "ThickMarks.exe"
    subprocess.run([exe, "--smoke-test", "--check-pending-update"], check=True, timeout=30)
    subprocess.run([updater, "--silent", "apply", "--norestart", "--package", staged],
                   check=True, timeout=90, cwd=root)
    if manifest.read_bytes() != original:
        raise ValueError("Velopack did not restore the expected manifest")
    release.smoke_test(exe)


def build(stage, output):
    version = (release.ROOT / "VERSION").read_text().strip()
    release.check_stage(stage, version)
    package_version = pack_version(version)
    with tempfile.TemporaryDirectory() as tmp:
        work = Path(tmp)
        source, options = layout(stage, work)
        dest = work / "releases"
        subprocess.run(["vpk", "pack", "--packId", pack_id(sys.platform), "--packVersion", package_version,
                        "--packAuthors", "Vincent La", "--packDir", source, "--outputDir", dest,
                        "--delta", "None", *options], check=True)
        assets = validate(dest, package_version, sys.platform)
        if sys.platform == "win32":
            test_windows_update(assets[1], work, package_version)
        for path in assets:
            shutil.copy2(path, output / path.name)


if __name__ == "__main__":
    build(Path("build/stage").resolve(), Path("build/dist").resolve())
