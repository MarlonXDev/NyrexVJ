# ADR 0147: Eight more interface languages, fonts per script and the website in sixteen languages

- **Status:** Accepted (0.118.0). The translations are machine made and no native speaker has read them; the fonts were tried with Noto Sans CJK and DejaVu Sans on Linux only, not on Windows or macOS.
- **Date:** 2026-12-05
- **Owners:** Maintainers (pending assignment)
- **Related:** [LANGUAGES.md](../LANGUAGES.md), [ADR 0145](0145-switching-main-windows-off-and-on-and-typing-numbers-into-sliders.md)

## Context

NyrexVJ had eight interface languages (English, German, Spanish, French, Italian, Portuguese, Dutch, Japanese). The request was more languages and the website in those languages too. Polish, Russian, Turkish, Czech, Korean and Chinese need letters that the built-in font (up to U+00FF) does not have, and Japanese was the only language with a font of the system merged in.

## Decision

1. **Eight more tables, same shape as the others.** Polish, Russian, Turkish, Swedish, Czech, Danish, Korean and Chinese (simplified) are compiled in as `src/core/i18n_<code>.cpp`, one entry per English key, with the same key set as every other table. `scripts/check_i18n.py` fails when a key is missing or extra, when a placeholder differs, and when a table for Swedish or Danish holds a letter above U+00FF.
2. **Machine made, with one glossary per language.** The tables were written in parts, each part checked by a script for placeholders, keys that end in a space, escapes and characters, and each language follows a glossary so a word means one thing everywhere. The note under the language list says that every language except English and German is not reviewed by native speakers.
3. **A font per script.** Every built-in language has a script: Latin1 (no font needed), Extended (Polish, Russian, Turkish, Czech), Japanese, Korean or Chinese. For Extended the sans font of the system is used, also when High contrast would otherwise choose the built-in font. For the three CJK scripts a font of the system is merged into the interface font the first time that language is chosen, from a fixed list per language (the Noto Sans CJK faces for Japanese, Korean and Simplified Chinese on Linux). The language list shows the name in its own letters only once the font is there.
4. **The web interface page** has its 41 texts in the eight new languages as well.
5. **The website as generated pages.** The start, download, documents and privacy page exist in 16 languages (English and German by hand, the other 14 generated from the English page). `scripts/build_manual_site.py` cuts the English pages into segments (the inner HTML of every element that holds text, the `alt`, `aria-label` and `title` texts, the page title and the descriptions), takes the translation of every segment from `scripts/site_translations/<code>.json` and writes `site/<code>/`. A translation must keep the tags, attributes and entities of its segment, and the script fails when it does not, when a segment has no translation or when a translation is not used by any page. The language menu in the header and the `hreflang` links are generated. The manual stays English and German; the links to it from a translated page point to the English one.

## Alternatives considered

- **Bundling a font with all the letters.** Rejected: a CJK font is several MB for something every operating system has.
- **Translating the manual too.** Rejected for now: it is about 1 MiB per language and every release would need 16 versions of it.
- **Translating the website in the browser with a script.** Rejected: the website has no script and no external request, and search engines would see English only.
- **gettext or PO files.** Not chosen; the tables are compiled in and tested already, and your own language files use the same keys.

## Consequences

- A table that falls behind the English keys is caught by `check_i18n.py`, but a wrong or stiff translation is not; only a native speaker can catch it, and corrections are welcome on GitHub.
- On a computer without a font for the language, the interface shows boxes or question marks for the missing letters and Settings, General says so in English.
- Each release that changes a text needs the new text in 14 more tables and, when a landing page changes, in 14 more website tables.
