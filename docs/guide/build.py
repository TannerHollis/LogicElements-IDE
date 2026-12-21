"""Build the LogicElements IDE guide: pages/*.md and figures/ become a PDF and a website.

    python docs/guide/build.py          # writes LogicElements-IDE-Guide.pdf and the website
    python docs/guide/build.py --web    # only the website, in build/site

The PDF needs Microsoft Edge or Google Chrome, and the Python packages pillow and pypdfium2. The website needs only pillow.
README.md describes the Markdown that it understands.
"""

from __future__ import annotations

import html
import json
import re
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

from PIL import Image

from web import make

HERE = Path(__file__).resolve().parent
FIGURES = HERE / "figures"
CROPPED = HERE / "build"
NAME = "LogicElements-IDE-Guide"
SITE = HERE.parents[1] / "build" / "site"

# The signal colors of the Studio Light theme, one for each part
WIRES = {"bool": "#CF222E", "int": "#0969DA", "float": "#1A7F37", "complex": "#8250DF", "live": "#9A6700", "plain": "#57606A"}
PARTS = [("1-start", "Getting started", "bool"), ("2-draw", "Drawing a sheet", "int"), ("3-reuse", "Reusing your work", "float"),
         ("4-run", "Building and running", "complex"), ("5-record", "Recording", "live"), ("6-lookup", "Looking things up", "plain")]
FIRST_PAGE = 3  # after the cover and the contents

problems: list[str] = []
page_of: dict[str, tuple[int, str]] = {}


# --- Text inside a line ---------------------------------------------------------------------------------------------

def keys(text: str) -> str:
    """Ctrl+Shift+S, with each key in a frame. The last plus in Ctrl++ is a key."""
    parts = re.findall(r"\+$|[^+]+", text)
    return '<span class="keys">' + "".join(f"<kbd>{html.escape(p)}</kbd>" for p in parts) + "</span>"


def reference(name: str) -> str:
    if name not in page_of:
        problems.append(f"no page is called {name!r}")
        return "?"
    number, wire = page_of[name]
    return f'<a class="ref" style="--wire:{WIRES[wire]}" href="#{name}">{number}</a>'


def inline(text: str) -> str:
    kept: list[str] = []

    def keep(markup: str) -> str:
        kept.append(markup)
        return f"\x00{len(kept) - 1}\x00"

    text = re.sub(r"`([^`]+)`", lambda m: keep(f"<code>{html.escape(m[1])}</code>"), text)
    text = re.sub(r"\[\[(.+?)\]\]", lambda m: keep(keys(m[1])), text)
    text = re.sub(r"\{p:([\w-]+)\}", lambda m: keep(reference(m[1])), text)
    text = re.sub(r"@swatch\((\w+)\)", lambda m: keep(f'<i class="swatch" style="background:{WIRES[m[1]]}"></i>'), text)
    text = text.replace("{theme}", keep('<span class="theme-name">Studio Light</span>'))
    text = re.sub(r"\[([^\]]+)\]\((https?://[^)]+)\)", lambda m: keep(f'<a href="{html.escape(m[2])}">{html.escape(m[1])}</a>'), text)
    text = html.escape(text, quote=False)
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    text = re.sub(r"\*(.+?)\*", r"<em>\1</em>", text)
    return re.sub(r"\x00(\d+)\x00", lambda m: kept[int(m[1])], text)


# --- Figures --------------------------------------------------------------------------------------------------------

