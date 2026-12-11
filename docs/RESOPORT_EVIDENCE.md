# ResoPort evidence: which real file shows which entry

Every table of ResoPort says what a field, an effect, a blend mode or a setting of a Resolume composition (`.avc`) becomes in NyrexVJ and how sure that is. This page puts all of them side by side and says, for every entry, which real file and which line shows it. It is printed from the code (`src/core/resoport_evidence.cpp` and the four tables it collects), and `nvj_resoport_evidence_tests` fails when a row here differs from the code, when a cited line does not hold what the entry says, when a file or its licence is not what this page says, or when an entry that no real file shows is anything but "not supported" (the one named exception is the blend modes below).

It belongs to [ADR 0134](adr/0134-resoport-evidence-index-blend-modes-by-name-conflict-list-and-the-check-command.md) and extends [RESOPORT.md](RESOPORT.md), [RESOPORT_MAPPING.md](RESOPORT_MAPPING.md), [RESOPORT_EFFECTS.md](RESOPORT_EFFECTS.md) and [RESOPORT_AUTOMATION.md](RESOPORT_AUTOMATION.md). Those pages say what each entry means; this page says what stands behind it.

**What this page does not claim.** There are two real files, and none of them comes with a picture of what Resolume showed. An entry that cites a line says "this name stands in that file at that line", not "this is what Resolume does". No Resolume effect, no parameter name and no unit is matched to NyrexVJ unless a file holds it, and no file holds a built-in Resolume effect.

## The files
Both are in `tests/data/resoport/` with the licence text named below and the origin in `tests/data/resoport/README.md`. The test hashes each file and compares it with this table and with that README.

<!-- evidence-files:begin -->
| Short name | File | What it is | Origin | Licence file | SHA-256 |
| --- | --- | --- | --- | --- | --- |
| `7.22.4` | `arena-7.22.4-groups-transform-text.avc` | a real save by Resolume Arena 7.22.4 | test-data/111.avc in tijnisfijn/resolume-composition-converter, commit c5a29ef3f6bf79111c8d83663b0c36b61c00a55a, MIT, the user name in eight recorded media paths was replaced | `LICENSE-resolume-composition-converter.txt` | `02fcb23b6a8f13ec579289bef8668243f7677945a98b5a3d65af61e3e9ff9dec` |
| `7.29.0` | `arena-7.29.0-four-groups-ffgl.avc` | a file written by a script that names Resolume Arena 7.29.0 in its header, not a save by Resolume | composition/Kosmik Selftest.avc in Lucation321/kosmik-vj-pack, commit 8525ad0b551794f732adca27dd023214f558e069, MIT, not changed | `LICENSE-kosmik-vj-pack.txt` | `4bb53e98fb17b887584186bf92c1c6465d5a3e6462d5739cc02d36e3f8172567` |
<!-- evidence-files:end -->

## How many entries rest on what
<!-- evidence-counts:begin -->
| What | Number |
| --- | --- |
| entries | 92 |
| cite a line of the file 7.22.4 | 44 |
| cite a line of the file 7.29.0 | 3 |
| cite no line (nothing in any real file) | 45 |
| of those, taken over by their name only (the blend modes that no real file shows) | 24 |
<!-- evidence-counts:end -->

## The rules the test enforces
1. **A line must hold the entry.** `7.22.4:194` is line 194 of the 7.22.4 file. The line must hold the XML name (as a `name`, a `type`, an element or an attribute), the unique type id where the entry has one, and the element tag of its path.
2. **No line, no mapping.** An entry that cites `none` is never `exact`. In every table except the blend modes it is `not supported`: nothing is read into the project, and the report names it.
3. **The one exception is named.** The 24 blend modes that no real file shows are taken over by their name, as ResoPort always did, and are `approximate` with the reason below. The dialog lists every layer that uses one (the list **Conflicts, cells that are not placed and values taken over by name only**) and the report counts them (`layerBlendsNameOnly`, `blendsNameOnly`) and lists their names.
4. **Every real name is covered.** The test reads the blend mixers of both files and fails when one of them has no row, or a row with another unique type id. The effect types, the settings, the automation elements and the transform fields have the same check in their own tests.
5. **Exact needs a line.** Only an entry that cites a real line can be `exact`.

## The entries
`Accuracy` is the state in the table of that entry. `none` in the last column means that neither file holds it.

