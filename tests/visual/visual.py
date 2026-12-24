"""Run Release CTest once, report fresh frames, or explicitly import one reviewed PNG."""
import argparse
from hashlib import sha256
import json
import os
from pathlib import Path
import platform
import re
import subprocess
import sys
import tempfile

import PIL

from compare import SCENARIOS, check_scenarios, compare, decode, read_file

ROOT = Path(__file__).resolve().parents[2]
CONFIG = "ubuntu24.04-x86_64-release-qt6.8.3-software-1x"
BASELINES = ROOT / "tests" / "visual" / "baselines" / CONFIG
CANONICAL = dict(os="ubuntu", version="24.04", arch="x86_64", build="Release",
                 platform="offscreen", renderer="software", scale=1, qt="6.8.3",
                 font="DejaVu Sans", mono="DejaVu Sans Mono", style="Basic", locale="C")


def unique_keys(entries):
    values = dict(entries)
    if len(values) != len(entries):
        raise ValueError("duplicate manifest key")
    return values


def new_run():
    root = ROOT / "build" / "release" / "visual"
    if (root.resolve() != root or root.is_relative_to(BASELINES.resolve())
            or BASELINES.resolve().is_relative_to(root)):
        raise ValueError("unsafe visual output directory or overlapping baselines")
    root.mkdir(parents=True, exist_ok=True)
    return Path(tempfile.mkdtemp(prefix="run-", dir=root))


def runtime(run):
    values = json.loads(read_file(run / "runtime.json", 16384), object_pairs_hook=unique_keys)
    if not isinstance(values, dict) or set(values) != CANONICAL.keys() - {"os", "version", "arch"}:
        raise ValueError("invalid Qt runtime metadata")
    if sys.platform == "linux":
        distro = platform.freedesktop_os_release()
        values.update(os=distro["ID"], version=distro["VERSION_ID"])
    else:
        values.update(os=platform.system(), version=platform.release())
    return dict(values, arch=platform.machine())


def candidates(summary, report):
    # An enforced mismatch can be reviewed too. Incomplete or failed captures cannot.
    metadata = summary["metadata"]
    if summary["errors"] or metadata["runtime"] != CANONICAL:
        return
    hashes = {}
    for row in summary["scenarios"]:
        name = row["name"]
        if row.get("actual_size") != SCENARIOS[name]:
            return
        hashes[name] = sha256((report / row["actual"]).read_bytes()).hexdigest()
    manifest = dict(schema=1, config=CONFIG, runtime=CANONICAL, revision=metadata["revision"],
                    run=metadata["run"], sha256=hashes)
    (report / "candidates.json").write_text(json.dumps(manifest, indent=2), encoding="utf-8")


def approve(folder, name, revision):
    if any(key in os.environ for key in ("CI", "GITHUB_ACTIONS", "GITHUB_RUN_ID")):
        raise ValueError("approval is local-only")
    check_scenarios()
    if name not in SCENARIOS or not re.fullmatch("[0-9a-f]{40}", revision):
        raise ValueError("use one registered name and the complete reviewed source revision")
    manifest = json.loads(read_file(folder / "candidates.json", 65536), object_pairs_hook=unique_keys)
    if (not isinstance(manifest, dict)
            or manifest.keys() != {"schema", "config", "runtime", "revision", "run", "sha256"}
            or type(manifest["schema"]) is not int or manifest["schema"] != 1
            or manifest.get("config") != CONFIG or manifest.get("runtime") != CANONICAL
            or type(manifest["runtime"]["scale"]) is not int
            or manifest.get("revision") != revision
            or not isinstance(manifest["run"], str) or not manifest["run"]
            or not isinstance(manifest.get("sha256"), dict)
            or manifest["sha256"].keys() != SCENARIOS.keys()
            or not all(isinstance(digest, str) and re.fullmatch("[0-9a-f]{64}", digest)
                       for digest in manifest["sha256"].values())):
        raise ValueError("invalid candidate manifest, configuration or revision")
    data = read_file(folder / f"actual-{name}.png", 16 << 20)
    if sha256(data).hexdigest() != manifest["sha256"][name]:
        raise ValueError("candidate digest mismatch")
    image = decode(data)
    if image.size != SCENARIOS[name]:
        raise ValueError(f"invalid dimensions {image.size}")
    target = BASELINES / f"{name}.png"
    if target.resolve() != target or target.is_symlink():
        raise ValueError("unsafe baseline destination")
    BASELINES.mkdir(parents=True, exist_ok=True)
    # Re-encode only the selected pixels, dropping arbitrary metadata/trailing bytes.
    with tempfile.NamedTemporaryFile(dir=BASELINES, delete=False) as temp:
        image.info.clear()
        image.save(temp, format="PNG")
    os.replace(temp.name, target)
    print(f"Approved {name} from {revision} at {target}")