def figure(caption: str, name: str, options: str) -> str:
    """crop, top: where the part to keep ends and starts, in percent of the height. zoom, left: the same for the width. w: width. h: greatest height, in inches."""
    o = dict(re.findall(r"(\w+)=([\d.]+)", options or ""))
    source = FIGURES / name
    if not source.exists():
        problems.append(f"missing figure {name}")
        return ""
    if o.keys() & {"crop", "top", "zoom", "left"}:
        source = CROPPED / name
        for file in (name, f"dark/{name}"):  # the website shows the dark one too
            if (FIGURES / file).exists():
                picture = Image.open(FIGURES / file)
                w, h = picture.size
                picture.crop((int(w * float(o.get("left", 0)) / 100), int(h * float(o.get("top", 0)) / 100), int(w * float(o.get("zoom", 100)) / 100),
                              int(h * float(o.get("crop", 100)) / 100))).save(CROPPED / file)
    style = "".join((f"width:{o['w']}%;" if "w" in o else "", f"max-height:{o['h']}in;" if "h" in o else ""))
    text = f"<figcaption>{inline(caption)}</figcaption>" if caption else ""
    return f'<figure><img src="{source.relative_to(HERE).as_posix()}" style="{style}" alt="">{text}</figure>'


FIGURE = re.compile(r"!\[(.*?)\]\((\S+?)\)(?:\{(.*?)\})?")


# --- Drawings -------------------------------------------------------------------------------------------------------

def block(x: int, y: int, w: int, h: int, title: str, lines: list[str]) -> str:
    """An element as the program draws it: a gray title over a white body."""
    out = (f'<rect x="{x}" y="{y}" width="{w}" height="{h}" rx="5" fill="#fff" stroke="#8c959f"/>'
           f'<path d="M{x + .5} {y + 22}V{y + 5}q0-4.5 4.5-4.5h{w - 10}q4.5 0 4.5 4.5v17z" fill="#eaecef"/>'
           f'<text x="{x + w / 2}" y="{y + 15.5}" text-anchor="middle" class="t">{title}</text>')
    for i, line in enumerate(lines):
        out += f'<text x="{x + w / 2}" y="{y + 40 + 15 * i}" text-anchor="middle">{line}</text>'
    return out


def wire(x1: float, y1: float, x2: float, y2: float, color: str, width: float = 2) -> str:
    """Square pin, curve, round pin, as on a sheet."""
    bend = abs(x2 - x1) / 2
    return (f'<path d="M{x1} {y1}C{x1 + bend} {y1} {x2 - bend} {y2} {x2} {y2}" fill="none" stroke="{color}" stroke-width="{width}"/>'
            f'<rect x="{x1 - 4}" y="{y1 - 4}" width="8" height="8" fill="{color}"/><circle cx="{x2}" cy="{y2}" r="4.5" fill="{color}"/>')


def flow() -> str:
    return ('<svg class="drawing" viewBox="0 0 470 100">'
            + block(1, 14, 128, 72, "Sheet", ["you draw it", ".lep"])
            + block(171, 14, 128, 72, "Compiler", ["press F7", ".lebin"])
            + block(341, 14, 128, 72, "Board", ["runs it", "every scan"])
            + wire(129, 58, 171, 58, WIRES["bool"]) + wire(299, 58, 341, 58, WIRES["bool"]) + "</svg>")


def slots() -> str:
    red, gray = WIRES["bool"], "#8c959f"
    return ('<svg class="drawing" viewBox="0 0 470 178">'
            + block(1, 50, 110, 62, "IDE", ["new version"])
            + block(200, 1, 130, 50, "Slot 0", ["running"]) + block(200, 63, 130, 50, "Slot 1", ["idle"])
            + block(200, 125, 130, 50, "Slot 2", ["idle"])
            + block(390, 1, 79, 50, "Outputs", [""])
            + wire(111, 88, 200, 98, WIRES["complex"]) + wire(330, 36, 390, 36, red)
            + f'<text x="152" y="128" text-anchor="middle" fill="{gray}">Auto picks</text>'
            + f'<text x="152" y="142" text-anchor="middle" fill="{gray}">an idle slot</text></svg>')


def window() -> str:
    marks = [(16, 28), (41, 50), (86, 34), (33, 88), (42, 11.8), (90, 11.8)]
    pins = "".join(f'<b style="left:{x}%;top:{y}%">{i}</b>' for i, (x, y) in enumerate(marks, 1))
    return f'<div class="marked"><img src="figures/window.png" alt="">{pins}</div>'


