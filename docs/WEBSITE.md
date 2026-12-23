# Website

The folder `site/` holds the static website of NyrexVJ: plain HTML and CSS, no scripts, no external requests. It is published with GitHub Pages and is separate from the program.

## Pages

| Where | Content |
| --- | --- |
| `site/index.html` | Start page: what the program is, the main window, eight built-in clips, a tour with pictures, what has been tested, download |
| `site/features.html` | Every feature in thirteen groups. The heading of an entry leads to its place in the manual |
| `site/vrchat.html` | A club night in a VRChat world from the sound of the DJ to the last check, where the stream goes, several screens in one picture, light over the VRSL strip, avatar parameters, one PC for everything, the limits |
| `site/events.html` | Setting up a night with the places in the program, the line-up from DJ to DJ, still picture and emergency picture, checklists to tick off, what happens when something fails, warnings, a second PC, what has been tested |
| `site/compare.html` | NyrexVJ and Resolume Arena side by side with the day of the check and the names of the sources, when Arena is the better choice, bringing in a composition, the trademark note |
| `site/getting-started.html` | Three steps from the download to the first picture, then the next things to try |
| `site/faq.html` | Questions and answers in six groups: sound, streaming, during the show, installing, licence and privacy, help |
| `site/download.html` | One file per system, requirements, updates, checksums. The buttons lead to `releases/latest/download/`, the newest finished version. The Nightly release is made again with every push and has no file for a system whose job failed or found no free machine |
| `site/plugins.html` | The official plugins and how to install them |
| `site/docs.html` | Every file in `docs/*.md` with one line of description, and the decision records |
| `site/privacy.html` | Privacy note |
| `site/changelog.html`, `site/de/changelog.html` | What changed in every version. **Generated** from `CHANGELOG.md` and `CHANGELOG.de.md`: the ten newest versions in full, one line for each earlier one. |
| `site/de/*.html` | The same pages in German, written by hand |
| `site/<code>/*.html` | The same pages in 37 more languages. **Generated**, see [Languages](#languages). |
| `site/manual/`, `site/de/handbuch/` | The manual in English and German: contents, the whole manual on one page and one page for each chapter. **Generated.** |
| `site/assets/pictures/` | The pictures of the hand written pages: `clips/` and `output/` for all languages, `en/` and `de/` with the interface in that language. **Generated** by `scripts/make_site_shots.py`. |
| `site/assets/manual/` | The pictures of the manual. **Generated** by `scripts/make_manual_shots.py`. |
| `site/assets/` | The stylesheet, the icons of the plugins and the logo as `icon.png`, `favicon.ico` and `apple-touch-icon.png`. |

The manual comes from `docs/manual/manual.en.md` and `docs/manual/manual.de.md`, the same files the program shows in its manual window. See [MANUAL.md](MANUAL.md).

## Languages

English and German are written by hand and have the same structure: the check compares headings, ids, pictures, tables and lists. The other languages are listed in `scripts/site_languages.py`. Their texts are in `scripts/site_translations/<code>.json`, a table from the English text to the translated one.

- `index`, `download`, `plugins`, `docs`, `privacy`, the menu and the footer have to be translated completely. A missing text is a problem of the check.
- The pages in `ENGLISH_ALLOWED` (`features`, `vrchat`, `events`, `compare`, `getting-started`, `faq`) show the English content while a text is missing. The menu and the footer stay translated, the content is marked with `lang="en"`, and a note in the language of the page says that it is not translated yet. As soon as the table holds every text of such a page, the page is written translated.
- The manual and the changelog exist only in English and German. The other languages link to the English ones.

| Command | What it does |
| --- | --- |
| `python3 scripts/build_manual_site.py --status` | Missing texts and words for each language |
| `python3 scripts/build_manual_site.py --missing fr missing.json` | Writes the missing texts of one language with empty values. Fill them in and copy them into the table of the language. |
| `python3 scripts/build_manual_site.py --prune` | Removes texts from the tables that no page uses any more |

An element with `translate="no"` is not offered for translation, for example the name of a clip.

## Numbers

Numbers that change with the program are not typed. `<span data-fact="clips">162</span>` is filled by the script. `clips` and `effects` are counted in `docs/EFFECT_CATALOG.md`, `looks`, `builtin` (the built-in transitions), `languages` and `themes` are read from `README.md`, `gltransitions` is the number of files in `third_party/gl-transitions/transitions`, `transitions` is the sum of both, and `chapters` comes from the manual (`scripts/site_facts.py`). In the translation tables the number is written as `#`.

The same script compares these numbers with the ones that `README.md`, `README.de.md` and the two manuals name, and the check fails when one of them is different. The sentences it reads are in `STATED`. When a sentence is worded in another way, change its pattern there too.

## Pictures

`python3 scripts/make_site_shots.py --binary <NyrexVJ>` starts the program with the show in `scripts/site_shots/`, takes the pictures and writes them as WebP. It needs a display larger than 1600 x 900 (for example `Xvfb :98 -screen 0 2560x1440x24`) and Pillow. `--only outputs sync` makes single pictures again, `--langs en` only one language, and `--out FOLDER` writes them somewhere else to look at them first. The regions are listed at the top of the script. A settings page has the first and the last section there instead of a height, and its picture ends above the next section, in every language. `(0, 3)` is the page down to the end of its third section, `(1, 2)` is the second section alone. Look at the pictures after a change of the interface, because a moved window, a new section or a new order of the settings pages changes what a picture shows.

| Part of `scripts/site_shots/` | What it is for |
| --- | --- |
| `settings.json` | Size of the interface, colours, status bar off |
| `layout.txt` | The arrangement of the panels, copied into the data folder as `layout_v9.ini`. It also gives the settings window a fixed place and a narrow shape, and it puts the panel Status outside the window: the program shows the panel that it draws last, and that would cover the library. |
| `presets/Club Night.json` | The show of the pictures |
| `presets/Stage Walls.json` | A clip on layer 1 and the 3D stage with its LED walls on layer 2 |
| `layout.txt`, `[Window][lineUpWindow]` | Place and size of the window Line-up |
| `dmx.json`, `stream.json` | Light channels and stream targets. The addresses end in `example.org`, and the script makes up the stream keys. |

The pictures come from a software renderer on a computer without a graphics card, and the frame rate that the program shows there says nothing about a real computer. The number is kept out of the pictures by the arrangement and not by painting: the status bar is switched off, the panel Output lies at the lower edge of the window, and the picture ends above its last line, where the number is. The picture of the page Performance ends above the section with the measured values. When the program reads a newer layout file, the script stops and says so, because the number would be visible again.

Nothing in the pictures is changed. The version number does not show, so a picture stays valid after a release. `preshow`, `audio-program` and `transitions` come from the interface test of the program. For `lineup` the script writes a show with five example DJs, sets the clock of the program to 21:46 with the variable `TZ` and opens the window with its key. For `settings-search` it types a word into the search field. Both need `libXtst`. The programs in the sound list (`audio-program`) are the examples of that test. On a very busy computer the real devices can replace them for a moment, then the script takes the picture again and stops after three tries.

A picture of the interface is a link to its file, so it can be opened in full size on a phone. `README.md` and `README.de.md` show `main-window.webp` from the folders `en` and `de`.

## Design

All colours are variables at the top of `site/assets/style.css`. They are the colours of the program: a dark grey, one accent colour (`--accent`, mint) and a darker tone of it (`--accent-deep`) behind white text. Rules for new pages: one heading of level 1, large pictures, no boxes around plain text, no decoration without a meaning, no numbers and statements that the project cannot prove. If something needs a device or was not tested, the page says so. The pages about functions name the version they were checked against. Change that line only after the page was read again next to the program.

The manual has a print style, so a chapter or the whole manual (`all.html`) can be printed or saved as PDF from the browser.

## Publishing

1. In the repository on GitHub open Settings, Pages and set Source to GitHub Actions. This is a one time step that only the owner can do.
2. The workflow `.github/workflows/pages.yml` then publishes the folder `site/` on every push to `main` that changes `site/**`, the manual sources, the changelogs, `README.md`, `docs/EFFECT_CATALOG.md`, the scripts and tables of the website or the workflow itself. It writes the generated pages first, so the changelog page is always current, then checks the site (`python3 scripts/build_manual_site.py --check`) and publishes only if the check passes. It can also be started by hand from the Actions tab.
3. The address is `https://<owner>.github.io/NyrexVJ/`, for this repository `https://marlonxdev.github.io/NyrexVJ/`.

A change in `site/` does not start the program build: `build.yml` ignores pushes that only touch `site/**`, so no Nightly is published for a text change.

## Separation from the program

- The program files (`NyrexVJ.exe`, `NyrexVJ-linux-x64` and the archives) are built by CI and attached to the Nightly release and to the release of a version. They never contain `site/`.
- `site/` is marked `export-ignore` in `.gitattributes`, so the source archives that GitHub makes ("Source code (zip)") leave it out. A normal `git clone` still contains it (about 18 MB, most of it the generated pages of the languages and the manual, about 3 MB of it pictures).
- CMake does not know the folder; nothing in `site/` is compiled or installed.

## Privacy and legal notice

The site is built so that it needs as little legal text as possible:

- Non-commercial: no shop, no ads, no donation buttons, no affiliate links.
- No cookies, no tracking, no analytics, no forms, no comments, no embedded content, no web fonts or scripts from other servers (the `referrer` is switched off as well).
- The only links that leave the site point to GitHub, which also serves the pages.
- No names, addresses or contact data are published. Questions go through GitHub issues.
- The privacy note says what GitHub Pages does as the host. The footer says that the project is not affiliated with Resolume, because the pages name Resolume Arena as the program NyrexVJ is modelled on, and `compare.html` has a trademark note. What `compare.html` says about Resolume comes from the public pages of Resolume. The page names them without a link, because the site links only to GitHub, and it says on which day they were read.

This is a design decision, not legal advice. In Germany the duty to publish a legal notice (Impressum) depends on whether a site is a "geschäftsmäßiges" telemedia service; a purely private, non-commercial site without income is generally treated differently, but the owner is responsible for judging his own case. If the site ever gets a shop, ads, donations, a newsletter, comments or analytics, the notice and the privacy statement have to be revisited first.

## Changing the site

The pages in English and German are plain files and are edited by hand. The header and the footer of every page, the other languages, the manual and the changelog pages are generated.

1. Edit the English and the German page, or the manual sources (`docs/manual/`).
2. Run `python3 scripts/build_manual_site.py`. It replaces `<header class="top">` and `<footer class="footer">`, fills the numbers and writes every generated page.
3. If the script names missing translations, add them to the tables (see [Languages](#languages)) and run it again.
4. Run `python3 scripts/build_manual_site.py --check`. It changes nothing and fails if a generated page is out of date or a rule below is broken. CI runs it in the Windows and the Linux job and before every publication. An older changelog page is only a note, because the publication writes it again.
5. Preview a page by opening the file in a browser, also at the width of a phone.

A new page is added to `PAGES` in `scripts/site_languages.py`, and to the menu or the footer in `CHROME` in `scripts/build_manual_site.py`.

## What the check covers

- Privacy: no `<script>`, no inline event handler (`onclick` and so on), no `<iframe>`, `<form>`, `<object>` or `<embed>`, no `<input>` except a tick box of a checklist (`<input type="checkbox">`, it belongs to no form and nothing is sent or saved), no address except `github.com` and `docs.github.com` (addresses of the own computer or the local network, such as `127.0.0.1:9020` in an example, are not links to another host and pass), no files from other hosts.
- Links: every link and every `#anchor` leads somewhere, every `id` is unique inside its page, every document in `docs/*.md` is listed in `docs.html`.
- Pictures: every `<img>` has `alt`, `width` and `height`, the content pictures have a description that is not empty, the size on the page has the ratio of the file, no picture is larger than 320 KiB, and no picture stays behind that nothing uses.
- Structure: one heading of level 1, no skipped level, a title that no other page of the language has, a description of 15 to 320 characters, the language of the page, a link that skips to the content, no inline style, no emoji, no page above 400 KiB. These rules and those for the description, ratio and size of pictures cover the hand written pages, their translations and the changelog, not the pages of the manual.
- English and German have the same structure, and the translations keep the markup of the English text.

The check does not look at the design and does not know if a text is true.
