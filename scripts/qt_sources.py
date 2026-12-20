"""Collect pinned Qt source distributions and their attribution and license texts."""

import argparse
import hashlib
from pathlib import Path, PurePosixPath
import shutil
import tarfile
import time
from urllib.request import urlopen

VERSION = "6.8.3"
BASE = f"https://download.qt.io/archive/qt/6.8/{VERSION}/submodules/"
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


def verify(path, expected):
    with path.open("rb") as stream:
        if hashlib.file_digest(stream, "sha256").hexdigest() != expected:
            raise ValueError(f"Unexpected SHA-256 for {path.name}")


def obtain(path, expected):
    if path.exists():
        verify(path, expected)
        return
    partial = path.with_suffix(".part")
    for attempt in range(3):
        try:
            with urlopen(BASE + path.name, timeout=120) as response, partial.open("wb") as stream:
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


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    args = parser.parse_args()
    args.directory.mkdir(parents=True, exist_ok=True)
    notices = args.directory / "QtNotices.txt"
    with notices.open("w", encoding="utf-8", newline="\n") as output:
        output.write(f"ThickMarks uses dynamically linked Qt {VERSION} under LGPLv3.\n"
                     "Copyright The Qt Company Ltd and other contributors.\n"
                     "The following source notices cover the modules used to build the kits.\n"
                     "Some entries concern development tools or optional code absent from this build.\n")
        for module, expected in SHA256.items():
            archive = args.directory / f"{module}-everywhere-src-{VERSION}.tar.xz"
            obtain(archive, expected)
            print(f"Verified {archive.name}")
            collect(archive, output)


if __name__ == "__main__":
    main()
