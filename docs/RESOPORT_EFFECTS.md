# ResoPort effects: effect chains and parameters

This page lists every kind of effect that ResoPort finds in the effect chain of a Resolume composition (`.avc`), every setting of such an effect that it reads, what each becomes in NyrexVJ and how sure that is. The tables are the program: they are printed from `src/core/resoport_effect_map.cpp`, and `nvj_resoport_effects_tests` fails when a row here differs from a row in the code, when a row cites a line of a real file that does not hold what the row says, or when a real file holds an effect type that no row covers.

It belongs to [ADR 0109](adr/0109-resoport-effect-lists-are-read-and-reported-and-no-effect-is-taken-over-without-evidence.md) and extends [RESOPORT.md](RESOPORT.md) and [RESOPORT_MAPPING.md](RESOPORT_MAPPING.md). The transform of an owner and the transport of a clip are on that other page. The automation of values is not part of this page.

**What this page does not claim.** Everything here was read from two real files: one saved by Arena 7.22.4 and one made by a script that names 7.29.0 in its header (see `tests/data/resoport/README.md`). Neither file comes with a picture of what Resolume showed, and neither holds a built-in Resolume effect. No Resolume effect is therefore matched to a NyrexVJ effect, and the shipped table maps nothing. The code that would take an effect over, when a row says it may, is tested with a table that is made for the test and labelled as such in the test.

## What the two files hold
- **7.22.4 (real file).** 6 effects in the list of effects: 4 transforms that were inserted into the list, one `TextEffect` on the composition and one `TextBlock` on a layer group. Another 13 transforms are the built-in transform of an owner, which is the transform mapping and not an effect. Every effect sits in a `DryWetEffect` wrapper whose mixer is the plain `Alpha` mixer without parameters.
- **7.29.0 (made by a script).** 2 effects in the list of effects, both of type `FFGLEffect` (a plugin of the Kosmik pack, one on the composition and one on a clip). Another 14 transforms are the built-in transform of an owner.
- **No built-in Resolume effect is in either file.** There is no Blur, Hue Rotate, Vignette or any other. The type string, the parameter names, the value ranges and the defaults of such an effect are therefore not known, and no effect is matched by its name.
- **Ranges.** A `ParamRange` holds a `value` and a `default`. It holds no smallest and largest value, so no value of an effect can be converted exactly.
- **Bypass.** No effect holds a field for bypass or enabled. The only field about switching off is `View bCanBeDisabled`, which is 0 on all 31 views of both files.

## How to read the tables
- **Evidence.** `7.22.4:82` is line 82 of `arena-7.22.4-groups-transform-text.avc`, where the element stands. The test opens the file, takes that line and checks that it holds the type, the unique type id or the XML name of the row. `none` means that neither real file has anything for it, and such a row can only say "not supported".
- **Accuracy.** `exact`: the value means the same in NyrexVJ and that was verified. `approximate`: the meaning is known but not verified against a picture, so it is only taken over when you ask for it (below). `not supported`: nothing is taken over, and the effect and its values are listed in the report.
- **Plugin.** `yes` for an effect that comes from another program through the FFGL interface. The import does not connect such an effect to the FFGL plugins of NyrexVJ (since 0.123.0), so it is named and nothing runs in its place.

## Effect types
<!-- effects:begin -->
| Id | Type | Unique type id | NyrexVJ effect | Accuracy | Plugin | Evidence | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `effect.transform_inserted` | `TransformEffect` | `17122039101699797593` | - | not supported | no | 7.22.4:59 | a transform that was inserted into the effect list; its position, scale, rotation and anchor are the values of the transform mapping (RESOPORT_MAPPING.md, row transform.inserted), none of which is exact, so no effect slot of type Transform is made from it; it is listed with its place in the chain |
| `effect.text` | `TextEffect` | `742517306102898930` | Text | approximate | no | 7.22.4:82 | the text is taken over word for word into the Text effect; the units of the size, the position and the colour of Resolume text are not verified, so they stay at the defaults of the Text effect |
| `effect.text_block` | `TextBlock` | `920556808353999712` | Text | approximate | no | 7.22.4:166 | the text is taken over word for word into the Text effect; the box, the size, the position and the colour of the Resolume text block are not verified, so they stay at the defaults of the Text effect |
| `effect.ffgl` | `FFGLEffect` | (any) | - | not supported | yes | 7.29.0:40 | an FFGL plugin that comes from another program; the import does not connect it to the FFGL plugins of NyrexVJ, so the plugin is named in the report and nothing runs in its place; add it again by hand |
| `effect.builtin_other` | (any other type) | (any) | - | not supported | no | none | no real file holds a built-in Resolume effect such as Blur, Vignette or Hue Rotate, so the type strings, the parameter names, the value ranges and the defaults are not known; no effect is matched by its name |
<!-- effects:end -->