def cover() -> str:
    c = list(WIRES.values())
    wires = ""
    for i, color in enumerate(c[:5]):
        y = 372 + 52 * i
        wires += (f'<path d="M-10 {130 + 22 * i}C{330 - 26 * i} {130 + 22 * i} {250 + 26 * i} {y} 620 {y}" fill="none" stroke="{color}" stroke-width="9"/>'
                  f'<circle cx="620" cy="{y}" r="14" fill="{color}"/><circle cx="620" cy="{y}" r="6" fill="#fff"/>')
    names = "".join(f'<text x="648" y="{379 + 52 * i}" class="pin">{p[1]}</text>' for i, p in enumerate(PARTS[:5]))
    return f'''<section class="cover" id="cover"><svg viewBox="0 0 1100 850">
<defs><pattern id="dots" width="25" height="25" patternUnits="userSpaceOnUse"><circle cx="12.5" cy="12.5" r="1.1" fill="#b6bcc4"/></pattern></defs>
<rect width="1100" height="850" fill="url(#dots)"/>
<rect x="620" y="262" width="390" height="368" rx="14" fill="#fff" stroke="#24292f" stroke-width="3"/>
<path d="M621.500 322V276q0-12.500 12.500-12.500h362q12.500 0 12.500 12.500v46z" fill="#eaecef"/>
<text x="815" y="301" text-anchor="middle" class="head">IDE</text>{wires}{names}
<path d="M1010 476H1110" stroke="{c[0]}" stroke-width="9"/><rect x="997" y="463" width="26" height="26" fill="{c[0]}"/><rect x="1004" y="470" width="12" height="12" fill="#fff"/>
<rect x="70" y="655" width="640" height="135" fill="#fff"/>
<text x="76" y="712" class="title">LogicElements IDE</text><text x="78" y="758" class="sub">How to draw, build, and watch a circuit</text></svg></section>'''


# --- Tables made from other files -----------------------------------------------------------------------------------

def key_rows(path: Path, heading: str) -> list[tuple[str, str]]:
    text = path.read_text("utf-8").split(f"## {heading}\n", 1)[1].split("\n## ", 1)[0]
    return [(a.strip(), b.strip()) for a, b in re.findall(r"^\| (.+?) \| (.+?) \|$", text, re.M) if a not in ("Key", "---")]


def key_table(title: str, rows: list[tuple[str, str]]) -> str:
    def cell(k: str) -> str:
        return ", ".join(keys(p) if re.match(r"(Ctrl|Shift|F\d|Esc|Delete|Tab)", p) and "arrow" not in p else html.escape(p)
                        for p in k.split(", ")) if k != "Ctrl+," else '<span class="keys"><kbd>Ctrl</kbd><kbd>,</kbd></span>'
    body = "".join(f"<tr><td>{cell(k)}</td><td>{inline(v)}</td></tr>" for k, v in rows)
    return f'<div class="group"><h2>{title}</h2><table>{body}</table></div>'


def all_keys() -> str:
    shortcuts, editor = HERE.parent / "SHORTCUTS.md", HERE.parent / "HDL_EDITOR.md"
    return ('<div class="keygroups">' + "".join(key_table(t, key_rows(shortcuts, t)) for t in ("Project", "Board", "Panels", "Sheet"))
            + key_table("HDL editor", key_rows(editor, "Keys")) + "</div>")


def element_groups() -> dict[str, list[dict]]:
    groups: dict[str, list[dict]] = {}
    for e in json.loads((FIGURES / "elements.json").read_text("utf-8")):
        if e["type"] not in ("Module", "CODE_BLOCK"):
            groups.setdefault(e["category"], []).append(e)
    return {g: sorted(found, key=lambda e: e["name"].lower()) for g, found in groups.items()}


