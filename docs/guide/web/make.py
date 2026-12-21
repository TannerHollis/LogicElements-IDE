"""Writes the guide as a website, one file per page of the PDF. build.py calls it, and hands over the pages that it has read."""

from __future__ import annotations

import html
import json
import re
from pathlib import Path

from PIL import Image

HERE = Path(__file__).resolve().parent
GUIDE = HERE.parent
CODE = "https://github.com/TannerHollis/LogicElements-IDE"
ADDRESS = "https://tannerhollis.github.io/LogicElements-IDE/"
NAME = "LogicElements IDE guide"
ABOUT = "How to draw a circuit, build it, send it to a board, and watch it run."

# Runs before the page is drawn, so that it doesn't flash in the wrong colors
THEME = "try{var t=localStorage.getItem('theme');if(t)document.documentElement.dataset.theme=t}catch(e){}"


def plain(text: str) -> str:
    """HTML as text for the search and for descriptions."""
    text = re.sub(r"<svg.*?</svg>|<a class=\"here\".*?</a>|<span class=\"in-dark\">.*?</span>", " ", text, flags=re.S)
    text = re.sub(r'(?<!age )(?<!ages )(?<!to )<a class="ref[^>]*>.*?</a>', "", text)  # a number alone says nothing outside of its page
    text = text.replace("</kbd><kbd>", "+")
    text = re.sub(r"</(?:p|li|td|th|tr|div|h\d|pre|figcaption|span)>|<br>", " ", text)
    text = re.sub(r"\s+", " ", html.unescape(re.sub(r"<[^>]+>", "", text))).strip()
    return re.sub(r" ([.,;:])(?= |$)", r"\1", text)


def file_name(page: dict) -> str:
    """The name in {#braces}, so that an address stays the same when the page moves or gets another title."""
    return page["id"] + ".html"


def unique(words: str, taken: set[str]) -> str:
    words = words.replace("++", "+plus").replace("+-", "+minus")
    slug = re.sub(r"[^a-z0-9]+", "-", words.lower()).strip("-")[:48].strip("-") or "part"
    found, n = slug, 2
    while found in taken:
        found, n = f"{slug}-{n}", n + 1
    taken.add(found)
    return found


# --- From the page of the PDF to a page of the website --------------------------------------------------------------

def themed(m: re.Match[str]) -> str:
    """A picture, once for each theme. A click opens it alone, since a window is wider than the text. site.css shows one of the two."""
    source, alt = m.group(1), m.group(2)
    folder, _, name = source.rpartition("/")
    out = ""
    for theme, file in (("light", f"{folder}/{name}"), ("dark", f"{folder}/dark/{name}")):
        with Image.open(GUIDE / file) as picture:
            width, height = picture.size
        about = html.escape(alt or "Picture of the program", quote=True)
        out += (f'<a class="in-{theme}" href="figures/{theme}/{name}"><img src="figures/{theme}/{name}" width="{width // 2}" height="{height // 2}" '
                f'loading="lazy" alt="{about}"></a>')
    return out


def pictures_of(body: str) -> list[str]:
    return re.findall(r'<img src="([^"]+)"', body)


def element_tables(groups: dict[str, list[dict]]) -> str:
    """The PDF has room for the names only."""
    out = ""
    for group, found in groups.items():
        rows = "".join(f'<tr id="row-{e["type"].lower().replace("_", "-")}"><td>{html.escape(e["name"])}</td><td><code>{html.escape(e["type"])}</code></td>'
                       f'<td>{html.escape(e["what"])}</td></tr>' for e in found)
        out += f'<h2>{html.escape(group)}</h2><table class="listing"><tr><th>Element</th><th>Type</th><th>What it does</th></tr>{rows}</table>'
    return out


