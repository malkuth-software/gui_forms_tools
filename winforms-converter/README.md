<!-- SPDX-License-Identifier: PolyForm-Noncommercial-1.0.0 -->
<!-- Required Notice: Copyright (c) 2026 Joshuah Rainstar -->

# WinForms converter

Converts the forms of a Windows Forms project into GUI.Forms form documents.
Each form produces three files:

- **The form document** (`main-form.form`). It holds the form's structure:
  the objects, their stable IDs, their nesting, literal property values and
  `<bind>` elements.
- **The theme sheet** (`main-form.theme.css`). It holds the colours and
  fonts, under stable-ID selectors.
- **The C# binding** (`MainForm.GuiForms.g.cs`). This is a partial class of
  the form class. It finds each object by its stable ID, attaches the form
  class's handlers through `GuiForms.Interop.FormTree`
  ([csharp/FormTree.cs](csharp/FormTree.cs); add it to the converted
  project beside GUI.Forms' interop assembly), and lists as comments the
  settings a form document cannot hold.

Every setting that does not carry over exactly gets a diagnostic. Codes run
from `WF001` to `WF302`; see `conversion_diagnostics.hpp`.

## Build

The converter links the prebuilt GUI.Forms SDK the repository's
`devkit.toml` pins and compiles none of GUI.Forms; see the repository's
README. Alone:

```text
cmake -S winforms-converter -B .build/winforms-converter
cmake --build .build/winforms-converter
ctest --test-dir .build/winforms-converter
```

## Run

```text
winforms-converter list path/to/Project
winforms-converter convert path/to/Project MainForm --out converted
winforms-converter validate converted/main-form.form
winforms-converter diff converted/main-form.form edited/main-form.form
winforms-converter preview converted/main-form.form --png main-form.png --original original.png
winforms-converter tools
winforms-converter serve --mcp
```

Put `--json` before the subcommand to get the tool's structured reply
instead of its text.

## Model tools

`converter_tools.hpp` describes five tools and runs them without depending
on any transport. Each has a spec (name, description, JSON input schema and
hints), a request record and a reply record:

- `winforms.list_forms`
- `winforms.convert`
- `winforms.validate`
- `winforms.diff`
- `winforms.preview` (in `form_preview.hpp`, which needs the Application
  library)

`winforms-converter serve` is a GUI.Forms program: it registers the five
tools through GUI.Forms' public model tools
(`gui_forms/automation/tools/model_tools.hpp`,
`winforms_tool_registration.hpp`) and opens one small window. Started with
`--mcp`, GUI.Forms serves the tools to a connected model. The `tools`
subcommand prints the specs.

The tools support this loop:

1. Convert the form. `convert` also validates what it wrote.
2. Edit the document to fix what validation reports.
3. Run `diff` against the converter's output to review the edit.
4. Run `preview` to see the result beside the original.

## GUI.Forms seam

The converter reads GUI.Forms' public headers only. Everything it needs of
GUI.Forms' form language comes from GUI.Forms' form documents
(`gui_forms/forms.hpp`: the registry schema, a document's check with the
form compiler's diagnostics, and a document loaded into a window) through
one file, [src/form_documents.hpp](src/form_documents.hpp). When that API
changes, only `form_documents.cpp` and `form_documents_window.cpp` follow
it.

## What it reads

The converter reads `*.Designer.cs` files, but only the subset that the
Windows Forms designer writes:

- field creations;
- property assignments;
- `+=` event subscriptions;
- `Controls.Add` and `AddRange`;
- `Items.AddRange`;
- `DataBindings.Add`;
- `SetToolTip`;
- the TableLayoutPanel cell calls;
- `resources.ApplyResources` and `GetString`.

It does not read any other statement. Each one it skips is reported as
WF103 or WF215 and listed in the binding.

It also reads:

- `.resx` files: only their `data` entries; binary entries are reported as
  WF210;
- the project's C# files: only their class heads and method signatures, to
  learn base classes and handler parameters.

How names map comes from GUI.Forms' ledgers, the ones every importer reads
(`controls.json`, `members.json` and `winforms-divergences.json`), which the
GUI.Forms SDK installs under `share/GUIForms/ledgers`.
[tools/emit_member_table.py](tools/emit_member_table.py) compiles them into
`src/winforms_member_table.hpp`, which is committed. When the GUI.Forms pin
(`devkit.toml`) moves, run `python3 tools/emit_member_table.py --ledgers <SDK>/share/GUIForms/ledgers`;
the `member_table` test runs it with `--check` against the SDK the build
uses.

## Limits

The converter has limits of several kinds:

- **Size:** sources up to 8 MiB, 2M tokens, 100,000 statements, and
  expressions nested 64 deep.
- **Projects:** 20,000 C# files in a project.
- **Unmapped types:** a type with no GUI.Forms counterpart becomes a
  `panel` with the class `winforms-unmapped`, and is reported as WF201.
- **Scaling:** automatic scaling is left out (WF301).
- **Preview:** the preview leaves out bindings and draws in Classic
  (`classic`), GUI.Forms' Windows 2000 theme, not in the converted theme sheet.

## What it writes

The form document is GUI.Forms' form language (`urn:gui-forms:form:1`). A
control's `Location` and `Size` become one `bounds`; a container that
places its children by `bounds` (a panel, a group box, a tab page, a
splitter panel, a user control) carries `placement="absolute"`, as
GUI.Forms' own documents do. Colours and fonts go to the theme sheet, never
the document, and handlers are attached by the C# binding, never by the
document.

## Licence

PolyForm Noncommercial 1.0.0, as the repository (`../LICENSE`).
