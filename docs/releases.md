# Releasing ThickMarks

## Version policy

Edit the root `VERSION` file. Its only line is `year.month.date.patch` with a four-digit year, a valid Gregorian date and unpadded numbers. Use `2026.12.20.0` for the first release on December 20, `2026.12.20.1` for a follow-up and `2026.12.21.0` on the next day. Comparisons use the calendar date followed by the numeric patch. A decrease fails the release check.

CMake tracks this file as an input. The application version, archive names and tag share this identifier. The macOS bundle's three-component version stores month and day in a single number, e.g. `2026.1220.0`. The full identifier also ships in the bundle.

## What happens on push

**The first push adding VERSION to the repository's default branch publishes a release automatically after the required checks pass.** This also works for the first push to an empty repository. No manual tag is needed. Pushing a topic branch or opening a pull request only runs checks. Make sure GitHub Actions is enabled and the release job can create tags and releases with its repository token.

The [build workflow](../.github/workflows/build.yml) tests native Debug and Release builds, the standalone core, sanitizers, fuzzing and formatting. It packages and smoke-tests the installed Release trees. The [release workflow](../.github/workflows/release.yml) compares VERSION at both ends of a default-branch push. A push containing multiple commits releases only the final version. Unchanged versions skip publication. An existing tag for that same commit is treated as already handled. A tag belonging to a different commit stops the release.

Only the publishing job gets repository write permission. It verifies all three archives, collects Qt notices and the source manifest, creates a consolidated SHA256SUMS and uses [GitHub CLI](https://cli.github.com/manual/gh_release_create) to publish the assets against the tested commit. A transient failure can be retried from the original workflow run. If a packaging fix changes the code, increment the patch again and push the fix. Inspect any incomplete draft before retrying. Never move an existing release tag.

## Automatic updates

Install the managed build once from [GitHub Releases](https://github.com/vincentlaucsb/ThickMarks/releases/latest).
Choose `ThickMarks.Free-win-Setup.exe` on Windows x64, `ThickMarks-osx-Setup.pkg` on
Apple Silicon or `ThickMarks.AppImage` on Linux x64. Make the AppImage executable
and keep it in a writable directory. Older archives and local development installs
do not migrate themselves.

The managed app checks stable GitHub releases in the background ten seconds
after launch, skipping the check for 24 hours after success. Use **Settings →
Check for updates** to check sooner. The app downloads the full update and offers
**Restart now**. Save edited files first. Dismissing the notice leaves the update
queued for when the last managed editor exits. Offline editing still works.
If you close the app during a download, the helper can finish in the background.
The update will be available in the next session. The Windows installation in
`%LOCALAPPDATA%\ThickMarks.Free` has its own **ThickMarks Free** shortcut.
It shares the same user documents and preferences as the portable app.

These are experimental builds. They trust the public GitHub repository and HTTPS.
Velopack verifies the downloaded package against its feed checksum. There is no
independent publisher signature, Windows certificate or Apple notarization.
The Velopack HTTP client sends the package ID, installed version and a locally
generated staging ID to GitHub with the feed request.
Use the archives below to keep updates manual.

### Building the update packages

Configure the native Release preset with `-DTHICKMARKS_UPDATES=ON` to include
the pinned Velopack SDK. Follow the portable packaging steps below, then install
the CLI with `dotnet tool install vpk --tool-path build/tools --version 1.2.161`.
Add that directory to PATH and run `python scripts/updates.py` (Linux also
requires squashfs-tools). Only the packaging host needs the .NET SDK.

Velopack uses the same three-component version as the macOS bundle. The
publisher attaches the three installers, full packages and `releases.win.json`,
`releases.osx.json` and `releases.linux.json` to the same stable GitHub release.
The client reads its platform feed under `releases/latest/download/`. Keep each
feed and its named package together. Windows packaging also exercises an
offline upgrade in a temporary portable installation.

## Downloading a portable build

Download the appropriate archive and extract the entire tree. Keep the Qt libraries and plugins alongside the application.

| Package suffix | Runner | Entry point |
|---|---|---|
| Windows-x86_64.zip | Windows Server 2022 | bin/ThickMarks.exe |
| Linux-x86_64.tar.gz | Ubuntu 24.04 | bin/ThickMarks |
| macOS-arm64.zip | macOS 15 | ThickMarks.app |

The Linux archive targets systems with compatible glibc, graphics, XCB and other system libraries. Windows may need the matching Microsoft Visual C++ redistributable. Windows binaries are unsigned. macOS uses ad hoc signing for Apple Silicon and has no Developer ID signature or notarization.

Compare the archive hash with SHA256SUMS using `Get-FileHash` in PowerShell, `sha256sum` on Linux or `shasum -a 256` on macOS. Each package and release includes `QtNotices.txt` and `QtSources-6.8.3.txt`. The latter lists direct Qt downloads, backup links and checksums. After downloading the sources, run `sha256sum --check QtSources-6.8.3.txt` in the same directory.

## Maintaining Qt sources

Ordinary builds reuse checksum-verified notices from the first release using this Qt kit. If unavailable, the build regenerates them from verified upstream sources. Only the notices and manifest travel through the `qt-metadata` artifact.

Keep [v2026.12.20.1](https://github.com/vincentlaucsb/ThickMarks/releases/tag/v2026.12.20.1) available as the backup for Qt 6.8.3. Later releases check the public backup's asset digests before publishing. If a file goes missing, restore the verified original at the same URL so previous releases keep working. Preserve older versions when upgrading.

For a new Qt kit, review the deployed modules and [dependency notices](THIRD_PARTY.md). Update the CI kit, `VERSION` and module checksums in [qt_sources.py](../scripts/qt_sources.py). Set `BACKUP_TAG` to the first planned ThickMarks tag for that kit. Regenerate the notices locally, review the result, update `NOTICES_SHA256` to the reviewed digest and rerun the script to verify it. Update the version and backup references in the docs. On that first release only, the read-only preparation job stages the verified source archives and the publisher checks them against the manifest before attaching them to the same release.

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

The packaging command checks the installed version, executable, Qt runtime, platform plugin, QML control module, notice digest and exact source manifest. The smoke test starts the installed executable with development Qt paths removed. The resulting native archive and SHA-256 sidecar are in `build/dist`. Local builds do not create tags or publish anything.
