# Theme editor

A GUI.Forms theme-sheet editor:

- **Click to see the rules.** With Inspect on, a click on a control of the
  specimen highlights, in the sheet, the rules that style it (the compiled
  theme's rule provenance: the winning rule per field), and moves the caret
  to the first. F8 stepping through the findings comes from gfedit's code
  editor.
- **Compile.** The button above the rule text compiles the sheet onto the
  chosen base with the stock anatomies and built-in effects, says whether it
  is legal, marks each finding in the text, and shows a legal sheet on the
  specimen (a theme override on the specimen only; the editor keeps its own
  theme).
- **The base.** The picker beside Compile chooses what the sheet compiles
  onto: none (the sheet stands alone, over the engine's defaults), GUI.Theme
  Depth, GUI.Theme Color, or any other theme GUI.Forms' registry lists
  (`built_in_themes()`), Classic among them. A new sheet starts on Depth.
  Save records the base in `theme.json` beside the sheet (`"base"`, and
  `"base-variant": "color"` for Color), so the folder loads as a theme
  package on that base (read and written with the SDK's stx_json); a
  package's own `theme.json`, or one that is not JSON, is never replaced, and
  one folder's manifest names one sheet. Opening a sheet takes the base its
  `theme.json` names, and a sheet without one stands alone. Changing the
  base compiles again, so the specimen and the rule highlights follow it.
- **The small bar.** Save, undo, redo, search and find are the code editor's
  own bar (Ctrl+S saves; an untitled sheet asks where).
- **The divider.** Drag the divider between the specimen and the rule
  text; the specimen's cards (more stock controls per page) wrap to the
  width they get, so no control is cut off.
- **Captures, for automated use only.** `theme-editor --screenshots <dir>`
  writes the editor in a few states; the hidden command Ctrl+Shift+F12
  writes every page and every control on a contact sheet (`controls.png`
  plus `controls.json`, shelves per page) to a chosen folder, as PNG at the
  window's scale. There are no capture buttons.
- **The palette, one call, no window.** `theme-editor --palette
  <sheet-or-theme> --out <dir> [--scheme light|dark|both] [--scale 1,2]
  [--states all|<name>,...] [--fonts <dir>] [--base none|depth|color|<theme
  id>]` compiles the sheet (or a theme package directory) onto the base
  `--base` names, none by default, and exits non-zero with its findings when it is
  refused; otherwise it draws every stock control GUI.Forms registers
  (`stock_control_anatomies()`, never hand-made forms) in every state its
  anatomy declares, in each scheme and scale, through GUI.Forms' windowless
  raster (`OffscreenRaster`). Nothing is shown or activated. It writes one
  contact sheet per registry family, an overview of every control at rest,
  and `palette.json` (control, family, state, route, status, scheme, scale,
  sheet, place, pixel hash, whether the state differs from rest, and the
  sheet's rules that style the control). States are shown through the
  controls' own values or as GUI.Forms specimen states, never by faked
  input (`src/palette.hpp`). Sample content, sizes and dates come from
  GUI.Forms' stock specimens (fixed values, no wall-clock "today"). The
  `palette` test fails when a registered control or one of its declared
  states is missing from the manifest, or when a control comes out
  near-uniform at rest (an empty specimen) without a stated reason.

## Branding

As every program in this repository: "MALKUTH SOFTWARE CONSULTING" in the
title bar and the licence line along the top (PolyForm Noncommercial 1.0.0),
from the shared helper in `../branding` (`malkuth_branding`). No splash, no
nag.

## Layout

| Path | What |
|---|---|
| `src/theme_editor_view.*` | The window's content and the flow above |
| `src/editor_panes.*` | The divider's two sides: the preview and the rule text |
| `src/specimen_stage.*` | The specimen pages (`forms/specimen_*.form`) and hit testing |
| `src/sheet_compiler.*` | The preview package and the Compile verdict |
| `src/theme_base.*` | The bases a sheet compiles onto, from the registry |
| `src/sheet_manifest.*` | The `theme.json` that records a saved sheet's base |
| `src/screencap.*`, `src/capture_sheet.*` | Captures, the contact sheet layout and composition |
| `src/palette.*` | The windowless palette: arguments, captures, sheets and manifest |
| `src/png_writer.*` | Captures to PNG through stx_png (the hosts' encoder) |
| `themes/theme_editor/` | The editor's own theme package |
| `tests/` | `core` (windowless pieces), `view` (a headless window) and `palette` (arguments and completeness) |

## Building

The editor links the prebuilt GUI.Forms SDK the repository's `devkit.toml`
pins and compiles none of GUI.Forms; see the repository's README. From the
repository root, every tool at once, or the editor alone:

```text
cmake -S . -B .build/tools
cmake --build .build/tools
ctest --test-dir .build/tools --output-on-failure

cmake -S theme-editor -B .build/theme-editor
cmake --build .build/theme-editor
ctest --test-dir .build/theme-editor --output-on-failure
```

gfedit's code editor is consumed from a pinned gfedit revision
(`dependencies.json`, fetched by CMake), never copied: its `CodeEditor`, its
overview strip, the bridge that turns the theme compiler's findings and rule
provenance into the editor's marks, and its highlighter, which lexes the
sheet as CSS (`.css`, `.theme.css`) and forms as XML (`.form`,
`.control`). Pass `-DGFEDIT_SOURCE_DIR=<checkout>` to use a local checkout;
a checkout at another revision is used with a warning.

## Licence

PolyForm Noncommercial 1.0.0, as the repository (`../LICENSE`).
