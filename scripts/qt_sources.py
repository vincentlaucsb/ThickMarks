"""Collect pinned Qt source distributions and their attribution and license texts."""

import argparse
import hashlib
import json
import os
from pathlib import Path, PurePosixPath
import shutil
import subprocess
import tarfile
import time
from urllib.request import urlopen

VERSION = "6.8.3"
BASE = f"https://download.qt.io/archive/qt/{VERSION.rsplit('.', 1)[0]}/{VERSION}/submodules/"
# Keep the first ThickMarks release using this Qt kit as the permanent fallback.
REPOSITORY = "vincentlaucsb/ThickMarks"
BACKUP_TAG = "v2026.12.20.1"
BACKUP = f"https://github.com/{REPOSITORY}/releases/download/{BACKUP_TAG}/"
MANIFEST = f"QtSources-{VERSION}.txt"
NOTICES_SHA256 = "9d28c5c53289cfcbc2d867fe64ae02d4849b1baf256b3a0a7579ca6fb15569cd"
# Published .sha256 files from the Qt archive above. Keep these in sync with the CI kit.
SHA256 = {
    "qtbase": "56001b905601bb9023d399f3ba780d7fa940f3e4861e496a7c490331f49e0b80",
    "qtdeclarative": "1f03a2b8f5588b4face7da87926e9b2c1372b3a32157c52df07a75067a9db1af",
    "qtimageformats": "049bfb99845e4801672aca07c3c4fc4c140f932a3a33faa899419579e33ef1c8",
    "qtshadertools": "f6ec88bf42deba84d8f6b5d0914636ceed4749ccb51d1945b2f79b322b7ecf47",
    "qtsvg": "35eb516460f00f264eb504baa253432384351cf23fb9980a5857190e8deef438",
    "qttranslations": "c3c61d79c3d8fe316a20b3617c64673ce5b5519b2e45535f49bee313152fa531",
    "qtwayland": "20fe385887d21190165a3180c17dcfc8b9a0e1da4ec76865b6334bdc709994b0",
}


def archives():
    return {f"{module}-everywhere-src-{VERSION}.tar.xz": digest for module, digest in SHA256.items()}


def manifest():
    # Comment lines keep this usable with sha256sum --check.
    lines = [f"# ThickMarks uses unmodified Qt {VERSION} shared libraries (LGPLv3).",
             "# Download each source archive from Qt or the matching backup link.",
             f"# Verify in the download directory with: sha256sum --check {MANIFEST}"]
    for name, digest in archives().items():
        lines.extend(["#", f"# Qt: {BASE}{name}", f"# Backup: {BACKUP}{name}", f"{digest}  {name}"])
    return "\n".join(lines) + "\n"


def verify(path, expected):
    with path.open("rb") as stream:
        actual = hashlib.file_digest(stream, "sha256").hexdigest()
    if actual != expected:
        raise ValueError(f"Unexpected SHA-256 for {path.name}: {actual}")


def obtain(path, expected, base=BASE):
    if path.exists():
        verify(path, expected)
        return
    partial = path.with_name(path.name + ".part")
    for attempt in range(3):
        try:
            with urlopen(base + path.name, timeout=120) as response, partial.open("wb") as stream:
                shutil.copyfileobj(response, stream)
            verify(partial, expected)
            partial.replace(path)
            return
        except OSError:
            if attempt == 2:
                raise
            time.sleep(2 ** attempt)
        finally:
            partial.unlink(missing_ok=True)


def collect(archive, output):
    # Read regular files directly. Never unpack third-party paths into the build tree.
    output.write(f"\nSource: {BASE}{archive.name}\n")
    with tarfile.open(archive, "r|xz") as files:
        for item in files:
            if not item.isfile():
                continue
            path = PurePosixPath(item.name)
            name = path.name.lower()
            if (name.startswith(("license", "licence", "copying", "notice", "copyright"))
                    or name == "qt_attribution.json" or "LICENSES" in path.parts):
                data = files.extractfile(item).read()
                if b"\0" not in data:
                    output.write(f"\n--- {path} ---\n")
                    output.write(data.decode("utf-8", errors="replace") + "\n")


def metadata(directory, reuse):
    notices = directory / "QtNotices.txt"
    (directory / MANIFEST).write_text(manifest(), encoding="ascii", newline="\n")
    if reuse:
        try:
            obtain(notices, NOTICES_SHA256, BACKUP)
            return
        except OSError:
            print("Published notices unavailable. Regenerating from pinned Qt archives.")
    with notices.open("w", encoding="utf-8", newline="\n") as output:
        output.write(f"ThickMarks uses dynamically linked Qt {VERSION} under LGPLv3.\n"
                     "Copyright The Qt Company Ltd and other contributors.\n"
                     "The following source notices cover the modules used to build the kits.\n"
                     "Some entries concern development tools or optional code absent from this build.\n")
        for name, expected in archives().items():
            archive = directory / name
            obtain(archive, expected)
            print(f"Verified {archive.name}")
            collect(archive, output)
    verify(notices, NOTICES_SHA256)


def prepare_backup(directory, version):
    if BACKUP_TAG == f"v{version}":
        if os.environ.get("GITHUB_REPOSITORY") != REPOSITORY:
            raise ValueError("The backup tag must be published in the manifest's repository")
        for name, digest in archives().items():
            obtain(directory / name, digest)
        return True

    # A missing or changed backup must be repaired at its original URL.
    data = json.loads(subprocess.check_output([
        "gh", "release", "view", BACKUP_TAG, "--repo", REPOSITORY, "--json", "assets,isDraft"
    ]))
    digests = {asset["name"]: asset["digest"] for asset in data["assets"]}
    for name, digest in archives().items():
        if data["isDraft"] or digests.get(name) != f"sha256:{digest}":
            raise ValueError(f"Missing or invalid public backup: {BACKUP}{name}")
    return False


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--reuse-notices", action="store_true", help="Prefer verified published notices")
    mode.add_argument("--prepare-release", metavar="VERSION", help="Check or stage the one-time backup")
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    if args.prepare_release:
        backup = prepare_backup(args.directory, args.prepare_release)
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as output:
            print(f"backup={str(backup).lower()}", file=output)
            print(f"manifest={MANIFEST}", file=output)
    else:
        metadata(args.directory, args.reuse_notices)


if __name__ == "__main__":
    main()