def web_body(page: dict, pages: list[dict], groups: dict[str, list[dict]]) -> tuple[str, list[tuple[str, str]]]:
    """The body, and the sections in it as (anchor, title)."""
    titles = {p["id"]: p for p in pages}
    body = page["html"]
    body = re.sub(r'<div class="elements">.*</div>', lambda m: element_tables(groups), body, flags=re.S)
    if "marked" in body:
        body = body.replace('src="figures/window.png" alt=""', 'src="figures/window.png" alt="The window of the program, with numbers on six of its parts"')
    # A figure says what it shows below it
    body = re.sub(r'<img src="([^"]+)" style="[^"]*" alt="">(<figcaption>(.*?)</figcaption>)?',
                  lambda m: f'<img src="{m[1]}" alt="{html.escape(plain(m[3] or ""), quote=True)}">{m[2] or ""}', body)
    body = re.sub(r'<img src="([^"]+)" alt="([^"]*)">', themed, body)

    def link(m: re.Match[str]) -> str:
        to = titles[m[2]]
        return f'<a class="ref {to["wire"]}" href="{file_name(to)}" title="{html.escape(to["title"], quote=True)}" aria-label="{to["number"]}, {html.escape(to["title"], quote=True)}">'

    body = re.sub(r'<a class="ref" style="([^"]*)" href="#([\w-]+)">', link, body)
    body = body.replace('<span class="theme-name">Studio Light</span>', '<span class="in-light">Studio Light</span><span class="in-dark">Visual Studio Dark</span>')
    body = re.sub(r"<pre>(.*?)</pre>", r'<div class="code"><pre><code>\1</code></pre></div>', body, flags=re.S)

    taken = {"content", "menu"} | set(re.findall(r'id="([^"]+)"', body))
    sections: list[tuple[str, str]] = []

    def heading(m: re.Match[str]) -> str:
        anchor = unique(plain(m[1]), taken)
        sections.append((anchor, m[1]))
        return f'<h2 id="{anchor}">{m[1]}<a class="here" href="#{anchor}" aria-label="Link to this section">#</a></h2>'

    def row(m: re.Match[str]) -> str:
        """Each row gets a name, so that the search can lead to one key, message, or setting."""
        words = plain(m[1])
        return f'<tr id="{unique("row " + words, taken)}"><td>{m[1]}</td>' if words else m[0]

    body = re.sub(r"<h2>(.*?)</h2>", heading, body)
    body = re.sub(r"<tr><td>(.*?)</td>", row, body)
    body = re.sub(r"(<table.*?</table>)", r'<div class="wide">\1</div>', body, flags=re.S)
    return body, sections


def search_entries(page: dict, body: str) -> list[list[str]]:
    """What the search knows: [title, place, address, text], for each section and for each row of a table."""
    file, title, anchor, entries = file_name(page), page["title"], "", []
    pieces = re.split(r'<h2 id="([^"]+)">(.*?)</h2>', body, flags=re.S)
    for n in range(0, len(pieces), 3):
        if n:
            anchor, title = pieces[n - 2], plain(pieces[n - 1])
        text = pieces[n]
        place = f'{page["part"]}, page {page["number"]}'
        entries.append([title, f'{page["title"]}: {place}' if anchor else place, f"{file}#{anchor}" if anchor else file, plain(re.sub(r"<table.*?</table>", " ", text, flags=re.S))])
        for name, first, rest in re.findall(r'<tr id="([^"]+)"><td>(.*?)</td>(.*?)</tr>', text, flags=re.S):
            others = filter(None, (plain(c) for c in re.findall(r"<td>(.*?)</td>", rest, flags=re.S)))
            entries.append([plain(first), f'{page["title"]}: {title}' if anchor else page["title"], f"{file}#{name}", " · ".join(others)])
    return entries


# --- The frame around it --------------------------------------------------------------------------------------------

def parts(pages: list[dict]) -> list[list[dict]]:
    out: list[list[dict]] = []
    for p in pages:
        if not out or out[-1][0]["part"] != p["part"]:
            out.append([])
        out[-1].append(p)
    return out


def branches(pages: list[dict], heading: str, current: dict | None = None) -> str:
    """The contents as in the PDF: one wire for each part, and a pin for each page."""
    out = ""
    for part in parts(pages):
        rows = "".join(f'<li><a href="{file_name(p)}"{" aria-current=" + chr(34) + "page" + chr(34) if p is current else ""}><b>{p["number"]}</b>{html.escape(p["title"])}</a></li>'
                       for p in part)
        out += f'<section class="branch {part[0]["wire"]}"><{heading}>{html.escape(part[0]["part"])}</{heading}><ul>{rows}</ul></section>'
    return out


