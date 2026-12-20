# Releasing ThickMarks

## Version policy

Edit the root `VERSION` file. Its only line is `year.month.date.patch` with a four-digit year, a valid Gregorian date and unpadded numbers. Use `2026.12.20.0` for the first release on December 20, `2026.12.20.1` for a follow-up and `2026.12.21.0` on the next day. Comparisons use the calendar date followed by the numeric patch. A decrease fails the release check.

CMake tracks this file as an input. The application version, archive names and tag share this identifier. The macOS bundle's three-component version stores month and day in a single number, e.g. `2026.1220.0`. The full identifier also ships in the bundle.

## What happens on push

**The first push adding VERSION to the repository's default branch publishes a release automatically after the required checks pass.** This also works for the first push to an empty repository. No manual tag is needed. Pushing a topic branch or opening a pull request only runs checks. Make sure GitHub Actions is enabled and the release job can create tags and releases with its repository token.

The [build workflow](../.github/workflows/build.yml) tests native Debug and Release builds, the standalone core, sanitizers, fuzzing and formatting. It packages and smoke-tests the installed Release trees. The [release workflow](../.github/workflows/release.yml) compares VERSION at both ends of a default-branch push. A push containing multiple commits releases only the final version. Unchanged versions skip publication. An existing tag for that same commit is treated as already handled. A tag belonging to a different commit stops the release.

Only the publishing job gets repository write permission. It verifies all three archives, collects Qt source and notice files, creates a consolidated SHA256SUMS and uses [GitHub CLI](https://cli.github.com/manual/gh_release_create) to publish the assets against the tested commit. A transient failure can be retried from the original workflow run. If a packaging fix changes the code, increment the patch again and push the fix. Inspect any incomplete draft before retrying. Never move an existing release tag.

## Downloading a build

Download the appropriate archive and extract the entire tree. Keep the Qt libraries and plugins alongside the application.

| Package suffix | Runner | Entry point |
|---|---|---|
| Windows-x86_64.zip | Windows Server 2022 | bin/ThickMarks.exe |
| Linux-x86_64.tar.gz | Ubuntu 24.04 | bin/ThickMarks |
| macOS-arm64.zip | macOS 15 | ThickMarks.app |

The Linux archive targets systems with compatible glibc, graphics, XCB and other system libraries. Windows may need the matching Microsoft Visual C++ redistributable. Windows binaries are unsigned. macOS uses ad hoc signing for Apple Silicon and has no Developer ID signature or notarization.

Compare the archive hash with SHA256SUMS using `Get-FileHash` in PowerShell, `sha256sum` on Linux or `shasum -a 256` on macOS. Qt source archives and attribution texts accompany the binaries. When updating Qt, review the kit's deployed modules, [dependency notices](THIRD_PARTY.md), pinned downloads in scripts/qt_sources.py and the source checklist in the release workflow.

## Building one native package locally

Follow the [build guide](build.md) for toolchain setup. Use Python 3.11+ and a clean staging directory. Linux smoke tests also require xvfb-run and xauth. Use the matching Qt 6.8.3 kit for the pinned source archives.

```sh
python scripts/qt_sources.py build/sources
cmake --preset release
cmake --build --preset release
ctest --preset release --no-tests=error
cmake --install build/release --prefix "$PWD/build/stage"
python scripts/release.py package --stage build/stage --output build/dist --smoke-test
python -B scripts/test_release.py
```

The packaging command checks the installed version, executable, Qt runtime, platform plugin, QML control module and notices. The smoke test starts the installed executable with development Qt paths removed. The resulting native archive and SHA-256 sidecar are in `build/dist`. Local builds do not create tags or publish anything.
