# GUI.Forms tools

Source for the tools that go with [GUI.Forms](https://github.com/malkuth-software/gui_forms): the theme editor, the WinForms project converter and the editors. Each is a GUI.Forms program.

The source is available under the [PolyForm Noncommercial License 1.0.0](LICENSE), the same licence as the [GUI.Forms games](https://github.com/malkuth-software/games). It is source-available, not open source in the OSI sense: you may use, study and change it for any noncommercial purpose. GUI.Forms itself is MIT-licensed.

## Layout

| Path | What |
|---|---|
| `theme-editor/` | The theme editor (its own README) |
| `winforms-converter/` | The WinForms project converter (joining) |
| `branding/` | The vendor title and licence line every program carries |
| `CMakeLists.txt` | Builds the tools beside each other |

## Building

```text
cmake -S . -B build -DCMAKE_PREFIX_PATH=<GUI.Forms SDK>
cmake --build build
ctest --test-dir build --output-on-failure
```

`-DGUI_FORMS_TOOLS_THEME_EDITOR=OFF` or `-DGUI_FORMS_TOOLS_WINFORMS_CONVERTER=OFF` leaves a tool out. Each tool also builds alone from its own directory.