def frame(title: str, about: str, address: str, content: str, pages: list[dict], kind: str, current: dict | None = None, head: str = "") -> str:
    skip = "" if head else '<a class="skip" href="#content">Skip to the content</a>'
    title, about = html.escape(title, quote=True), html.escape(about, quote=True)
    return f'''<!DOCTYPE html>
<html lang="en"><head><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title}</title><meta name="description" content="{about}">
<meta property="og:title" content="{title}"><meta property="og:description" content="{about}">
{head}<link rel="canonical" href="{ADDRESS}{address}"><link rel="icon" href="icon.svg" type="image/svg+xml">
<script>{THEME}</script><link rel="stylesheet" href="site.css"><script src="site.js" defer></script></head>
<body class="{kind}">{skip}
<header class="bar">
<button class="open-menu" aria-expanded="false" aria-controls="menu">Pages</button>
<a class="name" href="index.html"><img src="icon.svg" alt="" width="26" height="26"><span>LogicElements IDE</span></a>
<button class="open-search"><span>Search</span> <kbd>/</kbd></button>
<nav aria-label="Tools"><a href="LogicElements-IDE-Guide.pdf" download>PDF</a><a class="code-link" href="{CODE}">GitHub</a><button class="theme">Dark</button></nav>
</header>
<nav id="menu" aria-label="Pages">{branches(pages, "h2", current)}</nav>
<main id="content">{content}</main>
<dialog class="search" aria-label="Search the guide"><input type="search" placeholder="Search, such as TON or Ctrl+S" aria-label="Search the guide" autocomplete="off" spellcheck="false"><div class="count" role="status"></div><ol class="results"></ol></dialog>
</body></html>
'''


def guide_page(pages: list[dict], n: int, body: str, sections: list[tuple[str, str]]) -> str:
    p = pages[n]
    listed = "".join(f'<li><a href="#{anchor}">{title}</a></li>' for anchor, title in sections)
    turn = ""
    for step, word in ((-1, "Previous"), (1, "Next")):
        if 0 <= n + step < len(pages):
            other = pages[n + step]
            turn += f'<a class="{word.lower()} {other["wire"]}" href="{file_name(other)}" rel="{word[:4].lower()}"><small>{word}</small>{html.escape(other["title"])}</a>'
    short = f'<details class="sections-short"><summary>On this page</summary><ul>{listed}</ul></details>' if sections else ""
    aside = f'<nav class="sections" aria-label="On this page"><div class="title">On this page</div><ul>{listed}</ul></nav>' if sections else ""
    content = (f'<article class="{p["wire"]}"><header><h1>{html.escape(p["title"])}</h1><p class="place"><b>{p["number"]}</b>{html.escape(p["part"])}</p></header>{short}{body}'
               f'<nav class="turn" aria-label="Next and previous page">{turn}</nav>'
               f'<p class="report"><a href="{CODE}/issues/new">Report a mistake on this page</a></p></article>{aside}')
    first = re.search(r"<p>(.*?)</p>", body, re.S)
    about = plain(first[1]) if first else ABOUT
    return frame(f'{p["title"]} – {NAME}', about if len(about) <= 200 else about[:199].rsplit(" ", 1)[0] + " …", file_name(p), content, pages, "page", p)


def cover(pages: list[dict]) -> str:
    """The block from the cover of the PDF: every wire that goes into it is a part of the guide."""
    first = [part[0] for part in parts(pages)][:5]
    wires = names = ""
    for i, p in enumerate(first):
        y = 92 + 46 * i
        wires += f'<path class="{p["wire"]}" d="M-10 {20 + 16 * i}C{190 - 18 * i} {20 + 16 * i} {60 + 18 * i} {y} 260 {y}"/>'
        names += (f'<a class="{p["wire"]}" href="{file_name(p)}"><rect class="row" x="272" y="{y - 21}" width="240" height="42"/><circle cx="260" cy="{y}" r="10"/>'
                  f'<circle class="hole" cx="260" cy="{y}" r="4"/><text x="286" y="{y + 7}">{html.escape(p["part"])}</text></a>')
    return (f'<svg class="cover" viewBox="0 0 600 330" role="group" aria-label="The parts of the guide"><g class="wires">{wires}<path class="bool" d="M520 184H620"/></g>'
            f'<rect class="body" x="260" y="16" width="260" height="298" rx="10"/><path class="title" d="M261 60V26q0-9 9-9h240q9 0 9 9v34z"/><text class="head" x="390" y="46" text-anchor="middle">IDE</text>'
            f'{names}<rect class="pin bool" x="510" y="174" width="20" height="20"/><rect class="hole" x="516" y="180" width="8" height="8"/></svg>')


