"""Pixel-exact comparison and an offline report. No baseline writes."""
from collections import Counter
from html import escape
from io import BytesIO
import json
from pathlib import Path
import re

from PIL import Image, ImageChops

SCENARIOS = {
    "desktop": (1180, 780),
    "narrow": (510, 720),
    "dark": (1180, 780),
    "variables": (800, 620),
    "shortcuts": (800, 620),
}


def check_scenarios():
    if not SCENARIOS:
        raise ValueError("empty scenario set")
    for name, size in SCENARIOS.items():
        if (not isinstance(name, str) or not re.fullmatch(r"[a-z][a-z0-9-]*", name)
                or not isinstance(size, tuple) or len(size) != 2
                or not all(type(n) is int and 0 < n <= 4096 for n in size)):
            raise ValueError("invalid scenario name or size")


def read_file(path: Path, limit: int):
    # Reject symlinks and Windows junctions, including in parent components.
    if path.resolve(strict=True) != path.absolute() or not path.is_file():
        raise ValueError("requires a regular file without links")
    with path.open("rb") as stream:
        data = stream.read(limit + 1)
    if len(data) > limit:
        raise ValueError("input too large")
    return data


def decode(data):
    if not data:
        raise ValueError("empty file")
    # Pillow stops verification at IEND without checking that chunk's CRC.
    if not data.endswith(b"\0\0\0\0IEND\xaeB\x60\x82"):
        raise ValueError("missing or invalid PNG end marker")
    with Image.open(BytesIO(data), formats=["PNG"]) as image:
        if image.width > 4096 or image.height > 4096 or image.is_animated:
            raise ValueError("expected a single PNG up to 4096 x 4096")
        image.verify()
    with Image.open(BytesIO(data), formats=["PNG"]) as image:
        pixels = image.convert("RGBA")
    if pixels.getbbox() is None or pixels.getcolors(1):
        raise ValueError("blank image")
    pixels.info.clear()
    return pixels


def pixels(expected, actual, diff):
    # Union all four channel masks. A single changed channel counts as one pixel.
    channels = ImageChops.difference(expected, actual).split()
    mask = channels[0]
    for channel in channels[1:]:
        mask = ImageChops.lighter(mask, channel)
    bounds = mask.getbbox()
    if not bounds:
        return {}
    mask = mask.point([0] + [255] * 255)
    count = mask.histogram()[255]
    highlight = actual.convert("L").point(lambda level: level * 0.55).convert("RGB")
    highlight.paste("#ff1477", mask=mask)
    highlight.save(diff)
    return dict(changed=count, percent=count * 100 / (actual.width * actual.height),
                bounds=bounds, diff=diff.name)


def scenario(name, size, actual_dir, expected_dir, report):
    problems, images = [], {}
    row = dict(name=name, size=size, errors=problems)
    for key, folder in (("actual", actual_dir), ("expected", expected_dir)):
        if folder is None:
            continue
        try:
            image = decode(read_file(folder / f"{name}.png", 16 << 20))
            target = report / f"{key}-{name}.png"
            image.save(target)
            images[key] = image
            row[key] = target.name
            row[key + "_size"] = image.size
            if image.size != size:
                problems.append(f"{key} is {image.size}, required {size}")
        except FileNotFoundError:
            problems.append(f"{key} missing")
        except Exception as error:
            problems.append(f"{key} unreadable ({error})")
    if len(images) == 2:
        if images["actual"].size != images["expected"].size:
            problems.append("dimensions differ, cannot compute a pixel diff")
        else:
            try:
                row.update(pixels(images["expected"], images["actual"], report / f"diff-{name}.png"))
            except Exception as error:
                # Keep the readable images linked even if rendering the diff failed.
                problems.append(f"comparison error ({error})")
            if "changed" in row:
                row["diff_size"] = images["actual"].size
                problems.append("pixels changed")
    row["status"] = "failed" if problems else ("candidate" if expected_dir is None else "passed")
    return row


def view(row):
    parts = [f'<article class="{row["status"]}"><h2>{escape(row["name"])} · {row["status"]}</h2>']
    parts.extend(f'<p>{escape(error)}</p>' for error in row["errors"])
    if "changed" in row:
        parts.append(f'<p>{row["changed"]:,} pixels changed ({row["percent"]:.6f}%) · '
                     f'box {row["bounds"]} (left, top, exclusive right and bottom)</p>')
    parts.append('<div class="images">')
    for key in ("expected", "actual", "diff"):
        if row["status"] == "candidate" and key != "actual":
            continue
        parts.append(f'<figure><strong>{key.title()}</strong>')
        if key in row:
            url = escape(row[key])
            width, height = row.get(key + "_size", row["size"])
            parts.append(f' · {width} × {height}<a href="{url}"><img src="{url}" alt="{key}"></a>')
        else:
            text = "Unavailable"
            if key == "diff" and row["status"] == "passed":
                text = "Identical pixels"
            parts.append(f'<p>{text}</p>')
        parts.append('</figure>')
    return "".join(parts) + "</div></article>"


def compare(actual, expected, report, metadata, errors):
    check_scenarios()
    if expected and (expected.resolve().is_relative_to(report.resolve())
                     or report.resolve().is_relative_to(expected.resolve())):
        raise ValueError("report overlaps baselines")
    report.mkdir()  # Must be a new directory, never a reused or linked destination.
    rows = []
    for name, size in SCENARIOS.items():
        try:
            rows.append(scenario(name, size, actual, expected, report))
        except Exception as error:
            rows.append(dict(name=name, status="failed", errors=[f"comparison error ({error})"]))
    rows.sort(key=lambda row: row["status"] != "failed")
    counts = Counter(row["status"] for row in rows)
    headline = (f'{counts["failed"]} failed · {counts["candidate"]} unapproved candidates · '
                f'{counts["passed"]} passed')
    if errors:
        headline = "Run failed · " + headline
    failures = [row["name"] for row in rows if row["status"] == "failed"]
    summary = dict(metadata=metadata, errors=errors, failures=failures,
                   headline=headline, scenarios=rows)
    (report / "summary.json").write_text(json.dumps(summary, indent=2), encoding="utf-8")
    page = """<!doctype html><html lang="en"><meta charset="utf-8">
<meta name="viewport" content="width=device-width">
<meta http-equiv="Content-Security-Policy" content="default-src 'none'; img-src 'self' file:; style-src 'unsafe-inline'">
<title>ThickMarks visual review</title>
<style>
body {background:#182028; color:#edf2f5; font:16px/1.5 system-ui; margin:3vw}
article,pre {padding:1rem 2rem; background:#25313b; margin:1rem 0; border-radius:8px}
article {border-top:4px solid #59cfaf}
.failed,.failed h2 {color:#ff908e; border-color:currentColor}
.candidate {border-color:#ffd65a}
.candidate figure {max-width:1180px; margin:auto}
.images {display:grid; grid-template-columns:repeat(auto-fit,minmax(min(100%,320px),1fr));gap:18px}
figure {margin:0; color:#edf2f5}
img {display:block; width:100%; margin-top:.6rem; cursor:zoom-in}
pre {overflow:auto}
</style><h1>ThickMarks visual review</h1>"""
    page += f"<h2>{headline}</h2>"
    page += "".join(f'<p class="failed">{escape(error)}</p>' for error in errors)
    page += f'<pre>{escape(json.dumps(metadata, indent=2))}</pre>'
    page += "<p>Open any image at full resolution. Pink marks every changed pixel.</p>"
    page += "".join(map(view, rows)) + "</html>"
    (report / "index.html").write_text(page, encoding="utf-8")
    return summary