<!-- evidence-entries:begin -->
| Table | Id | XML name | Unique type id | Accuracy | Evidence |
| --- | --- | --- | --- | --- | --- |
| transform, transport and mixer | `transform.position_x` | `Position X` | - | approximate | 7.22.4:40 |
| transform, transport and mixer | `transform.position_y` | `Position Y` | - | not supported | 7.22.4:43 |
| transform, transport and mixer | `transform.scale` | `Scale` | - | approximate | 7.22.4:441 |
| transform, transport and mixer | `transform.rotation_z` | `Rotation Z` | - | not supported | 7.22.4:67 |
| transform, transport and mixer | `transform.anchor_x` | `Anchor X` | - | not supported | 7.22.4:46 |
| transform, transport and mixer | `transform.anchor_y` | `Anchor Y` | - | not supported | 7.22.4:49 |
| transform, transport and mixer | `transform.anchor_z` | `Anchor Z` | - | not supported | 7.22.4:52 |
| transform, transport and mixer | `transform.inserted` | `dwType` | - | not supported | 7.22.4:59 |
| transform, transport and mixer | `transform.fit` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `transport.type` | `TransportType` | - | not supported | 7.22.4:395 |
| transform, transport and mixer | `transport.start_stop` | `startStop` | - | not supported | 7.22.4:592 |
| transform, transport and mixer | `transport.range` | `minMax` | - | not supported | 7.22.4:411 |
| transform, transport and mixer | `transport.tempo_synced` | `TempoSynced` | - | not supported | 7.22.4:407 |
| transform, transport and mixer | `transport.duration_scalable` | `DurationIsScalable` | - | not supported | 7.22.4:406 |
| transform, transport and mixer | `transport.loop` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `transport.speed` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `transport.reverse` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `transport.quantize` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `transport.trigger` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `clip.opacity` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `clip.blend` | (none in the files) | - | not supported | none |
| transform, transport and mixer | `mixer.opacity` | `Opacity` | - | exact | 7.22.4:301 |
| transform, transport and mixer | `mixer.blend` | `Blend` | - | approximate | 7.22.4:265 |
| blend mode | `blend.alpha` | `Alpha` | `A006` | exact | 7.22.4:194 |
| blend mode | `blend.add` | `Add` | `A005` | exact | 7.22.4:267 |
| blend mode | `blend.normal` | `Normal` | - | approximate | none |
| blend mode | `blend.over` | `Over` | - | approximate | none |
| blend mode | `blend.screen` | `Screen` | - | approximate | none |
| blend mode | `blend.multiply` | `Multiply` | - | approximate | none |
| blend mode | `blend.subtract` | `Subtract` | - | approximate | none |
| blend mode | `blend.difference` | `Difference` | - | approximate | none |
| blend mode | `blend.exclusion` | `Exclusion` | - | approximate | none |
| blend mode | `blend.overlay` | `Overlay` | - | approximate | none |
| blend mode | `blend.soft_light` | `Soft Light` | - | approximate | none |
| blend mode | `blend.hard_light` | `Hard Light` | - | approximate | none |
| blend mode | `blend.lighten` | `Lighten` | - | approximate | none |
| blend mode | `blend.darken` | `Darken` | - | approximate | none |
| blend mode | `blend.color_dodge` | `Color Dodge` | - | approximate | none |
| blend mode | `blend.linear_burn` | `Linear Burn` | - | approximate | none |
| blend mode | `blend.burn` | `Burn` | - | approximate | none |
| blend mode | `blend.difference_i` | `Difference I` | - | approximate | none |
| blend mode | `blend.cut` | `Cut` | - | approximate | none |
| blend mode | `blend.luma_key` | `Luma Key` | - | approximate | none |
| blend mode | `blend.luma_key_i` | `Luma Key I` | - | approximate | none |
| blend mode | `blend.luma_is_alpha` | `Luma is Alpha` | - | approximate | none |
| blend mode | `blend.displace` | `Displace` | - | approximate | none |
| blend mode | `blend.50mask` | `50Mask` | - | approximate | none |
| blend mode | `blend.rgb` | `RGB` | - | approximate | none |
| blend mode | `blend.video_bumper` | `Video Bumper` | - | approximate | none |
| effect type | `effect.transform_inserted` | `TransformEffect` | `17122039101699797593` | not supported | 7.22.4:59 |
| effect type | `effect.text` | `TextEffect` | `742517306102898930` | approximate | 7.22.4:82 |
| effect type | `effect.text_block` | `TextBlock` | `920556808353999712` | approximate | 7.22.4:166 |
| effect type | `effect.ffgl` | `FFGLEffect` | - | not supported | 7.29.0:40 |
| effect type | `effect.builtin_other` | (none in the files) | - | not supported | none |
| effect setting | `effect.order` | `RenderPassChain` | - | approximate | 7.22.4:37 |
| effect setting | `effect.mixer_type` | `Mixer` | - | approximate | 7.22.4:76 |
| effect setting | `effect.mixer_params` | (none in the files) | - | not supported | none |
| effect setting | `effect.bypass` | (none in the files) | - | not supported | none |
| effect setting | `param.range` | `ParamRange` | - | approximate | 7.22.4:90 |
| effect setting | `param.choice` | `ParamChoice` | - | not supported | 7.29.0:40 |
| effect setting | `param.color` | `ParamColor` | - | not supported | 7.22.4:89 |
| effect setting | `param.text` | `ParamText` | - | approximate | 7.22.4:84 |
| automation, generator and composition setting | `envelope.points` | `ModifierEnvelope` | - | not supported | 7.22.4:828 |
| automation, generator and composition setting | `envelope.duration` | `DurationSource` | - | not supported | 7.22.4:816 |
| automation, generator and composition setting | `envelope.phase` | `PhaseSourceTimeline` | - | not supported | 7.22.4:817 |
| automation, generator and composition setting | `envelope.play_mode` | `PlayMode` | - | not supported | 7.22.4:1111 |
| automation, generator and composition setting | `generator.wire` | `WireGenerator` | - | not supported | 7.22.4:811 |
| automation, generator and composition setting | `generator.ffgl` | `FFGLGenerator` | - | not supported | 7.29.0:28 |
| automation, generator and composition setting | `generator.text_block` | `BlockTextGenerator` | - | approximate | 7.22.4:712 |
| automation, generator and composition setting | `generator.text` | `TextGenerator` | - | approximate | 7.22.4:1058 |
| automation, generator and composition setting | `clip.trigger_cell` | `Clip` | - | exact | 7.22.4:389 |
| automation, generator and composition setting | `composition.identity` | `Composition` | - | exact | 7.22.4:2 |
| automation, generator and composition setting | `composition.layer_groups` | `layerGroup` | - | exact | 7.22.4:198 |
| automation, generator and composition setting | `composition.speed` | `Speed` | - | not supported | 7.22.4:11 |
| automation, generator and composition setting | `composition.shortcut_presets` | `MidiShortcutPreset` | - | not supported | 7.22.4:15 |
| automation, generator and composition setting | `composition.notes` | `Note` | - | not supported | 7.22.4:1172 |
| automation, generator and composition setting | `composition.relative` | `compositionIsRelative` | - | not supported | 7.22.4:2 |
| automation, generator and composition setting | `composition.tempo` | `TempoController` | - | not supported | 7.22.4:365 |
| automation, generator and composition setting | `composition.crossfader` | `Blend mode` | - | not supported | 7.22.4:359 |
| automation, generator and composition setting | `composition.column_groups` | `groupIndex` | - | not supported | 7.22.4:380 |
| automation, generator and composition setting | `audio.track` | `AudioTrack` | - | not supported | 7.22.4:25 |
| automation, generator and composition setting | `dashboard.fold_state` | `FoldState` | - | not supported | 7.22.4:21 |
| automation, generator and composition setting | `output.advanced` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `output.slices` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `output.mapping` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `output.masks` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `output.warping` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `dashboard.content` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `midi.mapping` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `osc.mapping` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `dmx.mapping` | (none in the files) | - | not supported | none |
| automation, generator and composition setting | `timeline.show` | (none in the files) | - | not supported | none |
<!-- evidence-entries:end -->