def elements() -> str:
    body = "".join(f'<div class="group"><h2>{html.escape(g)}</h2>' + "".join(f"<div>{html.escape(e['name'])}</div>" for e in found) + "</div>"
                   for g, found in element_groups().items())
    link = "https://github.com/TannerHollis/LogicElements-IDE/blob/main/docs/ELEMENTS.md"
    return f'<p>The <a href="{link}">element reference</a> describes the pins and settings of each one, and so does {keys("F1")} in the program.</p><div class="elements">{body}</div>'


DRAWINGS = {"@flow": flow, "@slots": slots, "@window": window, "@keys": all_keys, "@elements": elements,
            "@hdlkeys": lambda: key_table("Keys", [r for r in key_rows(HERE.parent / "HDL_EDITOR.md", "Keys") if "size" not in r[1]])}


# --- Blocks ---------------------------------------------------------------------------------------------------------

def cells(line: str) -> list[str]:
    return [inline(c.strip()) for c in line.strip().strip("|").split("|")] if not line.startswith("|  |") else [""] + cells(line[3:])


def blocks(text: str, where: str) -> str:
    out: list[str] = []
    lines = text.strip("\n").split("\n")
    i = 0

    def take(start: str) -> list[str]:
        nonlocal i
        first = i
        while i < len(lines) and re.match(start, lines[i]):
            i += 1
        return lines[first:i]

    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
        elif line.startswith("```"):
            end = next(j for j in range(i + 1, len(lines)) if lines[j].startswith("```"))
            out.append(f"<pre>{html.escape(chr(10).join(lines[i + 1:end]))}</pre>")
            i = end + 1
        elif line.startswith("## "):
            out.append(f"<h2>{inline(line[3:])}</h2>")
            i += 1
        elif line.startswith("|"):
            rows = take(r"\|")
            head = "".join(f"<th>{c}</th>" for c in cells(rows[0]))
            body = "".join("<tr>" + "".join(f"<td>{c}</td>" for c in cells(r)) + "</tr>" for r in rows[2:])
            out.append(f"<table><tr>{head}</tr>{body}</table>")
        elif re.match(r"\d+\. ", line):
            out.append("<ol>" + "".join(f"<li>{inline(r.split('. ', 1)[1])}</li>" for r in take(r"\d+\. ")) + "</ol>")
        elif line.startswith("- "):
            out.append("<ul>" + "".join(f"<li>{inline(r[2:])}</li>" for r in take("- ")) + "</ul>")
        elif line.startswith("> "):
            out.append(f'<p class="note">{inline(" ".join(r[2:] for r in take("> ")))}</p>')
            i += 0
        elif line.startswith("@pair"):
            out.append('<div class="pair">' + "".join(figure(*m) for m in FIGURE.findall(line)) + "</div>")
            i += 1
        elif line.startswith("@"):
            if line not in DRAWINGS:
                problems.append(f"{where}: unknown drawing {line}")
            out.append(DRAWINGS.get(line, str)())
            i += 1
        elif FIGURE.match(line):
            out.append(figure(*FIGURE.match(line).groups()))
            i += 1
        else:
            paragraph = " ".join(take(r"(?!\||@|>|#|```|- |\d+\. |!\[)\S"))
            caption = re.fullmatch(r"\*([^*].*[^*])\*", paragraph)
            out.append(f'<p class="caption">{inline(caption[1])}</p>' if caption else f"<p>{inline(paragraph)}</p>")
    return "\n".join(out)


def read_pages() -> list[dict]:
    pages = []
    for file, part, color in PARTS:
        text = (HERE / "pages" / f"{file}.md").read_text("utf-8")
        for chunk in re.split(r"^(?=# )", text, flags=re.M):
            if not chunk.strip():
                continue
            head, body = chunk.split("\n", 1)
            m = re.fullmatch(r"# (.+?) \{#([\w-]+)( wide| figure)?\}", head)
            if not m:
                sys.exit(f"{file}: can't read the title {head!r}")
            page = dict(title=m[1], id=m[2], layout={" wide": "wide", " figure": "two figure"}.get(m[3], "two"), part=part, wire=color, body=body, number=FIRST_PAGE + len(pages))
            page_of[page["id"]] = (page["number"], color)
            pages.append(page)
    return pages


