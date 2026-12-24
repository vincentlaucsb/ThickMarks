# Visual review

**Pending review.** Only the Ubuntu 24.04 x86-64 Release job collects candidates in CI.
A successful capture says the five PNGs were produced. It makes no claim about their
appearance. No images have been approved yet. Verification always requires all references.

## Capture or verify

Follow [the build instructions](build.md) to set up the compiler, Qt 6.8.3 and vcpkg.
Use Python 3.12 or later. In a shell at the checkout root on Ubuntu run

```sh
sudo apt-get install -y fonts-dejavu-core python3-venv
python3 -m venv build/visual-env
. build/visual-env/bin/activate
python -m pip install -r tests/visual/requirements.txt
cmake --preset release
cmake --build --preset release -j 3
python tests/visual/visual.py capture
```

The last command runs the Release CTest preset once, including the existing desktop
test. It prints the path to `build/release/visual/run-*/report/index.html`. Each
run gets a fresh directory. Open the HTML directly or unzip the entire
`visual-ubuntu24.04-x86_64-release-qt6.8.3-software-1x-*` artifact from Actions
and open its index. Each preview links to the full PNG. The report also contains
`summary.json`, `ctest.txt` and, for complete canonical runs, `candidates.json`.
Failures preserve the CTest status and include any available frames. CI keeps
candidate and failure reports for 14 days.

Use `python tests/visual/visual.py verify` instead of capture to run a fresh suite
and compare it against every approved PNG in
`tests/visual/baselines/ubuntu24.04-x86_64-release-qt6.8.3-software-1x/`.
This command fails on other configurations. Verification never updates references.

Other desktop systems can run capture. On Windows, from the developer shell
described in build.md, run

```powershell
$env:THICKMARKS_DEV = "0"
$env:QT_QPA_FONTDIR = "$env:WINDIR\Fonts"
python -m venv build/visual-env
& ./build/visual-env/Scripts/Activate.ps1
python -m pip install -r tests/visual/requirements.txt
cmake --preset release
cmake --build --preset release -j 3
python tests/visual/visual.py capture
```

## Inspect and approve one scenario

Check the Actions run and full commit SHA against the intended change. Review the
artifact in an isolated directory outside the checkout. Treat artifacts as untrusted.
Never run bundled scripts. Use this checkout's helper with the pinned Pillow dependency.
The manifest identifies the build and checksums guard against copying the wrong bytes.
They do not authenticate the producer.

- Read the failed scenarios first. Every changed RGBA pixel is highlighted pink.
  The box uses zero-based left/top and exclusive right/bottom coordinates.
  A size change stops the pixel comparison. Inspect both images at native size.
- If many glyphs, toolbar positions or widgets shift together, compare the Qt,
  renderer, scale, fonts and OS metadata against a known good run. Reproduce
  with the same kit before considering approval.
- If a changed digit, tape mark, shortcut or focus state is unintended, fix it and
  rerun. For an intentional layout change, check each affected frame independently.

For the first set or a later deliberate update, use a local shell with the Python
environment above. No Qt installation or rendering is needed to import from Windows.
Point the helper at the extracted folder containing `candidates.json` and enter the
40-character SHA from the reviewed Actions checkout (including the merge SHA for PRs).

```powershell
$report = Read-Host "Extracted report directory"
$revision = Read-Host "Reviewed source SHA"
python tests/visual/visual.py approve "$report" desktop --revision "$revision"
git status --short -uall -- tests/visual/baselines
git add -- tests/visual/baselines/ubuntu24.04-x86_64-release-qt6.8.3-software-1x/desktop.png
git diff --cached --stat -- tests/visual/baselines
```

Only after reviewing each other image individually, repeat the last four commands
with its name in place of `desktop`. Approval is disabled in CI. A partial or failed
capture produces no approvable bundle. Once every image is reviewed and staged, change
`VISUAL_MODE: capture` to `VISUAL_MODE: verify` in `.github/workflows/build.yml`.
Rerun `python tests/visual/visual.py verify` on the canonical machine, or inspect
the Ubuntu job on the branch containing both the PNGs and workflow change. Removing
a reference after enabling verification fails the check.

## Reproduce a failure without changing a reference

Run the independent tiny fixtures with `python tests/visual/test_visual.py`.
To check real repeatability locally, run three fresh processes from the prepared
shell. This PowerShell example uses the paths printed by the capture command.

```powershell
$runs = foreach ($i in 1..3) {
    $lines = python tests/visual/visual.py capture
    if ($LASTEXITCODE) { throw ($lines -join "`n") }
    $index = ($lines | Select-String '^Report ').Line.Substring(7)
    Split-Path (Split-Path $index)
}
python tests/visual/test_visual.py --drill @runs
```

In Bash, use the same three runs as follows.

```sh
runs=()
for i in 1 2 3; do
  output=$(python tests/visual/visual.py capture) || { echo "$output"; exit 1; }
  index=$(printf '%s\n' "$output" | sed -n 's/^Report //p')
  runs+=("${index%/report/index.html}")
done
python tests/visual/test_visual.py --drill "${runs[@]}"
```

The drill compares all five frames against temporary copies from the first run.
It checks that altering a small region of a temporary desktop copy fails exactly
that scenario and leaves all reference bytes intact. Open the printed example
report. The drill itself succeeds when the deliberate difference is detected.

## Capture contract

`SCENARIOS` in [compare.py](../tests/visual/compare.py) lists the required PNGs.
The desktop test covers the drawer calculation at 1180 × 780 in light and dark
themes (`desktop`, `dark`), the dark 510 × 720 layout (`narrow`), and the variable
picker and shortcut settings at 800 × 620 (`variables`, `shortcuts`).
The Basic style, temporary settings and documents, C locale, offscreen platform,
software renderer, 96 font DPI, scale 1 and DejaVu Sans / DejaVu Sans Mono
on Ubuntu keep captures comparable. The test waits for calculations, autosave,
scrollbar fades and equal rendered frames with cursor blink disabled. Decoded
pixels must match exactly. PNG metadata is ignored.

Ordinary CTest runs still honor `THICKMARKS_SHOT` and its filename suffixes,
including the extra quick pad, Files, workshop, sheet and optional Sketch images.
These extra checkpoints remain outside the five-scenario suite. Add a new named
checkpoint to the UI test and the required size to `SCENARIOS` together. It requires
a fresh explicit review. No production, packaging or core-only dependency is added.