def run_tests(mode):
    check_scenarios()
    run = new_run()
    report = run / "report"
    print(f"Report {report / 'index.html'}", flush=True)
    env = dict(os.environ, THICKMARKS_VISUAL_RUN=run.name, QT_SCALE_FACTOR="1",
               QT_FONT_DPI="96", LC_ALL="C.UTF-8")
    for key in ("THICKMARKS_SHOT", "QT_SCREEN_SCALE_FACTORS", "QT_AUTO_SCREEN_SCALE_FACTOR"):
        env.pop(key, None)
    errors = []
    command = ["ctest", "--preset", "release", "--no-tests=error", "--timeout", "300"]
    result = subprocess.run(command, cwd=ROOT, env=env, stdout=subprocess.PIPE,
                            stderr=subprocess.STDOUT, text=True, errors="replace")
    print(result.stdout, flush=True)
    if result.returncode:
        errors.append(f"CTest failed ({result.returncode}). See ctest.txt for diagnostics.")
    try:
        settings = runtime(run)
    except (ValueError, KeyError, OSError) as error:
        errors.append(f"Missing or invalid render information ({error})")
        settings = {}
    canonical = settings == CANONICAL
    if not canonical and (mode == "verify" or os.getenv("GITHUB_ACTIONS")):
        errors.append(f"Configuration mismatch. Require {CONFIG}. No references compared.")
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=ROOT, text=True).strip()
    job = os.getenv("GITHUB_RUN_ID", "local") + "-" + os.getenv("GITHUB_RUN_ATTEMPT", run.name)
    metadata = dict(mode=mode, config=CONFIG if canonical else "capture only",
                    runtime=settings, revision=revision, run=job,
                    version=(ROOT / "VERSION").read_text(encoding="utf-8").strip(),
                    python=platform.python_version(), pillow=PIL.__version__)
    expected = BASELINES if canonical and mode == "verify" else None
    summary = compare(run, expected, report, metadata, errors)
    (report / "ctest.txt").write_text(result.stdout, encoding="utf-8")
    candidates(summary, report)
    names = ", ".join(summary["failures"]) or "none"
    print(summary["headline"], "· failed scenarios", names)
    for error in errors:
        print(error)
    if os.getenv("GITHUB_ACTIONS"):
        artifact = f"visual-{CONFIG}-{job}"
        with open(os.environ["GITHUB_OUTPUT"], "a", encoding="utf-8") as stream:
            print(f"report={report}\nartifact={artifact}", file=stream)
        with open(os.environ["GITHUB_STEP_SUMMARY"], "a", encoding="utf-8") as stream:
            print(f'## Visual {mode} · {summary["headline"]}\n\nFailed scenarios — {names}\n', file=stream)
            if mode == "capture" or errors or summary["failures"]:
                print(f"Unzip `{artifact}` and open `index.html` locally. Review the images "
                      "and CTest log before any manual approval.", file=stream)
    return result.returncode or int(bool(errors or summary["failures"]))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    actions = parser.add_subparsers(dest="mode", required=True)
    actions.add_parser("capture")
    actions.add_parser("verify")
    select = actions.add_parser("approve")
    select.add_argument("folder", type=Path)
    select.add_argument("scenario", choices=SCENARIOS)
    select.add_argument("--revision", required=True)
    args = parser.parse_args()
    if args.mode == "approve":
        return approve(args.folder, args.scenario, args.revision)
    return run_tests(args.mode)


if __name__ == "__main__":
    try:
        sys.exit(main())
    except (ValueError, OSError, subprocess.SubprocessError) as failure:
        sys.exit(str(failure))