def columns(page: dict) -> list[str]:
    return [blocks(c, page["id"]) for c in re.split(r"^===$", page["body"], flags=re.M)]


def render(page: dict) -> str:
    body = "".join(f"<div>{c}</div>" for c in columns(page))
    return (f'<section id="{page["id"]}" style="--wire:{WIRES[page["wire"]]}"><i class="run"></i><i class="stub"></i>'
            f'<h1>{inline(page["title"])}</h1><div class="{page["layout"]}">{body}</div>'
            f'<b class="number">{page["number"]}</b><span class="part">{page["part"]}</span></section>')


def contents(pages: list[dict]) -> str:
    out = ""
    for _, part, color in PARTS:
        rows = "".join(f'<a href="#{p["id"]}"><b>{p["number"]}</b>{html.escape(p["title"])}</a>' for p in pages if p["part"] == part)
        out += f'<div class="branch" style="--wire:{WIRES[color]}"><h2>{part}</h2>{rows}</div>'
    return f'<section class="contents" id="contents"><h1>Contents</h1><div class="branches">{out}</div></section>'


def browser() -> str:
    for folder in ("C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe", "C:/Program Files/Microsoft/Edge/Application/msedge.exe",
                   "C:/Program Files/Google/Chrome/Application/chrome.exe"):
        if Path(folder).exists():
            return folder
    for name in ("msedge", "microsoft-edge", "google-chrome", "chromium", "chromium-browser"):
        if found := shutil.which(name):
            return found
    sys.exit("Microsoft Edge, Google Chrome, or Chromium is needed to make the PDF.")


def website(pages: list[dict]) -> None:
    make.write([p | {"html": "\n".join(columns(p))} for p in pages], element_groups(), SITE, HERE / f"{NAME}.pdf", problems)


def report() -> None:
    for p in dict.fromkeys(problems):
        print("problem:", p)


def main() -> None:
    (CROPPED / "dark").mkdir(parents=True, exist_ok=True)
    pages = read_pages()
    if "--web" in sys.argv[1:]:
        website(pages)
        report()
        sys.exit(bool(problems))
    import pypdfium2  # only the PDF needs it
    body = cover() + contents(pages) + "".join(render(p) for p in pages)
    page = CROPPED.parent / f"{NAME}.html"
    page.write_text(f'<!doctype html><html lang="en"><meta charset="utf-8"><title>LogicElements IDE guide</title>'
                    f'<link rel="stylesheet" href="guide.css"><body>{body}</body></html>', "utf-8")
    pdf = HERE / f"{NAME}.pdf"
    pdf.unlink(missing_ok=True)
    with tempfile.TemporaryDirectory(ignore_cleanup_errors=True) as profile:
        subprocess.run([browser(), "--headless", "--disable-gpu", f"--user-data-dir={profile}", "--no-pdf-header-footer",
                        "--generate-pdf-document-outline", "--virtual-time-budget=20000", f"--print-to-pdf={pdf}", page.as_uri()],
                       check=True, capture_output=True, timeout=180)
    if not pdf.exists():
        sys.exit("The browser didn't write a PDF.")
    document = pypdfium2.PdfDocument(pdf)
    expected = len(pages) + FIRST_PAGE - 1
    if len(document) != expected:
        # A page that is too full pushes the rest down, so the first wrong number shows which one it is
        for p in pages:
            found = document[p["number"] - 1].get_textpage().get_text_bounded() if p["number"] <= len(document) else ""
            if p["title"].split()[0] not in found or p["part"] not in found:
                problems.append(f"page {p['number']} ({p['id']}) is too full")
                break
        problems.append(f"{len(document)} pages instead of {expected}")
    website(pages)
    report()
    print(f"{pdf.name}: {len(document)} pages, {pdf.stat().st_size / 1e6:.1f} MB")
    sys.exit(bool(problems))


if __name__ == "__main__":
    main()
