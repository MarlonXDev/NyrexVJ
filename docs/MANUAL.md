# User manual

NyrexVJ has one user manual, written in English and in German. It exists in three places that all come from the same two files:

| Where | What the reader gets |
| --- | --- |
| In the program | A window with a contents list, a search field, links between chapters and a Back button. Menu **Help**, **User manual**, or `F1`. Works without internet. |
| On the website | One page per chapter, a contents page and the whole manual on one page, with pictures. `site/manual/` (English) and `site/de/handbuch/` (German). |
| In the repository | `docs/manual/manual.en.md` and `docs/manual/manual.de.md`, plain Markdown. |

The source is the only place that is edited by hand. The program embeds it at build time and the website pages are generated from it.

## Files

| File | Purpose |
| --- | --- |
| `docs/manual/manual.en.md`, `docs/manual/manual.de.md` | The manual. Same chapters, same section ids, same blocks in both languages. |
| `src/core/manual.hpp`, `src/core/manual.cpp` | Parser, search and links. No dependency on the window or OpenGL, so it is tested on its own. |
| `src/app/manual_view.hpp`, `src/app/ui_manual.cpp` | The window. |
| `CMakeLists.txt` | `nyrexvj_embed_text(nvjManualEn ...)` and `nvjManualDe` embed the two files. The program holds no manual file at run time. |
| `tests/test_manual.cpp`, `tests/data/manual_fixture.md`, `tests/data/manual_fixture.outline.txt` | `nvj_manual_tests`. |
| `scripts/build_manual_site.py` | Generates the website pages from the manual and checks the website. |
| `scripts/make_manual_shots.py`, `scripts/manual_shots/` | Makes the pictures of the website with the program itself. |
| `src/app/picture_script.cpp` | Carries out the steps of these pictures inside the program. |
| `site/manual/`, `site/de/handbuch/`, `site/assets/manual/` | Generated pages and the pictures. Do not edit the pages by hand. |

## In the program

- **Open and close:** menu Help, User manual, or `F1` (it toggles). The start option `--manual` opens it at start, `--manual outputs` at the chapter with that id and `--manual outputs/section-id` at a section. An id that does not exist opens the window at the page it was left on (the first chapter at first). The Welcome window and the list of shortcuts in Settings name `F1`.
- **Language:** with the interface in German the German manual is shown, with every other language the English one. For languages other than English and German the window adds one line under the contents that says so.
- **Contents:** the parts of the manual on the left, each with its chapters under a heading that folds. The part of the open chapter is unfolded, and the open chapter shows its sections (level 2 headings) under it. Above the text stands the name of the part. At the end of each chapter are the buttons to the previous and the next chapter.
- **Search:** the field above the contents. `Ctrl+F` focuses it while the manual window has focus. A chapter is a hit when every word you typed occurs somewhere in it (title, headings or text). Hits are ordered by where the words are: in the title first, then in headings, then in the text; chapters with the same score keep the order of the manual. Under each hit the window shows the title of the section and a snippet around the first word. The result is kept until the text of the field changes, so typing stays fast with the long manual. Search ignores case, including `Ä`, `Ö`, `Ü`, but it does not treat `ä` as `a`, so type the umlaut.
- **Links:** a link to another chapter or section jumps there, and **Back** returns to where you were (64 steps). A link to GitHub goes to the browser. Nothing else can be linked.
- **Pictures:** the window skips the pictures of the website. The text says everything that matters without them.
- **Tables:** each column is as wide as its text needs and at least as wide as its longest word; the cells wrap if the window is narrow.
- **Long chapters:** the window remembers the height of every block and draws only the blocks that are visible. A change of the chapter, the width or the text size measures again.

Nothing is loaded from the network, and the program carries no manual file next to it.

## Format of the source

The files are a small subset of Markdown. The parser in `src/core/manual.cpp` and the one in `scripts/build_manual_site.py` read exactly the same format, and both are checked against `tests/data/manual_fixture.md` (see Tests).

| Write | Result |
| --- | --- |
| `# Title {#id}` | A chapter. Without `{#id}` the id is made from the title (`ä` becomes `ae`, `ö` `oe`, `ü` `ue`, `ß` `ss`, spaces and punctuation become single dashes). The id is the file name of its web page and the target of links. |
| `## Title {#id}`, `### Title {#id}` | A section, and a sub-section. Same rule for ids. The real manuals give every id explicitly and the tests require them to be unique inside a chapter. Deeper levels are not headings. |
| a line of text | A paragraph. Lines that follow each other join into one paragraph. A blank line ends it. |
| `- item` or `* item` | A bullet list. A numbered list is `1. item` (one to three digits). The marker starts at the beginning of the line. A line that is indented continues the item before it. No nested lists. |
| `\| a \| b \|` and a separator row | A table. The first row is the header. The separator row (`---`) is dropped, short rows are filled up with empty cells. A `\|` inside a cell is a bar in the text. |
| a fenced block (three backticks) | A code block. Nothing inside it is read. |
| `> Tip: text`, `> Warning: text`, `> Note: text` | A note. German: `Tipp:`, `Warnung:`, `Hinweis:`. Lines that start with `>` one after the other are one note. |
| `![Description](file.webp)` | A picture, website only. See below. |
| `**bold**`, `` `code` `` | Bold and code, also inside table cells and notes. A backslash writes the next character as it is. |
| `[text](#chapter)`, `[text](#chapter/section)` | A link inside the manual. `#` is required. |
| `[text](https://github.com/...)` | A link to GitHub. The program refuses every other address. |
| `<!-- part: Title {#id} -->` | Starts a part. All chapters after this line belong to it until the next one. The line stands alone and outside of a paragraph. |
| `<!-- text -->` | A comment, ignored (also over several lines). |

