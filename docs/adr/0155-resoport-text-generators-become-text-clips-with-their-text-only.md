# ADR 0155: ResoPort text generators become text clips with their text only

- **Status:** Accepted (0.121.0). Checked with the real 7.22.4 file in `nvj_resoport_tests`, `nvj_resoport_automation_tests` and `nvj_resoport_evidence_tests`. Not checked: a real show composition, a picture from Resolume, the import in the window with a person clicking through it.
- **Date:** 2026-12-08
- **Owners:** Maintainers (pending assignment)
- **Related:** [ADR 0110](0110-resoport-automation-is-read-and-reported-and-nothing-is-converted-without-evidence.md), [ADR 0107](0107-resoport-transform-and-transport-mapping-and-a-complete-undo.md), [ADR 0134](0134-resoport-evidence-index-blend-modes-by-name-conflict-list-and-the-check-command.md), [RESOPORT_AUTOMATION.md](../RESOPORT_AUTOMATION.md), [KI-37](../KNOWN_ISSUES.md)

## Context

The task was to map every field of a Resolume composition into NyrexVJ effects, parameter values, transform, transport and automation that can be verified, and to report the rest per item. The code check showed that the two real files verify nothing more for effects, transform, transport or automation than what was already mapped: no built-in Resolume effect is in either file, the transform values have no picture to compare with, the transport axis is not in seconds, and the envelopes lie on generator parameters in an undocumented unit. Mapping any of these would be a guess.

One field is verifiable as it stands: the text of the two text generators of the 7.22.4 file. `BlockTextGenerator` (line 712) and `TextGenerator` (line 1058) hold a `ParamText` named `Text` whose `value` is the string that is shown. NyrexVJ has text clips (`.nyxtext` files in the library). How Resolume lays the text out (font, size, position, rotation, colours, outline, spacing, glow, opacity) is not verified.

## Decision

1. **Read.** For a clip with a `GeneratorVideoSource`, the first child render pass with `baseType="Generator"` gives `ClipInfo::generatorType`. For a text generator, the `value` of `ParamText[Text]` becomes `ClipInfo::text` (at most 4,096 bytes), and the names of the other parameters of the generator are kept (at most 32).
2. **Only with the option for approximate values.** The option of the import dialog is renamed to "Also take over values that are only approximate (position, scale, text clips)". With it on, the import writes one text file per text generator clip in a chosen deck and inside the grid (`Resolume <clip name>`, made unique), rescans the library and places the text clip in the cell of the generator, with the clip name as the label. The new text files are added to the list of created files, so a failed save of the preset removes them again. With it off the clip stays a generator clip and is counted as `textClipsHeldBack`.
3. **Per item.** The cell state is "text generator, taken over as a text clip with its text only"; the JSON report has `text`, `generator` and `notTakenOver` (the names of the other parameters of that generator), the text report lists the same. The classification has two lines: approximate for the text clips, not supported for the held back ones. The counts are `clipsText` and `textClipsHeldBack`; text generators are no longer counted in `clipsGenerator`.
4. **Table.** The automation table replaces the row `generator.other` with `generator.text_block` (7.22.4:712) and `generator.text` (7.22.4:1058), accuracy approximate, state "text taken over when approximate values are on". The table check allows approximate only with that state. The evidence index has 82 entries.
5. **Everything else stays as it was.** No effect, transform, transport or envelope is mapped beyond the existing rows. The Wire and FFGL generators and any other generator type stay generator clips.

## Alternatives considered

- **Take over Size, Position and Colour too.** Rejected: the units and the channel order are not verified.
- **Take over the text without the option.** Rejected: the clip looks different from Resolume, which is what "approximate" means in ResoPort.
- **Map built-in Resolume effects by name.** Rejected again: no real file holds one.

## Consequences

- The 7.22.4 file gives two text clips with the text "Resolume" when the option is on, and two held back text generators when it is off.
- Undo of an import brings the composition back; the text files stay in the library, like copied media files.
- The old key of the option label in the 15 translation tables is replaced by the new one.
