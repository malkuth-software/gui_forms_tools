# GUI.Forms tools

Source for two tools that go with [GUI.Forms](https://github.com/malkuth-software/gui_forms). Each is a GUI.Forms program.

| Tool | What it is |
|---|---|
| [Theme editor](theme-editor/README.md) (`theme-editor/`) | Edits a GUI.Forms theme sheet beside a specimen of stock controls wearing it. Compile checks the sheet against GUI.Theme and marks each finding in the text. With Inspect on, clicking a control highlights the rules that style it. `--palette` draws every stock control in every declared state, with no window. |
| [WinForms converter](winforms-converter/README.md) (`winforms-converter/`) | Converts the forms of a Windows Forms project. Each form becomes a GUI.Forms form document, a theme sheet with its colours and fonts, and a C# binding that attaches the form class's handlers. Every setting that does not carry over exactly gets a diagnostic (`WF001` to `WF302`). It also serves its five tools to a model through GUI.Forms' model tools. |

`branding/` holds the vendor title and the licence line that every program in this repository carries.

## Building

The tools link a prebuilt GUI.Forms SDK. Nothing of GUI.Forms is compiled here.

- **The pin.** `devkit.toml` pins GUI.Forms by major version, with a minimum version and a minimum commit.
- **The harness.** The GUI.Forms devkit harness, at the commit `harness.lock` pins, resolves the pin to one green GUI.Forms build and unpacks its SDK at `.sdk/gui-forms-sdk`.
- **The guard.** The harness's build guard stops a configure or build that would compile GUI.Forms or miss the SDK. Set `-DGUI_FORMS_DEVKIT_ALLOW_FULL_BUILD=ON` to build anyway.

To build:

1. Check `gui_forms_devkit` out at `.devkit/`, at the commit `harness.lock` names. Another checkout can be named with `-DGUI_FORMS_DEVKIT_HARNESS_ROOT=<its harness/>`.
2. Fetch the SDK with the harness's resolver (`harness/harness/resolve_gui_forms.py fetch`).
3. Build:

```text
cmake -S . -B .build/tools
cmake --build .build/tools
ctest --test-dir .build/tools --output-on-failure
```

`-DGUI_FORMS_TOOLS_THEME_EDITOR=OFF` or `-DGUI_FORMS_TOOLS_WINFORMS_CONVERTER=OFF` leaves a tool out. Each tool also builds alone from its own directory, against the same SDK.

The theme editor also fetches gfedit's code editor at the revision in `theme-editor/dependencies.json`.

## Licence

The source is available under the [PolyForm Noncommercial License 1.0.0](LICENSE), the same licence as the [GUI.Forms games](https://github.com/malkuth-software/games). It is source-available, not open source in the OSI sense: you may use, study and change it for any noncommercial purpose. GUI.Forms itself is MIT-licensed.