## Blend modes
The blend mixer of a layer or a layer group is the `ChoosableMixer` named `Blend`; its `RenderPass` has the `type` that names the mode. Both real files hold two of them: `Alpha` (unique type id `A006`) and `Add` (`A005`). NyrexVJ knows 24 blend modes. Their names are the names that ResoPort has always matched, ignoring case, spaces and separators (`soft light`, `Soft_Light` and `SoftLight` are the same). A name that is not in the table is listed and Normal is used. A layer without a blend mixer uses Normal and is not listed.

<!-- blend:begin -->
| Id | Resolume name | Unique type id | NyrexVJ blend mode | Accuracy | Evidence | Note |
| --- | --- | --- | --- | --- | --- | --- |
| `blend.alpha` | `Alpha` | `A006` | Normal | exact | 7.22.4:194 | the blend mixer of a layer group in the real 7.22.4 file, and the mixer of every layer transition; the name and the unique type id are in the file, the picture was not compared with Resolume |
| `blend.add` | `Add` | `A005` | Add | exact | 7.22.4:267 | the blend mixer of two layers in the real 7.22.4 file (one with the parameter Opacity at 0.5); the name and the unique type id are in the file, the picture was not compared with Resolume |
| `blend.normal` | `Normal` | (not in any file) | Normal | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.over` | `Over` | (not in any file) | Normal | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.screen` | `Screen` | (not in any file) | Screen | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.multiply` | `Multiply` | (not in any file) | Multiply | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.subtract` | `Subtract` | (not in any file) | Subtract | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.difference` | `Difference` | (not in any file) | Difference | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.exclusion` | `Exclusion` | (not in any file) | Exclusion | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.overlay` | `Overlay` | (not in any file) | Overlay | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.soft_light` | `Soft Light` | (not in any file) | Soft Light | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.hard_light` | `Hard Light` | (not in any file) | Hard Light | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.lighten` | `Lighten` | (not in any file) | Lighten | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.darken` | `Darken` | (not in any file) | Darken | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.color_dodge` | `Color Dodge` | (not in any file) | Color Dodge | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.linear_burn` | `Linear Burn` | (not in any file) | Linear Burn | approximate | none | the name is the one NyrexVJ uses for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; it is taken over by its name as it always was and the dialog and the report list it as approximate |
| `blend.burn` | `Burn` | (not in any file) | Color Burn | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.difference_i` | `Difference I` | (not in any file) | Difference I | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.cut` | `Cut` | (not in any file) | Cut | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.luma_key` | `Luma Key` | (not in any file) | Luma Key | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.luma_key_i` | `Luma Key I` | (not in any file) | Luma Key I | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.luma_is_alpha` | `Luma is Alpha` | (not in any file) | Luma is Alpha | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.displace` | `Displace` | (not in any file) | Displace | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.50mask` | `50Mask` | (not in any file) | 50 Mask | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.rgb` | `RGB` | (not in any file) | RGB | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
| `blend.video_bumper` | `Video Bumper` | (not in any file) | Video Bumper | approximate | none | the name is the one the Resolume manual gives for this blend mode, but no real Resolume file holds a blend mixer of this name, so neither the spelling Resolume writes nor the look was seen; NyrexVJ has its own version of the mode since 0.125.0, and the dialog and the report list it as approximate |
<!-- blend:end -->

`Alpha` and `Add` are `exact` because the name and the unique type id are in a real file and are the same mode in NyrexVJ by name; the picture was not compared with Resolume (the manual test `M-RP-2` is for that). The rows that cite none were `exact` in the classification before 0.111.0, although no file shows that Resolume writes these spellings; they are `approximate` now, and the import itself did not change.

## What is not mapped and why
- **Every built-in Resolume effect** (Blur, Hue Rotate, Vignette and so on): no file holds one, so there is no type string, no unique type id, no parameter name and no range to cite. Nothing is matched by its name ([RESOPORT_EFFECTS.md](RESOPORT_EFFECTS.md)).
- **Position Y, rotation, anchors, loop, speed, reverse, quantize, trigger, clip opacity, clip blend**: either the files hold no such field (the row cites none) or they hold it with a meaning that cannot be told from the files ([RESOPORT_MAPPING.md](RESOPORT_MAPPING.md)).
- **Envelopes, Wire patches, outputs, slices, masks, warping, dashboard content, MIDI, OSC, DMX, a show timeline**: read and listed or looked for by name, never converted ([RESOPORT_AUTOMATION.md](RESOPORT_AUTOMATION.md)).
- **Other versions of Resolume.** A version other than 7.22.4 and 7.29.0 is read with the layout of those two and flagged as not checked.

## How an entry gets added
A real file that holds it, the line cited, the table changed in the code, this page printed again (`nvj_resoport_evidence_tests --print-doc` writes the blocks) and the test run. A file that is added goes into `evidenceFiles()` with its licence and its SHA-256, and into `tests/data/resoport/README.md`. How to collect such files from your own shows is in [RESOPORT_MEASUREMENT.md](RESOPORT_MEASUREMENT.md).
