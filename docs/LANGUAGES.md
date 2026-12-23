# Languages

NyrexVJ ships with 39 fully translated interface languages and can load more from files you write yourself.

The 23 languages added in 0.122.0 (uk, el, hu, ro, fi, nb, sk, sl, hr, sr, bg, lt, lv, et, ca, id, ms, vi, fil, zh-tw, af, sw, is) were partly translated at first and are complete since 0.124.0. Their tables live in one file each, `src/core/i18n_x_<code>.cpp` (`zh_tw` for zh-tw), and `src/core/i18n_extra.cpp` holds their names, codes and fonts. They were translated with AI and say so in the interface, like every language except English and German; no native speaker has checked them. A language with fewer texts than the German table is marked as partly translated in the language list. Arabic, Hebrew, Persian, Hindi and Thai are left out because Dear ImGui draws neither right to left nor joined scripts. `scripts/check_i18n.py` checks that every extra language has every key of the German table, the same format specifiers and edge spaces, and only Latin-1 letters where the language uses the built-in font. The website has the same 39 languages; its texts are in `scripts/site_translations/<code>.json`.

| Code | Language | Source |
| --- | --- | --- |
| `en` | English | The texts in the program itself |
| `de` | Deutsch | `src/core/i18n_de.cpp`, written by the maintainer |
| `es` | Español | `src/core/i18n_es.cpp`, machine assisted |
| `fr` | Français | `src/core/i18n_fr.cpp`, machine assisted |
| `it` | Italiano | `src/core/i18n_it.cpp`, machine assisted |
| `pt` | Português | `src/core/i18n_pt.cpp`, machine assisted |
| `nl` | Nederlands | `src/core/i18n_nl.cpp`, machine assisted |
| `ja` | 日本語 (Japanese) | `src/core/i18n_ja.cpp`, machine assisted, needs a system font |
| `pl` | Polski | `src/core/i18n_pl.cpp`, machine assisted, needs a system font with the letters |
| `ru` | Русский (Russian) | `src/core/i18n_ru.cpp`, machine assisted, needs a system font with the letters |
| `tr` | Türkçe | `src/core/i18n_tr.cpp`, machine assisted, needs a system font with the letters |
| `sv` | Svenska | `src/core/i18n_sv.cpp`, machine assisted |
| `cs` | Čeština (Czech) | `src/core/i18n_cs.cpp`, machine assisted, needs a system font with the letters |
| `da` | Dansk | `src/core/i18n_da.cpp`, machine assisted |
| `ko` | 한국어 (Korean) | `src/core/i18n_ko.cpp`, machine assisted, needs a system font |
| `zh` | 简体中文 (Chinese, simplified) | `src/core/i18n_zh.cpp`, machine assisted, needs a system font |

All languages except English and German were translated with machine help and have **not** been reviewed by native speakers. They follow the German table key for key, keep the terms of the VJ world (look, deck, beat, preset, clip, Spout) where the language uses them, and, apart from Japanese, Korean, Chinese, Russian, Polish, Czech and Turkish, avoid characters outside Latin-1. Wrong or awkward wording is a bug: fix the line in the table and open a pull request, or open an issue with the text and the better translation.

Words that mean one thing in the interface were translated the same way everywhere: layer is `livello`, `camada`, `laag` and `レイヤー`, column is `colonna`, `coluna`, `kolom` and `列`, output is `uscita`, `saída`, `uitvoer` and `出力`, and the audio Level is `Volume`, `Nível`, `Niveau` and `レベル`. The deck stays `deck` in Italian, Portuguese and Dutch and is `デッキ` in Japanese. For the eight languages of version 0.118.0 the core terms were fixed in a glossary first (layer is `warstwa`, `слой`, `katman`, `lager`, `vrstva`, `lag`, `레이어` and `图层`, output is `wyjście`, `выход`, `çıkış`, `utgång`, `výstup`, `udgang`, `출력` and `输出`), so that every part of a table uses the same word.

Choose the language under Settings, General, under Help, Language or on the welcome screen. The choice is saved. `--lang CODE` starts the program in one language for a single run.

What is translated: every button, label, tooltip and message of the interface, including the error messages that come from the updater, the audio and MIDI code and the preset loader. What stays English on purpose: clip and effect names (they match what other VJ programs call them), the changelog on the welcome screen with its colour legend and the kind words in front of each line (only German has its own changelog, every other language shows the English one), the log file and the OSC addresses. The note under the language list in Settings names all built-in languages and is the only text that was changed in German, Spanish and French when the new languages came.

## Fonts for other scripts

The built-in font only has the letters up to U+00FF, which covers English, German, Spanish, French, Italian, Portuguese, Dutch, Swedish and Danish.

