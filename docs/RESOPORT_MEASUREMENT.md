# ResoPort measurement protocol: run your own Resolume show through it and report what happened

This page is for a person who has a Resolume composition (`.avc`) that they may share and wants to find out what ResoPort makes of it. It belongs to the manual test `M-RP-11` in `tests/hardware/matrix.json`, to [ADR 0134](adr/0134-resoport-evidence-index-blend-modes-by-name-conflict-list-and-the-check-command.md) and extends [RESOPORT.md](RESOPORT.md) and [RESOPORT_EVIDENCE.md](RESOPORT_EVIDENCE.md).

**What has been run so far.** Nothing on this page. Every field of the report sheet below is "not run". No before-and-after picture of a real show exists, and no Resolume version other than 7.22.4 (a real save) and 7.29.0 (a file made by a script) has been read. This page is the way to change that, and it asks for nothing that could be invented.

## What you need
- One composition saved by Resolume (any version; say which) and, if you want the clips imported, its media. A show you really use is best. A copy is enough, ResoPort never writes to the file or to the media.
- A NyrexVJ of version 0.111.0 or newer.
- For the picture part (step 6): Resolume itself with the same composition.

## Steps
1. **Use a scratch data folder, so that nothing of your own setup is touched.** Set the environment variable `NYREXVJ_DATA_DIR` to an empty folder. On Linux and macOS: `export NYREXVJ_DATA_DIR=/tmp/resoport-trial`. In a Windows command prompt: `set NYREXVJ_DATA_DIR=C:\Temp\resoport-trial`.
2. **Check the file without importing it.** Run

   `NyrexVJ --no-update-check --resoport-check "<your show>.avc" --resoport-media "<folder with the media>"`

   The second option can be left out when the media lie next to the file, and repeated for more folders. The command prints the counts and the conflict list, writes the report (a `.json` and a `.txt`) to `<data folder>/resoport-reports` (or where `--resoport-out` points) and exits with 0. It imports nothing. Exit code 1 means that the file could not be read; the line says why, and that is a result worth reporting. The Windows program is a GUI program: a command prompt may show nothing at all, and nobody has run this command on Windows. If nothing is printed, the two report files are still written to the folder named above; send them and write "printed text not seen" on the sheet.
3. **Run it a second time** with the same command and a different `--resoport-out` folder. The counts and the contents of the report must be the same; only the date in the file name differs. If they are not, report it.
4. **Open the text report.** Read the sections "What was taken over and what was not", "Cells", "Effects", "Transform and transport values", "Effect chains", "Automation, generators and settings" and "Content that was not read". Note anything that your composition has in Resolume and that the report does not name.
5. **Import it in the window** (File, Import Resolume composition (ResoPort)...), mode **Replace**, backup ticked. Read the list **Conflicts, cells that are not placed and values taken over by name only** before you press Import. After the import press Undo once and check that your previous composition is back, then redo, then import the same file again and check that nothing new was copied and the composition is the same.
6. **Compare the picture.** Put the same clip or layer in Resolume and in NyrexVJ and take a screenshot of each at the same output size. Do this for one clip with only a Position X and a Scale set, with the option **Also take over values that are only approximate (position, scale, text clips)** off and on (`M-RP-8` has the full list of cases). Without Resolume you can skip this step; mark it "not run".
7. **Fill in the sheet** and send it with the two report files. Before you send the reports, open them: they contain the recorded paths of your media, which may hold your user name. Replace it, or tell us not to publish the file.

Do not send a composition that you may not share. A trimmed copy that holds only what you want to show is better than the whole show.

## What the files may be used for
A file that you send and that may be published goes into `tests/data/resoport/` with its licence, its SHA-256 in `tests/data/resoport/README.md` and in `evidenceFiles()` (`src/core/resoport_evidence.cpp`), and every table row that it shows gets its line cited ([RESOPORT_EVIDENCE.md](RESOPORT_EVIDENCE.md)). Without such a file nothing is added to the tables.

## Report sheet
Copy this block. Every line starts as "not run"; change a line only for something that you did.

```
ResoPort report sheet (M-RP-11), NyrexVJ version: ________  operating system: ________

Resolume version that saved the file (Help, About): ________   not run
Size of the .avc file and number of decks, layers, columns:  ________   not run
Media: found / missing / ambiguous / outside the folders (from the command): ____ / ____ / ____ / ____   not run

Step 2  --resoport-check ran, exit code ____, seconds ____           not run
Step 3  second run gave the same counts and the same report content   not run   (yes / no)
Step 4  things Resolume has that the report does not name:            not run
        ______________________________________________
        Kinds of unread elements that look like effects, envelopes, outputs: ______________
Step 5  conflict list read before the import, lines: ____              not run
        Replace import done, clips placed as expected in Resolume:     not run   (yes / no, which are wrong)
        Undo once brought back the previous composition:               not run   (yes / no)
        Second import of the same file copied no new media:            not run   (yes / no)
        Second import gave the same composition:                       not run   (yes / no)
Step 6  Position X and Scale with the option off: picture matches?     not run
        with the option on: picture matches, off by (pixels)?          not run
        Blend modes in the file (names) and what the layer shows:      not run
        Anything that looked wrong:                                    not run

Files sent: report .json / report .txt / trimmed .avc (licence: ______)
Other notes:
```

## What the answers settle
- Step 2 and 3 tell whether the file is read at all and whether the check is repeatable on your data.
- Step 4 and the list of unread kinds are what the tables are written from: an effect, a parameter or an envelope that a real file holds can get its row, with the line cited, in [RESOPORT_EVIDENCE.md](RESOPORT_EVIDENCE.md).
- Step 5 settles undo, repeatability and "no data loss" on a real show; the tests only did it on the two real files with small stand-in media.
- Step 6 settles whether Position X, Scale and the 14 blend modes that no real file shows can move from approximate to exact. The manual tests `M-RP-2` (blend names) and `M-RP-8` (position, scale, anchor, rotation) have the details.

## What this page does not do
It does not turn any value into "exact" by itself, and it does not add any Resolume effect to the tables. A row is only added when a file that holds it is in the repository ([RESOPORT_EVIDENCE.md](RESOPORT_EVIDENCE.md), "How an entry gets added").