Limits: the program reads at most 2 MiB of each file (`kMaxManualBytes` in `src/core/manual.hpp`, `MAX_MANUAL_BYTES` in the script) and cuts the rest without a message, so keep each file under about 2,000,000 bytes (the English file is about 800,000 and the German file about 884,000 bytes). Text before the first chapter is ignored. A reference to a file such as `docs/PLUGINS.md` in plain text becomes a link to that file on GitHub on the website (the build fails if the file does not exist).

### Pictures

`![Description](file.webp)` puts `site/assets/manual/<language>/file.webp` into the page, with the description as the alt text and the caption. The file name is lower case letters, digits and dashes, ending in `.webp`. The path in the line must be the same in both languages (the description is translated, and so is the picture, because the interface language shows in it).

The window in the program skips pictures. Never put information into a picture that the text does not carry.

## Writing rules

- Every chapter starts, after its first heading, with a paragraph. It is the description of the web page and of the card on the contents page.
- Both files have the same structure. The test fails if the chapters, the section ids, the kind and number of blocks, the columns of tables or the picture files differ. Text is translated, not copied.
- Use the names the interface uses. The German manual uses the German texts of the interface (`Einstellungen`, `Steuerung`, `Bühne`), the English one the English texts.
- Every chapter starts with two or three sentences on what it is for and ends this paragraph with `Related:` (German `Dazu passen:`) and links to the chapters that belong to it.
- Steps are numbered lists, values and controls are tables, errors are tables of what the reader sees and what to do. A paragraph has at most about 550 characters.
- The German manual uses Ebene, Spalte, Ausgabe, Zeitleiste, Knoten, Reiter, Protokoll and Web-Oberfläche and speaks to the reader with `du`.
- Say only what is true of the program. If something was never tried (real hardware, VRChat, projectors), the chapter says so in a note, as the Stage and Sync chapters do.
- Write the way you would explain it to a friend next to you: short sentences, no marketing words.

## Adding a chapter

1. Add `# Title {#id}` with its sections to both files, in the same place and below the part line it belongs to. The parts come from the `<!-- part: ... -->` lines of the manual, there is no second list. The script stops with a message if a chapter stands before the first part or if the parts of the two languages differ.
2. Run `python3 scripts/build_manual_site.py`, then `nvj_manual_tests` (`ctest -R manual`).
3. Link the chapter from the chapters that belong to it, and from `recipes` when it answers a question that people ask.
4. Add the new interface texts, if any, to the tables of all languages (`python3 scripts/check_i18n.py`).

Avoid removing a chapter or a section, because web addresses and other documents use the ids. When it has to be, move the text first, then keep the old address alive in `scripts/build_manual_site.py`:

- `SPLIT_CHAPTERS` names a chapter that is gone and, for each of its old section ids, the places that have the text now. The old page stays and shows these links under the old ids.
- `KEPT_ANCHORS` names a place in a chapter and the ids of sections that were there before. The page gets an empty anchor with each old id.

The script stops with a message if one of the new places does not exist, or if an old id is in use again. Write the change into the changelog, as [INTERFACES.md](INTERFACES.md) asks for.

## Tests

- `nvj_manual_tests` (about 135,000 checks): the parser (every block kind, inline styles, escapes, an unclosed code block, ragged tables, part lines, the 2 MiB limit and 4,000 random hostile texts), links and targets, search (several words, upper and lower case including umlauts, snippets, sections, ranking), the outline of `tests/data/manual_fixture.md` against `tests/data/manual_fixture.outline.txt`, and the two real manuals: at least 20 chapters and 3,000 words, text in every chapter, every chapter in a part, the same parts in both languages, unique section ids, tables whose cells divide by their columns, no leftover `**` or backticks, every link resolves, English and German have the same structure, each file stays at least 30,000 bytes below the 2 MiB the program reads (a longer file would be cut off at the end without a message), and the search finds `timeline`, `Zeitleiste` and `blackout`.
- `python3 scripts/build_manual_site.py --check` (CI, Windows and Linux job, and before every deployment of the website): the generated pages are current, the Python parser gives the outline of the fixture that the C++ parser gives, the structure of both languages agrees, every chapter is in a part, every link and picture exists, every anchor exists, no `<script>`, no inline event handler, no address except `github.com` and `docs.github.com`, no picture without `alt`, `width` and `height`, no unused picture.
- `ctest` runs the manual tests with the others.

## Making the pictures