- **Russian, Polish, Czech and Turkish** need Cyrillic or the Latin Extended-A letters. NyrexVJ uses the system sans font of the interface for them (Windows: Segoe UI, Tahoma or Arial; macOS: Arial or Helvetica; Linux: DejaVu Sans, Liberation Sans or Noto Sans), also when High contrast is on. `wantsSansFont` in `src/app/app.cpp` decides this. If no such font is found, Settings, General says so in English.
- **Japanese, Korean and Chinese** need a CJK font. NyrexVJ looks for one in a fixed list per language (`candidateFonts` in `src/app/fonts.cpp`; Windows: Yu Gothic, Malgun Gothic or Microsoft YaHei, among others; Linux: Noto Sans CJK with the Japanese, Korean or Simplified Chinese face, IPAGothic, NanumGothic, WenQuanYi; macOS: Hiragino, Apple SD Gothic Neo or PingFang) and merges it into the interface font, which then supplies only the characters the main font lacks. The Latin text keeps its look. Nothing is bundled and nothing is downloaded.
- The language list shows the name in its own letters (`日本語`, `한국어`, `简体中文`, `Русский`, `Čeština`) once the font is available and the English name (`Japanese`, `Korean`, `Chinese`, `Russian`, `Czech`) before that or if none is found. Settings, General then says in English that no system font was found.
- A CJK font is merged the first time its language is chosen in a run. Characters that Japanese, Korean and Chinese share keep the shape of the first font merged, so after switching between these languages a restart shows the shapes of the language chosen last.
- The merge was tried with Noto Sans CJK on Linux. Windows and macOS fonts were not tried by hand.

## Your own language

1. Settings, General, Export translation template writes `template.json` into the `languages` folder (inside the NyrexVJ data folder). Open languages folder shows it.
2. Copy `template.json` to a new name, for example `suomi.json`, and edit it:

```json
{
  "code": "fi",
  "name": "Suomi",
  "translations": {
    "Save": "Tallenna",
    "Layer ": "Taso ",
    "Update available: ": "Päivitys saatavilla: "
  }
}
```

3. Press Reload languages. The new language shows up in every language list and can be started with `--lang fi`.

Rules:

- `code` is 2 to 12 characters of `a-z`, `0-9` and `-` and must not be one of the built-in codes. `name` is what the list shows, 1 to 32 characters.
- The key on the left is the English text and must match exactly. Only the value on the right changes. A text you leave out or delete stays English, so a file can start small and grow.
- Keys that end in a space (`"Layer "`, `"Saved preset: "`) are the first part of a message that continues with a name or a number. NyrexVJ puts the space back if you forget it. Keep placeholders such as `%.2f`, `%d` and `<name>` and numbers like `16` unchanged.
- Values must be plain text with at most 1000 characters. Empty values and values that are not text are ignored.
- The built-in font only has the letters up to U+00FF (English, German, Spanish, French, Italian, Portuguese, Dutch, the Nordic languages and similar). Texts with other characters, such as Cyrillic, Greek or Asian scripts, are skipped in your own files and Reload languages tells you how many. The system fonts that show the built-in languages with other letters are not used for files you write yourself.
- A file can be at most 4 MiB with up to 16000 texts, there is room for 16 language files, and a file that is not valid JSON or has no `code`, `name` or `translations` is skipped. The first problem is shown after Reload languages and written to the log.

## Adding a built-in language

Built-in languages are for translations the project is ready to maintain. To add one:

1. Add the language to the `Language` enum and to `kBuiltIn` (code, English label, native label and font script) in `src/core/i18n.{hpp,cpp}` and raise `kBuiltInLanguageCount`.
2. Copy `src/core/i18n_es.cpp` to a new file with the same key list, translate the values, add the file to `NYREXVJ_CORE_SOURCES` in `CMakeLists.txt` and to `builtInTable` and the declarations.
3. Add the language to `LANGUAGE_FILES` in `scripts/check_i18n.py` (and to `LATIN1_ONLY` there if it only uses Latin-1). A language that needs characters beyond Latin-1 gets a `FontScript` in `kBuiltIn` (`Extended` for Cyrillic and the Latin Extended letters, `Japanese`, `Korean` or `Chinese` for CJK) and, for CJK, a font list in `src/app/fonts.cpp`.

`python scripts/check_i18n.py` (run in CI) checks that every table has exactly the keys of the German table, that edge spaces and format specifiers match and that no character outside Latin-1 is used in the Spanish, French, Italian, Portuguese, Dutch, Swedish and Danish tables. `nvj_i18n_tests` repeats the key and character checks on the compiled tables and covers loading, reloading and the template of your own languages. It also fails when a node description, a modulation source, a control target, a part of a rule, a shortcut or an entry of the shader reference has no German text.

A message with a value in it is built as `"text: " + value` and shown with `trMessage`, which looks for the longest key that ends with a space. A message whose first part is a name goes through `trParts`, which translates the parts between `": "` and `"; "` one by one. The log keeps the English text.
