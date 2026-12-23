"""CalVer policy and native packaging, using only Python's standard library."""

import argparse
import datetime
import hashlib
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tarfile
import zipfile

import qt_sources

ROOT = Path(__file__).resolve().parents[1]


def parse_version(text):
    if not re.fullmatch(r"[1-9][0-9]{3}\.[1-9][0-9]?\.[1-9][0-9]?\.(0|[1-9][0-9]*)", text):
        raise ValueError(f"Expected unpadded YYYY.M.D.patch, got {text!r}")
    year, month, day, patch = map(int, text.split("."))
    return datetime.date(year, month, day), patch


def bumped(previous, current):
    new = parse_version(current)
    if previous is None:
        return True
    old = parse_version(previous)
    if old > new:
        raise ValueError(f"VERSION decreased from {previous} to {current}")
    return old != new


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT, text=True).strip()


def plan(before, version):
    if not re.fullmatch("[0-9a-f]{40}", before):
        raise ValueError("Expected the previous push SHA")
    previous = None
    if before != "0" * 40 and git("ls-tree", before, "--", "VERSION"):
        previous = git("show", before + ":VERSION")
    if not bumped(previous, version):
        print("VERSION unchanged")
        return
    tag = "v" + version
    if git("tag", "--list", tag):
        if git("rev-parse", tag + "^{commit}") != git("rev-parse", "HEAD"):
            raise ValueError(f"{tag} already identifies another commit")
        print(f"{tag} already exists on this commit")
        return
    with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
        print(f"version={version}", file=output)


def check_stage(stage, version):
    if sys.platform == "darwin":
        base = stage / "ThickMarks.app/Contents"
        exe = base / "MacOS/ThickMarks"
        notices = base / "Resources"
        qml = notices / "qml"
        qt = base / "Frameworks/QtCore.framework/QtCore"
        plugin = base / "PlugIns/platforms/libqcocoa.dylib"
    else:
        windows = sys.platform == "win32"
        exe = stage / ("bin/ThickMarks.exe" if windows else "bin/ThickMarks")
        notices = stage / "share/ThickMarks"
        qml = stage / "qml"
        qt = stage / ("bin/Qt6Core.dll" if windows else "lib/libQt6Core.so.6")
        plugin = stage / "plugins/platforms" / ("qwindows.dll" if windows else "libqxcb.so")
    for path in (exe, qt, plugin, qml / "QtQuick/Controls/Basic/qmldir",
                 notices / "LICENSE", notices / "THIRD_PARTY.md", notices / "QtNotices.txt",
                 notices / "licenses/LGPL-3.0-only.txt", notices / "licenses/GPL-3.0-only.txt",
                 notices / "licenses/BSL-1.0.txt"):
        if not path.is_file():
            raise FileNotFoundError(path)
    if (notices / "VERSION").read_text().strip() != version:
        raise ValueError("Reinstall the application after updating VERSION")
    if (notices / qt_sources.MANIFEST).read_bytes() != qt_sources.manifest().encode("ascii"):
        raise ValueError("Regenerate the Qt source manifest and reinstall before packaging")
    qt_sources.verify(notices / "QtNotices.txt", qt_sources.NOTICES_SHA256)
    return exe


def smoke_test(exe):
    # Keep the build kit's imports, plugins and library directories out of the test.
    env = os.environ.copy()
    for key in ("QML_IMPORT_PATH", "QML2_IMPORT_PATH", "QT_PLUGIN_PATH", "LD_LIBRARY_PATH",
                "DYLD_LIBRARY_PATH", "DYLD_FRAMEWORK_PATH", "QT_QPA_PLATFORM_PLUGIN_PATH"):
        env.pop(key, None)
    env["QT_QUICK_BACKEND"] = "software"
    command = [str(exe), "--smoke-test"]
    if sys.platform == "win32":
        env["PATH"] = os.path.join(os.environ["SystemRoot"], "System32")
    elif sys.platform == "linux":
        command = ["xvfb-run", "-a", *command]
    subprocess.run(command, env=env, check=True, timeout=30, cwd=exe.parent)


def package(stage, output, version, smoke):
    stage = stage.resolve()
    output = output.resolve()
    if output.is_relative_to(stage):
        raise ValueError("Write release archives outside the install directory")
    exe = check_stage(stage, version)
    if sys.platform == "darwin":
        # Deployment changes the Mach-O install names. Refresh ad hoc signatures.
        bundle = stage / "ThickMarks.app"
        subprocess.run(["codesign", "--force", "--deep", "--sign", "-", bundle], check=True)
        subprocess.run(["codesign", "--verify", "--deep", "--strict", bundle], check=True)
    if smoke:
        smoke_test(exe)
    arch = {"amd64": "x86_64", "aarch64": "arm64"}.get(platform.machine().lower(),
                                                       platform.machine().lower())
    system = {"darwin": "macOS", "win32": "Windows", "linux": "Linux"}[sys.platform]
    name = f"ThickMarks-{version}-{system}-{arch}"
    output.mkdir(parents=True, exist_ok=True)
    path = output / (name + (".tar.gz" if sys.platform == "linux" else ".zip"))
    if sys.platform == "darwin":
        subprocess.run(["ditto", "-c", "-k", "--keepParent", bundle, path], check=True)
    elif sys.platform == "linux":
        with tarfile.open(path, "w:gz") as archive:
            archive.add(stage, arcname=name)
    else:
        with zipfile.ZipFile(path, "w", zipfile.ZIP_DEFLATED) as archive:
            for file in sorted(stage.rglob("*")):
                if file.is_file():
                    archive.write(file, Path(name) / file.relative_to(stage))
    with path.open("rb") as stream:
        sha = hashlib.file_digest(stream, "sha256").hexdigest()
    path.with_name(path.name + ".sha256").write_text(f"{sha}  {path.name}\n", encoding="ascii",
                                                      newline="\n")
    print(path, sha)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    commands = parser.add_subparsers(dest="action", required=True)
    commands.add_parser("plan").add_argument("--before", required=True)
    native = commands.add_parser("package")
    native.add_argument("--stage", type=Path, default=Path("build/stage"))
    native.add_argument("--output", type=Path, default=Path("build/dist"))
    native.add_argument("--smoke-test", action="store_true")
    args = parser.parse_args()
    version = (ROOT / "VERSION").read_text(encoding="ascii").removesuffix("\n")
    parse_version(version)
    if args.action == "plan":
        plan(args.before, version)
    else:
        package(args.stage, args.output, version, args.smoke_test or os.getenv("CI") == "true")


if __name__ == "__main__":
    main()