`scripts/make_manual_shots.py --binary <NyrexVJ>` starts the program twice per language, lets it play a written sequence and cuts the pictures out of the saved windows. The WebP files go to `site/assets/manual/en/` and `de/`.

- `scripts/manual_shots/tour.txt` goes through the windows of a new installation, `evening.txt` through a night with four DJs: line-up, prepared deck, emergency picture, outputs, stream and timeline.
- `CUTS` in `make_manual_shots.py` names, for every file, the sequence, the picture in it and the windows (or the box) that are cut out. A number behind the windows is the largest height, so that a picture ends between two rows.
- `scripts/manual_shots/show.py` writes the data folder: decks, line-up, looks, outputs, timeline, rules, two 3D scenes, a text and a video for a transition. All names in it are made up.
- `scripts/manual_shots/helpers.py` plays music without a gap in a PulseAudio server of its own under the name of a browser, takes the stream with FFmpeg and sends Art-Net like a light program, everything on 127.0.0.1. It also sets the time zone so that the clock of the program says 22:46.

It needs a display with a screen larger than 1600 x 900 (for example `Xvfb :98 -screen 0 1920x1080x24`), because the window is 1600 x 900, and it needs `pulseaudio`, `pacat`, `pactl` and `ffmpeg`. The script puts the real mouse pointer on the status bar of the program and nobody may move it: when it stands outside the window, GLFW reports its place in every frame and all clicks of the sequence go nowhere. If one of them is missing the script says which pictures suffer. `--only name` remakes single pictures (the whole sequence still runs), `--langs en` and `--runs tour` limit the runs, `--keep folder` keeps the saved windows and `--cut-only` cuts them again without the program. Each run has a data folder of its own, so two runs can go at the same time on two displays. Start the program from a folder with a neutral name, because the page Video of the settings shows where FFmpeg was loaded from.

The program plays a sequence when `--interface-uitest` finds the name of the file in `NYREXVJ_UITEST_SCRIPT` and a folder for the pictures in `NYREXVJ_UITEST_SHOTS`. One command per line, quotes keep words together. A label is the English text of the interface and is translated by the program. `=` in front of it means that it stands on the screen just like this, and `=English|German` gives one for each language. A command behind `en: ` or `de: ` only counts for this language. A window is named by the end of its internal name, for example `###settingsWindow`, `settingsPage` or `##Combo` for an open list.

| Command | What it does |
| --- | --- |
| `wait 20`, `seconds 3` | Waits for frames or for time. |
| `open "Line-up"`, `close "Line-up"`, `closeall` | Opens or closes a window of the menu Window. `closeall` closes all of them, the settings and every menu. |
| `settings 6 ["Section" "Setting"]` | Opens a page of the settings and scrolls to a setting. |
| `place WINDOW x y width height`, `front WINDOW` | Moves a window, brings it to the front. |
| `scroll WINDOW "Label" 20`, `scrollto WINDOW 0` | Scrolls until the label is 20 pixels below the top, or to a position. |
| `click "Label" WINDOW [number] [right] [double] [ctrl]` | Clicks the first item with this label, or the one with this number (from 0). `point` only goes there. |
| `clickat WINDOW x y`, `pointat WINDOW x y` | The same for a place in a window. `screen` as the window counts from the corner of the program. |
| `clickcell layer column`, `pointcell layer column` | The same for a cell of the deck, from 1. |
| `hold`, `release`, `wheel 3`, `away` | Holds the left button, lets it go, turns the wheel, takes the pointer away. |
| `key Ctrl+F`, `type "vsync"` | Presses a key, types a text. |
| `send deck/2 1` | Moves a control, with the names that MIDI and OSC use. |
| `size 960 540` | Sets the picture size. |
| `picture name` | Saves the window as `name.png` and the places of all windows in `areas.txt`. |
| `output name` | Saves the finished picture of the show. |

A label that is not on the screen, an unknown window or an unknown command goes into the log as `Picture script: ...`, the script prints it, and the program ends with an error. A wait for a label takes 240 frames, so look at the log early.

Tabs, the closed field of a list and everything that is scrolled out of view tell the program no label. Use `clickat screen` for the first two and `scrollto` before `scroll` for the last. `size 320 180` makes a sequence much faster while the picture of the show is not seen. The preview of a transition runs all the time, so the moment in `video-transition` depends on the speed of the computer: when the logo is cut off, change the `seconds` before that picture and take it again.

A picture of the whole window is cut at the top of the status bar, so it does not show the version number and stays valid after a release. The two readmes have no pictures of their own, they show the main window of the website, see [WEBSITE.md](WEBSITE.md).

The clips in the pictures are drawn by the software renderer of Mesa. The window Output leaves out the frame rate while a sequence runs, because it would say nothing about a graphics card. Look at every new picture before it is committed. Make new pictures after a change of the interface and run the website script again.

## Not checked

- The window was looked at only on Linux with a software renderer, in English and German. It was not opened on Windows beyond the build.
- The statements about hardware (MIDI controllers, Spout in OBS, NDI, LTC, VRChat, projectors) come from the code and from the other documents and were not tried with the hardware.
- The pages were looked at in one browser (Chrome, desktop and phone width), not in Firefox, Safari or a screen reader.