def start_page(pages: list[dict]) -> str:
    ways = ""
    for wire, to, title, text in (
            ("bool", "first", "Draw a circuit", "One button starts a conveyor, another stops it. Seven steps, and no board needed."),
            ("complex", "connect", "Connect a board", "Plug it in, check that it fits, and upload what you drew."),
            ("plain", "trouble", "Look something up", "An error message, <a href=\"keys.html\">a key</a>, or <a href=\"elements.html\">an element</a>. To search everything, press <kbd>/</kbd>.")):
        ways += f'<div class="way {wire}"><h2><a href="{to}.html">{title}</a></h2><p>{text}</p></div>'
    content = f'''<div class="opening"><div><h1>LogicElements IDE</h1><p>{ABOUT}</p></div>{cover(pages)}</div>
<div class="ways">{ways}</div>
<div class="all">{branches(pages, "h2")}</div>'''
    return frame(NAME, ABOUT, "", content, pages, "start")


# --- Writing --------------------------------------------------------------------------------------------------------

def check(files: dict[str, bytes], problems: list[str]) -> None:
    """Every link leads to a file of the site, and to a place that exists in it."""
    ids: dict[str, set[str]] = {}
    for name, data in files.items():
        if name.endswith(".html"):
            found = re.findall(r'\sid="([^"]+)"', data.decode())
            ids[name] = set(found)
            problems += [f"website, {name}: {i!r} is there twice" for i in ids[name] if found.count(i) > 1]
    links = [(name, m) for name in ids for m in re.findall(r'(?:href|src)="([^"]+)"', files[name].decode())]
    links += [("search", entry[2]) for entry in json.loads(files["search.js"].decode().partition("=")[2].rstrip(";\n"))]
    for name, to in links:
        if not to.startswith(("http", "data:")):
            file, _, anchor = to.partition("#")
            file = file or name
            if file not in files or (anchor and anchor not in ids.get(file, ())):
                problems.append(f"website, {name}: the link {to} goes nowhere")


def write(pages: list[dict], groups: dict[str, list[dict]], folder: Path, pdf: Path, problems: list[str]) -> None:
    files: dict[str, bytes] = {}
    entries: list[list[str]] = []
    for source in {s for p in pages for s in pictures_of(p["html"])}:
        where, _, name = source.rpartition("/")
        if not (GUIDE / where / "dark" / name).exists():
            problems.append(f"figure {name} has no dark version in figures/dark")
            return
        files[f"figures/light/{name}"] = (GUIDE / source).read_bytes()
        files[f"figures/dark/{name}"] = (GUIDE / where / "dark" / name).read_bytes()
    for n, p in enumerate(pages):
        body, sections = web_body(p, pages, groups)
        entries += search_entries(p, body)
        files[file_name(p)] = guide_page(pages, n, body, sections).encode()
    files["index.html"] = start_page(pages).encode()
    lost = '<article class="plain"><header><h1>There is no such page</h1></header><p>The address may be old. Pick a page from the menu, or search with <kbd>/</kbd>.</p></article>'
    # GitHub shows this page at any wrong address, so relative links need a base
    files["404.html"] = frame(f"Page not found – {NAME}", ABOUT, "404.html", lost, pages, "page", None, f'<base href="{ADDRESS}">').encode()
    files["search.js"] = f"window.searchIndex={json.dumps(entries, ensure_ascii=False, separators=(',', ':'))};\n".encode()
    for name in ("site.css", "site.js"):
        files[name] = (HERE / name).read_bytes()
    files["icon.svg"] = (GUIDE.parents[1] / "resources" / "icons" / "app_icon.svg").read_bytes()
    if pdf.exists():
        files[pdf.name] = pdf.read_bytes()
    check(files, problems)

    # Only what changed, and the old files last: a server or a browser may have the site open, and Windows doesn't delete a folder in use
    for name, data in files.items():
        target = folder / name
        if not target.exists() or target.read_bytes() != data:
            target.parent.mkdir(parents=True, exist_ok=True)
            target.write_bytes(data)
    for old in folder.rglob("*"):
        if old.is_file() and old.relative_to(folder).as_posix() not in files:
            old.unlink()
    print(f"{folder}: {len(pages) + 2} pages, {len(entries)} entries in the search, {sum(map(len, files.values())) / 1e6:.1f} MB")
