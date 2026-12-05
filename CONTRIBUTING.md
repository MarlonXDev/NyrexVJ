# Contributing

Thanks for helping with NyrexVJ.

## Setup

```
cmake -S . -B build -G Ninja
cmake --build build
ctest --test-dir build
python scripts/check_i18n.py
```

Before opening a pull request run `build/NyrexVJ --check-shaders`. It must exit with code 0.

## Rules

- Keep the code free of comments, names and structure carry the meaning.
- Every UI text goes through `tr()` and needs a German entry in `src/core/i18n_de.cpp`. `scripts/check_i18n.py` fails otherwise.
- New clips and effects live in `src/render/clips_extra.cpp` and `src/render/effects_extra.cpp` (or the matching library file). Use the helpers in the shader headers and keep names in English.
- Add a line to `CHANGELOG.md` and `CHANGELOG.de.md` for every user-visible change. Both files must have the same number of items per version, and every line starts with a kind: `New`, `Change`, `Removed`, `Fix` or `Note` in English and `Neu`, `Änderung`, `Entfernt`, `Fix` or `Hinweis` in German, the same kind at the same place in both files. The program shows the kind in colour; the tests and `scripts/check_release.py` check all of it.
- Code that depends on the operating system stays in `*_win.cpp` and `*_linux.cpp` files with a fallback (`*_other.cpp`) next to it. New optional libraries are opened at run time, see [docs/DEPENDENCIES.md](docs/DEPENDENCIES.md).

## Issues

Use the bug report or feature request form. For bugs include the version and the end of the log file.