## Settings of an effect
<!-- effect-settings:begin -->
| Id | XML name | XML path | Unit | NyrexVJ target | Accuracy | Evidence | Note |
| --- | --- | --- | --- | --- | --- | --- | --- |
| `effect.order` | `RenderPassChain` | RenderPassChain/RenderPass | list position | the effect slots in the same order, first slot first | approximate | 7.22.4:37 | the effects of an owner are taken in the order of the file, the built-in transform first; that Resolume applies the list in this order was not compared with a picture; there is no other order to choose, so the option for approximate values does not switch it |
| `effect.mixer_type` | `Mixer` | RenderPass[DryWetEffect]/ChoosableMixer/RenderPass@type | mixer name | Normal blend at opacity 1, the defaults of an effect slot | approximate | 7.22.4:76 | in all 8 wrappers of both files the mixer is the plain Alpha mixer, which is read as neutral and writes nothing; an effect with any other mixer is not taken over; the option for approximate values does not switch it |
| `effect.mixer_params` | (none in the files) | - | - | opacity and blend of an effect slot | not supported | none | the mixer of an effect holds no parameters in any file, so an opacity or a blend inside it is not read and an effect whose mixer has parameters is not taken over |
| `effect.bypass` | (none in the files) | - | - | EffectSlot::enabled | not supported | none | no effect in the files has a bypass or enabled field; the only field about switching off is View bCanBeDisabled, which is 0 on all 31 views of both files and so does not tell an effect that is on from one that is off; every taken effect is on |
| `param.range` | `ParamRange` | RenderPass[Effect]/Params/ParamRange | unit of the parameter | EffectSlot::params[i] after a linear conversion by the range of the table row | approximate | 7.22.4:90 | the file holds a value and a default but not the smallest and largest value of the parameter, so the range comes from the table and cannot be exact without a picture from Resolume; a value outside the range is clamped and listed, a value that is not a number is left at the default and listed |
| `param.choice` | `ParamChoice` | RenderPass[Effect]/Params/ParamChoice | choice number | - | not supported | 7.29.0:40 | the choices are not stored (storeChoices=0), so the numbers have no names and no meaning in the file |
| `param.color` | `ParamColor` | RenderPass[Effect]/Params/ParamColor | 32 bit number | - | not supported | 7.22.4:89 | the channel order and the colour space of the number are not verified |
| `param.text` | `ParamText` | RenderPass[Effect]/Params/ParamText | text | the text of the Text effect | approximate | 7.22.4:84 | the parameter named Text of a TextEffect or a TextBlock is copied as it is, cut after 240 bytes; ParamText of any other effect is not read |
<!-- effect-settings:end -->

## What happens to an effect
1. **Which effects.** Every render pass with `baseType="Effect"` that is not the built-in transform of its owner. An unwrapped `TransformEffect` is the built-in transform and belongs to the transform mapping. A transform inside a `DryWetEffect` wrapper is an effect of the list: it is listed here and counted once more in "transforms inserted", which equals the count of the transform mapping.
2. **Where it sits.** The owner (composition, layer group, layer or clip) and the position in the chain, counted from the built-in transform as position 1. The report names both.
3. **The row.** The type and the unique type id pick a row of the table. A type without a row falls to `effect.builtin_other`. A row with the accuracy `not supported` takes nothing over and says why.
4. **Owners that are not in the composition.** NyrexVJ has 4 layers and 2 layer groups, and a clip only counts when its cell is in the composition. The effects of anything else are listed and marked "left out with its owner".
5. **The mixer.** An effect is only taken over when its mixer is the plain `Alpha` mixer without parameters. What another mixer does to an effect is not verified, so such an effect is listed as "not taken over".
6. **Slots.** A layer, a layer group and the composition have 4 effect slots each, taken in the order of the file. The fifth effect of an owner is listed as "no effect slot". A clip has no effect slots in NyrexVJ, and moving its effects to the layer would change the picture of the other clips on it, so a clip effect is listed as "no effect slot".
7. **Parameters.** A parameter is converted only when the table row has a rule for its name and kind. The value is mapped linearly from the range of the rule to 0 to 1 and clamped. A value that is outside the range is taken at the limit and listed as clamped. A value that is not a number, an animated value and a parameter without a rule keep the default and are listed. A parameter that is not in the file takes the default of the rule if the rule has one.
8. **All decks.** The layers, layer groups and the composition belong to the composition and not to a deck in the file, so the effect slots are written into every deck, like the blend mode.
9. **Limits.** At most 4,096 effects with at most 64 parameters each are listed, the total is counted and the report says how many are listed.

## The option for approximate values
The import dialog has the option **Also take over values that are only approximate (position, scale, text clips)** (off by default; it is not remembered). Its label names what it switches today: Position X and Scale, and since 0.121.0 the text generators that become text clips. It would also decide about an effect type whose row is `approximate`. The settings `effect.order`, `effect.mixer_type` and `param.range` are not switched by it: they apply to every effect that a row allows.

With the shipped table the option changes nothing for effects, because no effect type has a row that maps. The label has to name effects in the same change that adds the first such row.

## What the report shows
- **JSON.** The key `effectMapping` holds the counts, the total, the number listed and one entry per effect with its owner, its position, its type, its parameters, its mixer, its outcome and the reason. `version` stays 1, and the older key `effects` is unchanged.
- **Text.** The section "Effect chains" lists the same, and the line "No field in the files, so nothing was read or guessed" names the rows that have no evidence.
- **Dialog.** The result lines say how many effects were taken over, how many need a plugin, how many were not taken over, how many have no slot and how many were left out with their owner.

## How a row gets added
A built-in Resolume effect gets a row when a real file holds it with its type string, its unique type id and its parameters, the line is cited, the NyrexVJ effect it becomes is named, and the range and the unit of each parameter are known from the file or from a picture that was compared. Without that, the row stays `not supported`. An accuracy of `exact` additionally needs that picture.
