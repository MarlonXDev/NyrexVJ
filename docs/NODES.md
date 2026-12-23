# Node effect editor

NyrexVJ has a node editor for effects, sources, transitions and mixers. You connect nodes (inputs, maths, colour, distortion, noise, shapes, sound, MIDI, OSC, pictures, memory) and the program turns the graph into one GLSL shader. The result is an ordinary part of the program: an effect is in the library under the name `Node: <name>` and can be put on a clip, a layer or the master, a source plays like a clip, a transition is in the list of the transitions and a mixer is in the Blend list of every layer. Graphs are stored as small text files that can be shared.

Design and reasons: [ADR 0017](adr/0017-node-effect-editor.md), and for groups, comments, copy and paste, transition graphs and the canvases of the event and geometry graph [ADR 0084](adr/0084-node-workflow-groups-comments-transition-graphs-and-shared-canvas.md). The numbers in this file come from tests, a benchmark with a software rasteriser and a scripted run of the editor. Nothing was tried on a real graphics card or on Windows at run time, see [What was not tested](#what-was-not-tested).

## Quick start

1. Open the editor: Creator menu, Node effect editor, or the **Edit nodes** button under an effect of this kind in the effect rack, or start the program with `--node-editor`.
2. Press **Examples** and **Open** at one of the fifteen graphs, or press **New**. **Create examples** writes all of them into your folder at once.
3. Right click in the graph and search for a node. Drag from a pin to another pin to connect. The **Output** node is the end of every graph.
4. The graph is saved a moment after every change (0.35 s after you let go of the mouse) and the shader is rebuilt. The status line at the bottom says that the effect compiles, the number of picture reads and whether the previous frame is used, or shows the error on the node that causes it.
5. Press **Add to layer** (the layer that is selected in the program) to use an effect, or find it in the effect browser under `Node: <name>`.

## The editor

| Action | How |
| --- | --- |
| Add a node | Right click on empty space or Shift+A, type to search, click the node or press Enter for the first one |
| Connect | Drag from an output pin (right side) to an input pin (left side) |
| Add a node that fits | Let go of a wire on empty space. The Add menu then lists only nodes that can take this wire; **Also show nodes that do not fit** lists all of them |
| Put a node into a wire | Double click the wire and choose a node, or drop a loose node on the wire. The menu lists only nodes that fit |
| Remove a link | Drag a connected input away, or right click the node, Disconnect inputs or Disconnect outputs |
| Change a value | Drag the value box left or right, or double click or Ctrl+click it and type. Formulas work: `1/3`, `2*pi`, `sqrt(2)`. A text that starts with `*`, `/` or `+` works on the present value: `*2`, `/2`, `+0.1` |
| Change the kind of a node | Right click, **Change into**. Wires and values that fit stay, the number of lost wires is shown |
| Copy values to another node | Right click, **Copy the values**, select other nodes, right click, **Paste the values**. Values with the same name are taken over |
| Settings of a node | Double click its title, or right click, **Settings of the node...** (Text, Image File, LUT, Video Clip, Shader Code, MIDI Controller, MIDI Note, OSC Address, Program Value) |
| Pass a node through | Alt+B or right click, **Bypass**: the first input goes straight to the output |
| Delete a node | Select it and press Delete or Backspace, or right click, Delete (the Output node cannot be deleted) |
| Duplicate | Ctrl+D or right click, Duplicate. Alt and drag copies as well |
| Move the view | Middle mouse button or drag on empty space, or drag in the overview |
| Undo and redo | Ctrl+Z and Ctrl+Y, or the buttons |
| Tidy up | **Arrange** places the nodes in columns from the inputs to the output, **Snap** keeps them on a grid while you move them (hold Alt to move freely) |
| Select several | Ctrl+click nodes, or Shift+drag on empty space for a box |
| Copy, cut, paste | Ctrl+C, Ctrl+X, Ctrl+V. The parts go to the system clipboard as text, so they can be pasted into another graph or into another NyrexVJ |
| Group | Select nodes, then **Group** or Ctrl+G, and give the group a name |
| Open a group | Double click the group node, **Back** leaves it |
| Comment | Right click on empty space, **Add a comment**; double click the comment, or right click it and choose **Edit the text**, to change the text; drag its corner to resize |
| Find | **Find** or its key, type a part of the name, Enter picks the first node and moves the view to it |
| Zoom | Ctrl and the mouse wheel, or the keys `=`, `-` and `0` |

Inputs that have a connection show no value box, because the link wins. An input without a link shows its own value, which is baked into the shader (see [Limits](#limits-and-honest-notes)). A new link into an input that already has one replaces the old link. A connection that would make a loop or that cannot be converted is refused when you drop it.

Types: **Number** (one value), **Vector 2** (a position), **Colour** (red, green, blue) and **Colour with alpha**. A number can feed a vector or a colour (it is copied into every component), a Colour can feed a Colour with alpha (alpha 1) and the other way round (alpha is dropped). Nodes that work for several types (Add, Mix, Clamp and so on) take the widest type of their inputs. Vector 2 and a colour cannot be mixed.

### Live numbers

With **Values** on, the sockets and wires show what they carry right now: sound, MIDI, OSC, macros, program values, time, beat, controls and everything that is made from them by calculation. A colour shows as a small swatch. The editor calculates these numbers itself with the same formulas as the shader, once per frame and only while its window is open. A self test compares every node that has a number with the graphics card.

What depends on the position in the picture (a picture, a noise, a shape) has no single number, so the wire shows nothing. The **Monitor** shows it: click a point in its picture and the value at this point is read back from the graphics card, without waiting, a few frames later.

### Monitor

**Monitor** shows the picture at the selected node, on the clip of the selected layer; right click a node, **Show in the monitor** pins it. It works for every kind of graph, for nodes inside groups and for nodes with pictures, LUTs, live values, text and memory. A transition and a mixer have a slider for the progress or the opacity, and use the clips Plasma and Tunnel where no second picture is there. When a node cannot be shown the window says why (for example an error in the graph before it). The monitor draws 480 x 270 pixels, only while its window is open, and gives its memory back about two seconds after it is closed.

## Groups, comments, copy and paste

A **group** turns a few nodes into one node with the inputs and outputs that the nodes had to the rest of the graph. Pick nodes, press **Group** (Ctrl+G) and name the group. The group is listed under **Your groups**, can be added again from the add menu and can be used in any number of places in the same effect. Double click a group node to see and change its nodes, press **Back** to leave it. Inside a group, **Group Input** nodes are the inputs of the group node and **Group Output** nodes are its outputs. The default value of a number input is the value that shows on the group node, so it works as a parameter of the group.

- A group is stored inside the file of the effect. Copying the file copies its groups, and pasting nodes with a group into another effect brings the group with them. Two effects never share a group, and a group in one effect does not change when another changes.
- When a group is changed, every group node of that effect is updated to the new inputs and outputs. A connection that no longer fits is removed.
- Groups can contain groups, up to 4 levels deep, and a group may only use groups that are defined before it, so a loop of groups cannot be written.
- A group is put into the graph before the shader is made, so the effect is still one shader. The limits below count the nodes after that step. A node with memory inside a group that is used twice has a memory of its own in each place.
- Inside a group the editor does not make a shader. It shows a hint, and the whole effect is checked when you go back. The monitor and the live numbers work inside a group. Undo and redo work on one level: when you open or leave a group the history starts again.
- The Output node cannot be put in a group, and Group Input and Group Output nodes cannot be grouped again.
- A group that no node uses any more is removed from the file when the effect is saved.

A **comment** is a coloured box with up to 200 characters of text that you place behind nodes to say what they do. There can be 32 per graph, they have 6 colours, and they are saved with the file. The event graph and the geometry graph have the same comments.

**Search** in the add menu finds a node by parts of its name, in any order. **Arrange** puts the nodes in columns from the inputs to the output.

**Copy and paste** use the clipboard of the system as plain text that starts with `nyrexvj-graph-fragment`. The text says which kind of graph it comes from, and a fragment of an effect cannot be pasted into an event graph. Text from another program, a fragment from a newer program, a fragment over 256 KiB and a damaged fragment are refused with a message and change nothing. A paste follows every limit of the graph, leaves out what does not fit and says how many parts were skipped. The pasted nodes are picked, so they can be moved right away. The program reads the clipboard when you paste and when a menu opens, not all the time.

## Examples

**Examples** lists small finished graphs with a sentence about what each one shows. **Open** makes a copy of your own.

| Example | Kind | Shows |
| --- | --- | --- |
| Wavy Rainbow | Effect | Control nodes as sliders, Map Range |
| Mirror Swirl | Effect | Several distortions in a row |
| Kick Pulse | Effect | The Audio node |
| Trails | Effect | Previous Picture |
| Zoom Echo | Effect | Pass and Read Pass |
| Colour per Beat | Effect | Counter and Smooth, nodes with memory |
| Bass Follower | Effect | Envelope Follower |
| Title Wave | Effect | The Text node |
| Aurora | Source | A picture made from noise |
| Ring Swarm | Source | A Collection with Copy Number |
| Neon Path | Source | Path and Stroke |
| Spectrum City | Source | Spectrum |
| MIDI Keys | Source | MIDI Keyboard and MIDI Pitch Bend |
| Burning Edge | Transition | From Picture, To Picture and Progress |
| Glass Layer | Mixer | Layer Picture and Picture Below |

The geometry graph of the Clip Creator has examples of its own: Crystal Ring, Twisted Tower and Asteroid Field.

## Transitions

**New**, **New transition** makes a graph with the nodes **From Picture**, **To Picture** and **Progress** in the group Transition and an Output node. From Picture and To Picture give the colour of the picture that the transition leaves and of the one it goes to at a position, and Progress goes from 0 to 1 while the transition runs. A new transition starts as a mix of the two pictures by the progress.

- A transition is saved as `<name>.nyxtr` in the same folder as the effects and is compiled into a normal transition shader file `<name>.glsl` in the shader folder. It then appears in the list of custom transitions with the other shader transitions and is used by the existing transition renderer, with its fallback to a plain mix if the shader fails.
- The first line of the generated file says that it was made from a transition graph. The program only replaces and removes files with that line, so a shader file you wrote with the same name is never touched, and the editor says so.
- The status line says **The transition compiles** and the name in the transition list. A transition graph that has no connection from both From Picture and To Picture to the Output is refused with a message.
- The nodes From Picture, To Picture and Progress are only in transition graphs. Sound, macros, MIDI, OSC, program values, the clock, picture files, LUTs, live pictures, video, text and the person mask work in transitions.

## Sources and mixers

**New**, **New source** makes a graph that draws a picture of its own. It is saved as `<name>.nyxsrc` and compiled into a shader file `<name>.glsl` in the shader folder whose first line says that it was made from a source graph, so it appears in the Library as `Shader: <name>` and plays like any shader clip. The controls 1 to 16 are its shader controls. All live inputs, passes, memory nodes and Previous Picture work in a source.

**New**, **New mixer** makes a blend mode of your own, saved as `<name>.nyxmix`. The nodes **Layer Picture** (the colour of the layer, straight, with its grade), **Picture Below** and **Layer Opacity** exist only in mixers. The mixer is listed in the Blend list of every layer under **Your mixers**; the result is laid over the picture below with its alpha times the opacity of the layer. A mixer that does not compile is marked with `(!)`, and the layer uses its normal blend mode until it is fixed. Mixers ignore Fit and Fill of an own layer size and the channel switches of a clip, and they are not used in the linear light mode.

## Which nodes work where

| Nodes | Effect | Effect with passes or memory | Source | Transition | Mixer |
| --- | --- | --- | --- | --- | --- |
| Macro, MIDI, OSC, Program Value, Clock, Date | yes | yes | yes | yes | yes |
| Image File, LUT, NDI, Spout, Camera, Video Clip, Text, Person | yes | yes | yes | yes | yes |
| Pass, Read Pass, Delay Value, nodes with memory | yes | yes | yes | no | no |
| Previous Picture | yes | yes | yes | no | no |
| Depth | yes | yes | no | no | no |
| Picture, Sample Picture, Blur, Edges, Sharpen, Colour Split, Glow and everything else that reads the picture of the layer | yes | yes | no | no | no |

A node that does not exist in a kind of graph is not in its Add menu. If one gets there anyway (by paste or a hand edited file) the graph is refused with a message on the node that names the reason; nothing gives an empty picture silently.

## Passes, delays and collections

- **Pass** renders what arrives at its input into buffer A, B, C or D (Size from a quarter to the full picture) and gives that picture on. **Read Pass** reads a buffer at any position, so a blur or a displacement can read a pass many times. Reading the buffer of the pass you are in gives the picture of the last frame, which is how feedback works in the middle of a graph. The passes run in the order A, B, C, D and then the picture; a pass that reads a later buffer sees the last frame. Two nodes cannot write the same buffer.
- **Delay Value** keeps the value at its input (taken in the middle of the picture) for up to 120 frames in a small buffer of its own and gives the value of Frames ago.
- A graph with one of these nodes is compiled into a shader file with buffers. In an effect it runs as a shader filter in its slot, with all 16 controls. Every slot has its own buffers.
- Right click a group, **Turn into a collection**: the group runs up to 64 times inside a loop. **Copies** sets how many and may change every frame, **Combine** adds the copies, keeps the lightest, lays them over each other (front to back, premultiplied) or averages them. Inside the group, **Copy Number** gives Index, Count and Share (0 to 1) of the copy. The group needs one Group Output (Colour with alpha) and no Group Inputs. **Turn back into a group** undoes it.

## Nodes with memory

These nodes remember something from one frame to the next. The value at their inputs is taken in the middle of the picture, so they are for numbers (sound, MIDI, controls, beat) and not for pictures.

| Node | What it remembers | Values |
| --- | --- | --- |
| Smooth | Follows a value softly | Rise and Fall: seconds to nine tenths of the way, separate for up and down |
| Envelope Follower | How strong a signal is | Attack, Release and Hold in seconds |
| Sample and Hold | The value at the moment when Take goes from 0 to 1 | |
| Counter | How often Count went from 0 to 1 | Steps: starts again at 0 after this number, 0 counts on. Outputs the number and the share from 0 to 1 |
| Trigger | Crossing a level | Level, Fires (going up, going down, both), Margin against trembling, Pause between two triggers. Outputs one frame of 1, whether the value is above, and the seconds since the last trigger |

- **Start** says what happens when the clip starts: **Keep running** goes on, **Reset on clip start** goes back to the start. A reset happens for the clip of the layer the effect sits on.
- The memory belongs to the place where the effect is used: the same effect on two layers counts on its own, and a collection or a group used twice has one memory for each place.
- The memory is empty after a program start, after loading a show and after the effect was not drawn for more than three frames. Nothing of it is saved in the show.
- The memory is one small texture (one pixel for each node, 32 at most). It costs one tiny draw per frame.

## Live inputs

- **Macro** reads one of the 64 macros of the composition with its modulation. **Program Value** reads any value of the program by its name: the sound bands and groups, LFOs, the timecode, the person tracking, the sync source and the OSC inputs that other parts of the program offer.
- **MIDI Controller**, **MIDI Note**, **MIDI Keyboard** and **MIDI Pitch Bend** hear every MIDI input of the program. Channel 0 is every channel. The settings of the node show the last knob or key; **Use it on any channel** and **Use it on this channel** take it over. MIDI that is mapped to a control of the program still reaches the node.
- **OSC Address** reads any address: type it or choose it from the list of what has arrived. Argument is the number of the value in the message, Lowest and Highest are turned into 0 to 1, Raw gives the number itself and Live is 1 once something has arrived. **OSC Value** reads `/nyrex/node/1` to `/nyrex/node/16`. OSC has to be on in the settings.
- **Clock** gives the hours, minutes and seconds of the local time and Day from 0 to 1, **Date** the year, month and day.
- **Spectrum Range**, **Read Spectrum Bin** (64 bands), **Spectral Centroid**, **Spectral Flatness** and **Spectral Flux** (how fast the spectrum changes, measured once per frame).
- **Path** (up to six points, open or closed, with Trim From and To, and a Move input per point) gives Distance, Inside and Along; **Stroke** draws a line from a distance with Width, Softness and Offset.
- **Person** and **Depth** read the person mask and the depth estimate that the effects use.

A graph can use up to 32 different live values. The same value read by several nodes counts once.

### Pictures

- **Image File** and **LUT** take a file: a picture (or **Snapshot of the output**, saved as a PNG in the folder `snapshots` of the data folder) and a .cube file from the LUT folder. Files are read in the background, never while a frame is drawn. A file that is missing gives a clear picture and a line in the log.
- **NDI Picture**, **Spout Picture** and **Camera Picture** use the inputs 1 to 4 of Settings, Live inputs. **Video Clip** plays a video of the Library in a loop.
- **Text** draws a text with a clear background. Its settings have the text (up to 240 characters), the font (the fonts of the text clips, own ones from the fonts folder too), the size, the alignment and the colour. Two text nodes can have different settings.
- A graph can use up to 6 different pictures (files, live pictures, video and text together) and 2 LUTs. The same picture in several nodes counts once. All graphs of a show together keep at most 24 text and video pictures open; one that was not drawn for five seconds is closed. When more than 8 are open and the drawn ones need more than 256 MiB of video memory, texts, videos and live pictures close after half a second.

### Shader Code

**Shader Code** reads an ISF header at the start of its code: `/*{ "INPUTS": [ {"NAME": "amount", "TYPE": "float", "MIN": 0, "MAX": 2, "DEFAULT": 1} ] }*/`. Up to four float or bool inputs become the values Value 1 to Value 4 of the node, and the code uses them by name. TIME, RENDERSIZE, isf_FragNormCoord and IMG_NORM_PIXEL(inputImage, uv) work. Apply sets the values to the defaults of the header. The code runs in every kind of graph; `uTex` is the picture of the layer and exists only in effects, and the editor says so where the code uses it elsewhere.

## Canvas for the event graph and the geometry graph

The event automation window has a **List** and a **Canvas** view of the same graph, and the geometry graph editor in the Clip Creator has **Open the canvas**. Both use the same canvas, and it shares its tools with the effect editor: **Snap**, **Overview**, **Find**, putting a node into a wire (double click the wire, or drop a loose node on it), **Bypass** (Alt+B), search, comments, a box selection, copy, cut, paste, duplicate, **Arrange the nodes**, **Show everything** and the checks of the graph on the nodes (red for an error, yellow for a warning, the message as a tip).

- Bypass in the event graph passes the first input on. A bypassed Event never fires and a bypassed Action does nothing, so a rule can be switched off without deleting it. A bypass that would break the graph is refused with a message.
- Bypass in the geometry graph passes the first input on, for Subdivide, Transform, Noise, Twist, Merge, Instance, Material and Audio.
- The canvas changes nothing in the logic: arranging the nodes of a running event graph does not restart it, and moving a geometry node does not rebuild the mesh.
- Undo and redo in the event canvas have 64 steps; the geometry graph uses the undo of the Clip Creator. Groups are not available in these two graphs.

## Controls and macros

Every graph has 16 controls. In an effect they are its sliders in the rack, in a source and a transition the shader controls, in a mixer the values next to the Blend list. In the editor, under **Effect controls**, each control has a label and a default value; a control without a label is not shown. **Look and range** makes it a switch or a trigger button, gives it a unit, a range for the number that is shown and a group. A **Control** node reads one of them. **Make an input a slider** in the menu of a node adds the Control node and the label in one step.

A **Macro** node reads one of the 64 composition macros, so a graph can be driven by the macro sliders, by MIDI or OSC mapped to them and by modulation. The **LFO** node is computed in the shader from the beat clock: one cycle takes 0.25 to 64 beats, and it follows the sync source ([SYNC.md](SYNC.md)) without any work on the processor.

## Limits and honest notes

| Limit | Value |
| --- | --- |
| Nodes in a graph | 96 |
| Links in a graph | 256 |
| Reads of the incoming picture per pixel | 64 (Blur counts its samples, Edges counts 4) |
| Size of a graph file | 256 KiB |
| Node effects in the library | 64 |
| Controls | 16 |
| Length of a control label | 24 characters |
| Code of a Shader Code node | 8 KiB |
| Output nodes | exactly one |
| Different live values (macro, MIDI, OSC, program, clock, date) | 32 |
| Different pictures (files, live, video, text) | 6 |
| LUTs | 2 |
| Nodes with memory | 32 |
| Passes and delays together | 4 |
| Pictures that one pass can read at the same time | 16 |
| Groups in one file | 16 |
| Depth of groups inside groups | 4 |
| Inputs and outputs of a group | 8 on each side |
| Nodes and links after the groups are put in | 384 and 1,024 |
| Nodes in the groups of all collections, counted once for each Collection node | 4,096 |
| Comments in a graph | 32, 200 bytes each |
| Fragment on the clipboard | 256 KiB |

- A graph is checked as a whole before a shader is made: an empty graph, too many nodes, an unknown node, a second Output node, a missing Output, a connection to a missing port, an input with two links, a loop, a type that cannot be combined, a node that does not work in this kind of graph and every limit above are refused with a message on the node that causes it. The names of nodes, pins and options are English in every language; the other texts of the editor are translated.
- The shader is made in one pass for the whole graph unless it has pass or memory nodes, so there is one draw for the effect, as for a hand written effect. It is cached by a hash of the generated shader text. Moving nodes, the name of the effect, the order of the links in the file and nodes that do not lead to the Output change nothing in the text, so they cause no rebuild.
- If an edit makes the graph invalid, the last good shader keeps running, the effect shows a red mark in the browser and the rack, and the message is shown on the node. A half finished edit does not turn the picture black. An effect that never compiled is skipped and the picture passes through unchanged.
- Numbers typed into an input without a link are written into the shader text. Changing one rebuilds the shader (a few microseconds for the text, then the driver compiles it). For something that should move, use a Control, a Macro, an LFO or another live value, which are uniforms and cost nothing to change.
- **Previous Picture** needs a second picture buffer for this effect and costs video memory in proportion to the picture size; the status line shows that the previous frame is used.
- Deleting a graph file while the program runs leaves the effect in the library (marked "The effect file is gone") until the next start, because the library indices of the effects on layers must stay stable.
- The file has no checksum. A damaged file is refused with a message and changes nothing.
- Files are plain JSON. A file from someone else can contain shader code (the Shader Code node), which runs only on the graphics card and cannot reach files or the network; at worst it makes a slow or refused effect, within the limits above.

## How it works inside

- `src/core/node_catalogue.cpp` holds the nodes as text snippets. The words `{i0}`, `{o0}`, `{c0}` stand for inputs, outputs and options, `{s}` for a live value, `{pic}` and `{on}` for a picture and whether it is there, `{lut}` for a LUT, `{old}` and `{new}` for the memory of the node.
- `src/core/node_inputs.*` is the list of live values, pictures, LUTs and memory places of a graph (`NodeInputs`). Every kind of graph uses the same list, so a new live input works in all of them. The generated shader file carries the list as one line, `#pragma nyrexvj node {...}`, see [SHADERS.md](SHADERS.md).
- `NodeSignalSource` is the interface that gives the present value of a live input. `src/control/node_signals.*` implements it for MIDI and OSC, the engine answers macros, program values, clock and date itself.
- `src/render/engine_nodes.cpp` binds the list to a shader, `src/render/node_binding.*` loads the files in the background.
- `src/core/node_values.*` calculates the live numbers for the editor. Its results are compared with the graphics card in the shader self test, for every node.
- `src/render/engine_node_monitor.cpp` draws the monitor and reads single pixels back through three pixel buffers with fences, so nothing waits.

## The file format

A graph file is JSON in the `nodes` folder of the user data folder (see [INTERFACES.md](INTERFACES.md)): `.nyxfx` for an effect, `.nyxtr` for a transition, `.nyxsrc` for a source and `.nyxmix` for a mixer.

```
{
  "format": "nyrexvj-effect",
  "version": 1,
  "name": "Wavy Rainbow",
  "controls": [ { "label": "Amount", "value": 0.5 }, ... ],
  "nodes": [ { "id": 1, "type": "uv", "x": 0, "y": 0, "values": [ ... ] }, ... ],
  "links": [ { "from": 1, "fromPort": 0, "to": 2, "toPort": 0 }, ... ]
}
```

- `values` has one number for every input (in port order) followed by one for every option of the node. Missing numbers get the default, numbers outside the range are clamped.
- A file is written as `"version": 1`, as long as it has no group, no comment, no node label and no other mode than an effect. A file that has one of these is written as `"version": 2` with the extra keys below. A program older than 0.90.0 reads every version 1 file and refuses a version 2 file with a message that names the version.
- `"mode"` (`transition`, `source` or `mixer`, left out for an effect), `"comments": [ { "id": 1, "x": 0, "y": 0, "w": 240, "h": 120, "colour": 0, "text": "..." } ]` and a `"label"` on a node (the name shown on it).
- `"code"` on a node is the text of Shader Code and Text, the file of Image File and LUT, the clip of Video Clip, the address of OSC Address and the name of Program Value. `"font"` is the font of a Text node, `"bypass": true` a node that is passed through and `"color"` the colour of its title. All of them are left out when they are not used.
- A group node has `"type": "group"` and `"ref": "<name of the group>"`. The groups are in `"subgraphs": [ { "name": "...", "nodes": [...], "links": [...], "comments": [...] } ]`, at most 16, and a group may only refer to groups that come before it in the list. The Group Input and Group Output nodes are ordinary nodes with the types `sub_in_float`, `sub_in_vec2`, `sub_in_vec3`, `sub_in_vec4`, `sub_out_float` and so on. The nodes of a group node (its ports and values) are made again from the group when the file is read, so a hand edit of the ports has no effect.
- A file with a higher `version`, a wrong `format`, more than 96 nodes or 256 links, or more than 256 KiB is refused with a message that names the reason. A program that does not know a node type refuses the file and names the type.
- Names are cleaned for all file systems (also Windows device names) and may contain umlauts; the library name is `Node: ` and the name. Import (the Import button or dropping a file on the window) never overwrites: an existing name gets a number.
- Export writes the pictures and LUTs of the graph into a folder `<name> files` beside the file, and the file names the pictures from there. Import takes them from that folder: pictures go into `<name> files` in the nodes folder, a LUT goes into the LUT folder unless one with its name is there already. Files that are not pictures and files over 64 MiB stay behind, videos belong to the Library and stay behind too.
- A picture that is not at its place any more is also looked for in the nodes folder, under the last folder name of its path. So a data folder that was moved to another place or computer keeps the pictures in `<name> files`.

## In the library

Node effects appear after the built-in effects, with the name `Node: <name>`, in every place where effects can be chosen: the effect browser, the rack, presets, the Control page and MIDI. A preset that uses a node effect stores the name. If the file is missing on another computer the preset still loads, that slot stays empty and a warning names the effect ("Unknown effect"), so copy the file together with the preset. Export copies the file to any path. **About this effect** in the editor lists the picture and LUT files a graph needs and copies them next to it.

Command line: `--node-editor` opens the editor at start, and `--node-editor NAME` opens that effect in it. `--check-shaders` compiles every example and a small test graph for every catalogue node in every kind of graph it works in. `--shader-selftest` draws them and compares pictures and numbers; with the environment variable `NYREXVJ_SHADER_ONLY=nodes` it runs only the node part, and `NYREXVJ_NODE_PICTURES=FOLDER` keeps a picture of every example. `--bench-nodes N` is an internal benchmark, see [PERFORMANCE.md](PERFORMANCE.md).

## The catalogue

The table is written by the unit test of the nodes: `NYREXVJ_NODE_TABLE=table.md build/nvj_node_tests`. The test fails when a node is missing here. The columns are what the node does, the inputs, the options (values on the node itself) and the outputs.

### Input

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Picture | The picture of the layer, before this effect. Start here for an effect. | - | - | Colour |
| Previous Picture | The picture this effect made in the last frame. For trails and echoes. | - | - | Colour |
| UV | Where the pixel is, from 0 to 1 in both directions. Feed it into shapes and distortions. | - | - | UV |
| Centered UV | Where the pixel is, measured from the middle, with the right aspect ratio. | - | - | UV |
| Time | The running time in seconds. Makes things move. | - | - | Seconds |
| Beat | Counts the beats of the tempo. Use it to move things in time with the music. | - | - | Beats |
| Audio | How loud the bass, mids and highs are right now, plus the level and the kick. | - | - | Bass, Mid, High, Level, Kick |
| Spectrum | The loudness at one point of the audio spectrum, 0 is deep bass, 1 is the highest treble. | Position | - | Value |
| Waveform | The sound wave at one point, from -1 to 1. | Position | - | Value |
| Control | One of the effect controls that shows as a slider in the effect rack. | - | Control (1 to 16, whole numbers) | Value |
| Macro | One of the 64 macro knobs of the program. | - | Macro (1 to 64, whole numbers) | Value |
| LFO | A value that swings up and down in time with the beat. | - | Shape (Sine,Triangle,Saw,Square); Beats per cycle (0.25 to 64) | Value |
| Number | A fixed number you set yourself. | - | Value (-16 to 16) | Value |
| Colour | A fixed colour you pick yourself. | - | Red (0 to 1); Green (0 to 1); Blue (0 to 1) | Colour |
| Vector 2 | Two fixed numbers, for example a position or a direction. | - | X (-2 to 2); Y (-2 to 2) | Vector |
| Clock | The time of day on this computer. Day goes from 0 at midnight to 1 at the next midnight. | - | - | Hours, Minutes, Seconds, Day |
| Date | The date on this computer. | - | - | Year, Month, Day |

### Maths

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Add | A plus B. | A, B | - | Result |
| Subtract | A minus B. | A, B | - | Result |
| Multiply | A times B. Multiply by a number between 0 and 1 to make something darker or smaller. | A, B | - | Result |
| Divide | A divided by B, safe when B is zero. | A, B | - | Result |
| Minimum | The smaller of A and B. | A, B | - | Result |
| Maximum | The larger of A and B. | A, B | - | Result |
| Mix | Blends from A to B, Amount 0 gives A, 1 gives B. | A, B, Amount | - | Result |
| Clamp | Keeps a value between a lowest and a highest value. | Value, Lowest, Highest | - | Result |
| Absolute | Makes a negative value positive. | Value | - | Result |
| Negate | Turns the sign around, 2 becomes -2. | Value | - | Result |
| Fraction | Keeps only the part after the decimal point, so a value repeats from 0 to 1. | Value | - | Result |
| Floor | Rounds down to a whole number. Good for steps and blocks. | Value | - | Result |
| Sine | A smooth wave from -1 to 1. Feed it Time for a pulse. | Radians | - | Result |
| Cosine | Like Sine, a quarter of a wave later. | Radians | - | Result |
| Power | A to the power of B. Makes curves steeper or softer. | Base, Exponent | - | Result |
| Smooth Step | Goes softly from 0 to 1 between two edges. For soft shapes and fades. | From, To, Value | - | Result |
| Step | 0 below the edge, 1 above it. A hard cut. | Edge, Value | - | Result |
| Length | How far a vector is from zero. With Centered UV it gives the distance to the middle. | Value | - | Length |
| Map Range | Takes a value from one range to another, for example 0..1 to -1..1. | Value, From low, From high, To low, To high | - | Result |
| Modulo | The rest of a division. Makes values repeat. | Value, Divisor | - | Result |
| Sign | -1 for negative values, 1 for positive ones, 0 for zero. | Value | - | Result |
| Square Root | The square root. | Value | - | Result |
| Round | Rounds to the nearest whole number. | Value | - | Result |
| Ceiling | Rounds up to a whole number. | Value | - | Result |
| Tangent | The tangent, shoots off at the edges. | Value | - | Result |
| Exponent | Grows faster and faster. | Value | - | Result |
| Logarithm | Grows slower and slower. | Value | - | Result |
| Ping Pong | Goes up from 0 to 1 and down again while the value rises by 2. | Value | - | Result |
| Angle | The angle of a vector in turns, from -0.5 to 0.5. With Centered UV it goes around the middle. | Y, X | - | Turns |
| Compare | 1 if the comparison is true, otherwise 0. | A, B | Test (A greater than B,A less than B,A about B) | Result |
| Switch | Picks A or B depending on a condition. | A, B, Choose B | - | Result |
| Random | A random value that stays the same for each position. | UV, Seed | - | Value |
| Quantize | Rounds the value to a number of steps, for stepped movement. | Value, Steps | - | Result |
| Factorial | Multiplies all whole numbers from 1 up to the value: 4 gives 24. Values are rounded and capped at 20. | Value | - | Result |
| Replace Broken Values | Replaces broken numbers (not a number or endless) with a value of your choice. | Value, With | - | Result |

### Vector

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Make Vector 2 | Builds a vector out of an X and a Y. | X, Y | - | Vector |
| Make Colour | Builds a colour out of red, green and blue. | Red, Green, Blue | - | Colour |
| Add Alpha | Adds transparency to a colour. | Colour, Alpha | - | Colour |
| Split Colour | Takes a colour apart into red, green, blue and alpha. | Colour | - | Red, Green, Blue, Alpha |
| Split Vector 2 | Takes a vector apart into X and Y. | Vector | - | X, Y |
| Distance | How far apart two positions are. | A, B | - | Distance |
| Normalize | The direction of a vector with the length 1. | Vector | - | Direction |
| Dot Product | How much two directions point the same way. | A, B | - | Dot |

### Utility

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Shader Code | Your own GLSL code. It gets uv, colour, a and b and returns a vec4. uTex is the picture, uTime the time in seconds. Double click the node to edit the code. | UV, Colour, A, B | Value 1 (0 to 1); Value 2 (0 to 1); Value 3 (0 to 1); Value 4 (0 to 1) | Colour |

### Colour

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Hue Shift | Turns the colours around the colour wheel. | Colour, Amount | - | Colour |
| Saturation | More or less colour, 0 is grey. | Colour, Amount | - | Colour |
| Brightness Contrast | Changes brightness and contrast. | Colour, Brightness, Contrast | - | Colour |
| Invert | Turns the colours into their opposites, like a negative. | Colour, Amount | - | Colour |
| Luminance | How bright a colour is, as one number. | Colour | - | Luminance |
| Rainbow Palette | Turns a number into a rainbow colour. | Position | - | Colour |
| Blend | Puts one picture over another with a blend mode, like the layers do. | Base, Top, Amount | Mode (Mix,Add,Multiply,Screen,Difference) | Colour |
| Posterize | Fewer colour steps, a poster look. | Colour, Levels | - | Colour |
| Threshold | Black or white, nothing in between. | Colour, Level, Softness | - | Mask |
| Gamma | Brightens or darkens the middle tones. | Colour, Gamma | - | Colour |
| Tint | Colours the picture with one colour. | Colour, Tint, Amount | - | Colour |
| Colour Ramp | Maps dark to bright onto a row of colours. | Position, First, Middle, Last, Middle at | - | Colour |
| Hue Saturation Value | Changes hue, saturation and brightness together. | Hue, Saturation, Value | - | Colour |
| LUT | Grades the colour with a LUT file from the LUT folder. Choose the LUT in the node's panel. | Colour, Amount | - | Colour |
| Colour Harmony | Colours that go well with a colour: the opposite colour and two neighbours on the colour wheel. | Colour | Spread (0 to 0.5) | Complement, Left, Right |

### Distort

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Rotate | Turns the picture around the middle. | UV, Angle | - | UV |
| Zoom | Makes the picture bigger or smaller. | UV, Amount | - | UV |
| Move | Shifts the picture sideways or up and down. | UV, X, Y | - | UV |
| Mirror | Mirrors one half of the picture onto the other. | UV | Mirror left to right (0 to 1, whole numbers); Mirror top to bottom (0 to 1, whole numbers) | UV |
| Kaleidoscope | Repeats a slice of the picture around the middle, like a kaleidoscope. | UV, Segments, Rotation | - | UV |
| Swirl | Twists the picture around the middle. | UV, Amount, Radius | - | UV |
| Wave | Makes the picture wavy. | UV, Amount, Frequency, Speed | - | UV |
| Pixelate | Big pixels. | UV, Cells | - | UV |
| Polar | Wraps the picture around the middle, straight lines become circles. | UV | - | UV |
| Tile | Repeats the picture in a grid. | UV, Count | - | UV |
| Lens | Bulges or pinches the picture like a lens. | UV, Strength | - | UV |
| Sample Picture | Reads the picture at another position. Connect a changed UV to distort it. | UV | Edges (Clamp,Repeat,Mirror) | Colour |
| Shear | Slants the picture. | UV, X, Y | - | UV |
| Ripple | Rings of waves running outward, like a stone in water. | UV, Amount, Frequency, Speed | - | UV |
| Displace | Pushes pixels by the brightness of another picture. | UV, Value, Direction, Amount | - | UV |
| Scroll | Moves the picture continuously. | UV, Speed X, Speed Y | - | UV |
| Flip | Flips the picture horizontally or vertically. | UV | Flip left to right (0 to 1, whole numbers); Flip top to bottom (0 to 1, whole numbers) | UV |

### Noise

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Noise | Smooth random clouds. | UV, Scale, Speed | - | Value |
| Fractal Noise | Noise in several layers, for clouds, smoke and terrain. | UV, Scale, Speed | Octaves (1 to 5, whole numbers) | Value |
| Cells | Cell pattern like stone, scales or bubbles. | UV, Scale, Speed | - | Distance |
| Static | TV snow that changes every frame. | UV, Speed | - | Value |
| Ridged Noise | Noise with sharp ridges, like mountains or lightning. | UV, Scale, Speed | Octaves (1 to 5, whole numbers) | Value |

### Shape

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Circle | A circle, white inside and black outside. | Position, Radius, Softness | - | Mask |
| Box | A rectangle. | Position, Width, Height, Softness | - | Mask |
| Rings | Rings around the middle. | Position, Frequency, Speed | - | Value |
| Gradient | A soft change from black to white across the picture. | UV, Angle | - | Value |
| Polygon | A shape with a number of straight sides. | Position, Sides, Radius, Softness | - | Mask |
| Star | A star with a number of points. | Position, Points, Radius, Inner, Softness | - | Mask |
| Ring | A single ring. | Position, Radius, Thickness, Softness | - | Mask |
| Line | A straight line through the middle with an angle and a width. | Position, Angle, Width, Softness | - | Mask |
| Checker | A chessboard pattern. | UV, Cells | - | Value |
| Stripes | Stripes. | UV, Frequency, Angle, Speed | - | Value |
| Path | A line through up to six points, open or closed. Gives the distance to the line, whether you are inside it and where along it. Trim cuts a piece out of the line. Move inputs shift single points. | UV, Trim From, Trim To, Move 1, Move 2, Move 3, Move 4, Move 5, Move 6 | Points (2 to 6, whole numbers); Closed (Open,Closed); X 1 (-2 to 2); Y 1 (-2 to 2); X 2 (-2 to 2); Y 2 (-2 to 2); X 3 (-2 to 2); Y 3 (-2 to 2); X 4 (-2 to 2); Y 4 (-2 to 2); X 5 (-2 to 2); Y 5 (-2 to 2); X 6 (-2 to 2); Y 6 (-2 to 2) | Distance, Inside, Along |
| Stroke | Draws a line from a distance, for example from Path. Width makes it thicker, Offset draws it beside the path. | Distance, Width, Softness, Offset | - | Mask |
| Heart | A heart shape. | Position, Size, Softness | - | Mask |
| Moon | A crescent moon shape. | Position, Radius, Shift, Softness | - | Mask |
| Parallelogram | A slanted box. | Position, Width, Height, Slant, Softness | - | Mask |
| Vesica | The almond shape where two circles overlap. | Position, Radius, Overlap, Softness | - | Mask |

### Filter

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Blur | Makes the picture soft. | UV, Radius | Samples (2 to 16, whole numbers) | Colour |
| Edges | Finds the edges in the picture. | UV, Strength | - | Value |
| Sharpen | Makes details crisper. | UV, Amount | - | Colour |
| Colour Split | Splits red, green and blue apart, a glitch look. | UV, Amount, Angle | - | Colour |
| Glow | Bright parts shine into their surroundings. | UV, Radius, Strength, Threshold | - | Colour |

### Transition

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| From Picture | The picture you leave. | UV | - | Colour |
| To Picture | The picture you go to. | UV | - | Colour |
| Progress | How far the transition is, from 0 to 1. | - | - | Progress |

### Group

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Group Input (Number) | A number that comes into this group from outside. | - | Default (-16 to 16) | Value |
| Group Input (Vector 2) | A vector that comes into this group from outside. | - | - | Value |
| Group Input (Colour) | A colour that comes into this group from outside. | - | - | Value |
| Group Input (Colour with alpha) | A colour with alpha that comes into this group from outside. | - | - | Value |
| Group Output (Number) | A number this group gives back. | Value | - | - |
| Group Output (Vector 2) | A vector this group gives back. | Value | - | - |
| Group Output (Colour) | A colour this group gives back. | Value | - | - |
| Group Output (Colour with alpha) | A colour with alpha this group gives back. | Value | - | - |

### Spectrum

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Spectrum Range | The average and the highest level of the spectrum between From and To, 0 is the lowest and 1 the highest frequency. | From, To | - | Level, Peak |
| Read Spectrum Bin | The level of one of 64 bands of the spectrum, 1 is the lowest. | - | Bin (1 to 64, whole numbers) | Value |
| Spectral Centroid | Where the weight of the sound is, from 0 (dark, bass heavy) to 1 (bright). | - | - | Centroid |
| Spectral Flatness | How noisy the sound is: near 1 for noise and claps, near 0 for clear tones. | - | - | Flatness |
| Spectral Flux | How fast the spectrum changes right now. Jumps up on hits and new sounds. | - | - | Flux |

### Vision

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Person | The person mask of the camera that is set in Settings, Video. 1 where a person is. | UV | - | Mask, Ready |
| Depth | The depth estimate of the picture, 0 far and 1 near. Needs depth turned on in Settings. | UV | - | Depth, Ready |

### Pictures

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Image File | A picture file. Choose the file in the node's panel, or take a snapshot of the output there. | UV | - | Colour, Ready |
| NDI Picture | The picture of NDI input 1 to 4. Choose the source in the Clip panel of an NDI input clip. | UV | Input (1 to 4, whole numbers) | Colour, Live |
| Spout Picture | The picture of Spout input 1 to 4. Choose the sender in the Clip panel of a Spout input clip. | UV | Input (1 to 4, whole numbers) | Colour, Live |
| Camera Picture | The picture of camera 1 to 4. Choose the camera in the Clip panel of a camera clip. | UV | Camera (1 to 4, whole numbers) | Colour, Live |
| Video Clip | A video clip from the library, playing in a loop. Choose the clip in the node's panel. | UV | - | Colour, Ready |
| Text | Text as a picture with a clear background. Text, font, size, colour and alignment are in the node's panel. | UV | Size (0.02 to 0.9); Align (Left,Middle,Right); Red (0 to 1); Green (0 to 1); Blue (0 to 1) | Colour, Ready |

### MIDI and OSC

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| MIDI Controller | The last value of a MIDI controller (CC 0 to 127), from 0 to 1. Channel picks one MIDI channel or all of them. | - | Controller (0 to 127, whole numbers); Channel (All,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16) | Value |
| MIDI Note | One key or pad. Held is 1 while it is pressed, Velocity is how hard, Seconds counts from the last press and Presses counts them. | - | Note (0 to 127, whole numbers); Channel (All,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16) | Held, Velocity, Seconds, Presses |
| MIDI Keyboard | The last key that was pressed: its number from 0 to 127, how hard, whether a key is still held and the seconds since then. | - | Channel (All,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16) | Note, Velocity, Held, Seconds |
| MIDI Pitch Bend | The pitch bend wheel, from -1 to 1 with 0 in the middle. | - | Channel (All,1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16) | Bend |
| OSC Value | A number sent over OSC to /nyrex/node/1 to /nyrex/node/16, from 0 to 1. | - | Slot (1 to 16, whole numbers) | Value |
| OSC Address | A number sent over OSC to an address of your choice. Lowest and Highest are turned into 0 to 1, Raw gives the number itself, Live is 1 once something has arrived. | - | Argument (1 to 16, whole numbers); Lowest (-100000 to 100000); Highest (-100000 to 100000) | Value, Raw, Live |
| Program Value | A value the program knows already: an LFO, the timecode, the person tracking, the sound of a group and more. Choose it in the node's panel. | - | - | Value |

### Memory

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Smooth | Follows a value softly. Rise and Fall are the seconds it takes on the way up and on the way down. | Value, Rise, Fall | Start (Keep running,Reset on clip start) | Value |
| Envelope Follower | Follows how strong a signal is: fast up with Attack, slowly down with Release. Hold keeps the peak for a while. | Value, Attack, Release, Hold | Start (Keep running,Reset on clip start) | Level |
| Sample and Hold | Takes the value when Take goes from 0 to 1 and keeps it until the next time. | Value, Take | Start (Keep running,Reset on clip start) | Value |
| Counter | Counts every time Count goes from 0 to 1. After the number of Steps it starts again at 0, with 0 steps it counts on. | Count, Back to 0 | Steps (0 to 256, whole numbers); Start (Keep running,Reset on clip start) | Count, Share |
| Trigger | Gives 1 for one frame when a value crosses the level. Margin keeps it calm when the value trembles, Pause is the shortest time between two. | Value, Level | Fires (Going up,Going down,Both); Margin (0 to 1); Pause (0 to 4); Start (Keep running,Reset on clip start) | Pulse, Above, Seconds |

### Logic

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Gate | Lets the value through while Open is on, otherwise gives 0. | Value, Open | - | Result |
| Beat Trigger | 1 for a short time at the start of every beat or every few beats. | Length | Every beats (1 to 64, whole numbers) | Trigger |
| Beat Counter | Counts the beats from 0 up and starts again, and gives the share from 0 to 1. | - | Every beats (1 to 64, whole numbers); Count to (2 to 64, whole numbers) | Count, Share |
| Beat Toggle | Switches between 0 and 1 every few beats. | - | Every beats (1 to 64, whole numbers) | State |
| And | 1 if both inputs are on. | A, B | - | Result |
| Or | 1 if one of the inputs is on. | A, B | - | Result |
| Not | Turns on into off and off into on. | Value | - | Result |

### Passes

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Pass | Renders what arrives into a buffer of its own and gives it on. Read Pass can then read it at other places, for blurs and feedback in the middle of a graph. | Colour | Buffer (A,B,C,D); Size (0.25 to 1) | Colour |
| Read Pass | Reads a buffer that a Pass node writes. Reading the pass you are in gives the picture of the last frame. | UV | Buffer (A,B,C,D) | Colour |
| Delay Value | Gives the value of some frames ago. Uses one buffer. | Value | Buffer (A,B,C,D); Frames (1 to 120, whole numbers) | Value |

### Collection

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Copy Number | Inside a collection: the number of this copy, how many copies there are and the share from 0 to 1. | - | - | Index, Count, Share |
| Collection | Runs a group many times and puts the copies together. The number of copies can change every frame. | Copies | Combine (Add,Lightest,Over,Average) | Colour |

### Mixer

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Layer Picture | In a mixer: the picture of the layer that is mixed in. | UV | - | Colour |
| Picture Below | In a mixer: the picture of the layers below. | UV | - | Colour |
| Layer Opacity | In a mixer: the opacity of the layer. | - | - | Opacity |

### Output

| Node | What it does | Inputs | Options | Outputs |
| --- | --- | --- | --- | --- |
| Output | What arrives here is what you see. Every graph needs exactly one Output. | Colour | - | - |

## What was not tested

- No real graphics card was used: the shader compiler and the picture come from Mesa llvmpipe (a software rasteriser). A driver that is stricter or has other precision limits could refuse a graph or show small differences.
- MIDI and OSC were fed to the program by the self test and through the loopback, not by a real controller. NDI, Spout, camera, person mask and depth were compiled and run without a real sender or camera, so they gave a clear picture.
- Windows was built (MSVC in CI) but the editor was not run there.
- The editor was operated by a scripted mouse and keyboard under a virtual display, not by a person with a tablet or a touch screen. The feel of dragging was not judged.
- The examples were looked at as pictures of the software renderer, not on a real show, and not next to VRChat. The cost of the node effects next to VRChat was not measured.
