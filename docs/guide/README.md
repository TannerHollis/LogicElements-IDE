# How the guide is made

[LogicElements-IDE-Guide.pdf](LogicElements-IDE-Guide.pdf) and the website are built from the Markdown files in `pages/` and the screenshots in `figures/`.

```
python docs/guide/build.py          # the PDF and the website
python docs/guide/build.py --web    # only the website
```

You need Microsoft Edge, Google Chrome, or Chromium, and Python with `pillow` and `pypdfium2`. The website alone needs only `pillow`. The script stops with an error if a page is too full, a figure is missing, or a link leads nowhere.

On Linux, the command is usually `python3`.

## The website

The website goes to `build/site`, which isn't in the repository. To look at it, run the following command and open <http://localhost:8000>. The site can stay open while you build it again.

```
python -m http.server --directory build/site
```

After a merge into `main`, `.github/workflows/guide.yml` builds the site and publishes it on GitHub Pages. It copies the PDF as it is, so build that before you commit.

Each page of the PDF is a page of the site, with the same number. Its address comes from the name in braces: `{#wires}` becomes `wires.html`. Titles and numbers can change without breaking a link, but a name shouldn't. The code is in `web/`: `make.py` writes the pages, and `site.css` and `site.js` give them their look and the search.

## Writing a page

Each `# Title {#name}` starts a page, and everything has to fit on it. A line with `===` starts the right column.

| Write | To get |
| --- | --- |
| `{#name figure}` | A wide right column, for a large screenshot |
| `{#name wide}` | One column |
| `{p:name}` | The number of that page, as a link |
| `[[Ctrl+S]]` | Keys |
| `![Caption](file.png){crop=50 w=80}` | A figure: the top half of the file, at 80% of the width |
| `> Text` | A note between two lines |
| `{theme}` | The name of the theme in the figures: Studio Light, or on dark pages of the website Visual Studio Dark |
| `@flow`, `@slots`, `@window` | A drawing from `build.py` |

The list of keys comes from [SHORTCUTS.md](../SHORTCUTS.md) and [HDL_EDITOR.md](../HDL_EDITOR.md), and the list of elements from `figures/elements.json`.

## Taking the screenshots again

```
LogicElements-IDE --capture-guide docs/guide/figures
LogicElements-IDE --capture-guide docs/guide/figures/dark vs_dark
```

The website shows the second set in dark mode, so take both. The first command also writes `elements.json`. To keep your own settings and modules out of the pictures, set `LOGICELEMENTS_USER_DIR` to an empty folder first. The code is in `src/test/GuideScreenshots.cpp`.
