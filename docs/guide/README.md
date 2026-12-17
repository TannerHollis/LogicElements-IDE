# How the guide is made

[LogicElements-IDE-Guide.pdf](LogicElements-IDE-Guide.pdf) is built from the Markdown files in `pages/` and the screenshots in `figures/`.

```
python docs/guide/build.py
```

You need Microsoft Edge, Google Chrome, or Chromium, and Python with `pillow` and `pypdfium2`. The script stops with an error if a page is too full, a figure is missing, or a link leads nowhere.

On Linux, the command is usually `python3`.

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
| `@flow`, `@slots`, `@window` | A drawing from `build.py` |

The list of keys comes from [SHORTCUTS.md](../SHORTCUTS.md) and [HDL_EDITOR.md](../HDL_EDITOR.md), and the list of elements from `figures/elements.json`.

## Taking the screenshots again

```
LogicElements-IDE --capture-guide docs/guide/figures
```

This also writes `elements.json`. To keep your own settings and modules out of the pictures, set `LOGICELEMENTS_USER_DIR` to an empty folder first. The code is in `src/test/GuideScreenshots.cpp`.
