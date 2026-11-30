# ADR 0084: Node workflow with groups, comments, transition graphs and one canvas for effect, event and geometry graphs

- **Status:** Accepted for groups (subgraphs) with typed ports that are flattened before the existing effect compiler, comments, a search in the add menu, an automatic layout, copy, cut, paste and duplicate through the system clipboard, a canvas view for the event graph and the geometry graph on one shared drawing function, transition graphs that become a normal transition shader file, graph checks that name the node, and a file version that is raised only when a file uses a new feature. No second engine, no new dependency, no change to the render path.
- **Date:** 2026-11-30
- **Owners:** Maintainers (pending assignment)
- **Related:** [NODES.md](NODES.md), [TIMELINE.md](TIMELINE.md), [SCENE3D.md](SCENE3D.md), [INTERFACES.md](INTERFACES.md), [TESTING.md](TESTING.md), [ADR 0017](0017-node-effect-editor.md) (the effect editor this builds on), [ADR 0065](0065-procedural-geometry-graph-for-3d-scenes.md) (geometry graph), [ADR 0066](0066-event-graph-visual-scripting-on-control-targets.md) (event graph), [ADR 0083](0083-dmx-input-fixture-types-point-editing-and-slice-layouts.md) (state at the start of this work)
- **Issue:** [#200](https://github.com/MarlonXDev/NyrexVJ/issues/200)

## Context
- State at main `abdf4e1` (0.89.0), as an inventory:
  - **VORHANDEN:** the node effect editor with its own canvas (pan, zoom, search in the add menu, undo and redo, duplicate, an Arrange button, value editing, saving 0.35 s after a change) that turns a graph into one `vec4 effect(vec2 uv, vec4 p)` shader through `compileGraph` (`src/core/node_graph.*`, `node_compile.*`, `src/app/ui_nodes.cpp`, ADR 0017); the `.nyxfx` file with a version and tolerant reading (`node_files.*`); the event graph as a list of node cards (`src/control/event_graph.*`, `src/app/ui_events.cpp`, ADR 0066) and the geometry graph as a list in the scene creator (`src/scene3d/geometry_graph.*`, `src/app/ui_creator.cpp`, ADR 0065); custom transitions as shader files with `#pragma nyrexvj transition` in the shader folder, scanned by `refreshCustomTransitions` and drawn by the existing transition renderer (`src/render/transition_library.*`); a shader self test that renders custom transitions on a real context (`src/app/shader_selftest.cpp`).
  - **TEILWEISE:** the effect editor had no comments, no groups, no copy and paste between graphs, no layout that keeps what you placed, and the checks of the event and geometry graph were messages of the compiler without a place in the picture. A transition could only be written by hand as GLSL.
  - **NICHT GEFUNDEN:** a canvas for the event graph and the geometry graph, a group or subgraph of any kind, a clipboard format for graph parts, a comment box, a node graph that makes a transition, and a package that carries a group with the effect.
  - **NICHT VERIFIZIERT:** a real graphics card, Windows at run time, and a mouse in the new canvases.
- The prompt asks for common canvas parts for the effect, event and geometry graphs, subgraphs, typed ports, exposed parameters, comments, search, copy and paste, undo, safe graph checks, node transitions on the existing transition renderer, and its own native packages instead of an alleged binary compatibility with another program. It asks for no second engine, for everything optional and bounded, for old projects to keep working, and for a test of a graph round trip, loops and type errors, undo, large graphs, a shader error with a fallback, and the cost in the preview and the render budget.
- Reading of the prompt: "exposed parameters" are the four controls an effect already has and, new, the inputs of a group (a default value on the group's input node that shows as a value on the group node). Typed ports are the four types of the effect editor (Number, Vector 2, Colour, Colour with alpha). "Own native packages" is the `.nyxfx` and `.nyxtr` file that carries its groups inside.

### Function matrix (before and after)

| Function | Before (0.89.0) | After (0.90.0) | Code |
| --- | --- | --- | --- |
| Group a selection of nodes | none | `Group the selection` (Ctrl+G) makes a body from the picked nodes and one group node, the ports are typed from the links that cross the border | `groupSelection` in `src/core/node_graph.cpp`, `src/app/ui_nodes.cpp` |
| Use a group again | none | a list of the groups of the effect, a group node can be added any number of times, a changed group updates its nodes | `addGroupNode`, `refreshAllGroupNodes`, `makeGroupNode` |
| Open a group | none | double click a group node, the editor shows its body, Back leaves it | `enterGroup`, `leaveGroup` in `src/app/ui_nodes.cpp` |
| Exposed parameters | four effect controls | plus a default value on every number input of a group, shown as a value on the group node | `sub_in_float` and the group node values |
| Groups in the shader | none | flattened into the graph before `compileGraph`, one shader as before | `flattenGraph` |
| Comments | none | boxes with text, 6 colours, resizable, in the effect, event and geometry graph, saved in the file | `src/core/graph_workspace.*`, `graph_workspace_json.hpp` |
| Search | add menu search of the effect editor | one fuzzy search (`searchRank`) in the add menu of every canvas | `searchRank` |
| Layout | Arrange button of the effect editor | one layered layout (`layoutLayers`) for all three graphs, applied to the unplaced nodes or to all | `layoutLayers`, `eventAutoLayout`, `geoAutoLayout` |
| Copy, cut, paste, duplicate | duplicate in the effect editor | through the system clipboard as JSON text, between graphs and between programs, with the groups it needs, refused for another kind of graph | `src/core/graph_clipboard.*` |
| Undo and redo | effect editor | the same for the event canvas (`History<T>`, 64 steps), the geometry graph keeps the undo of the scene creator | `History<T>` |
| Event graph canvas | list of cards | `List` and `Canvas` views of the same graph, the canvas changes nothing in the logic | `drawEventCanvas`, `src/app/graph_canvas.*` |
| Geometry graph canvas | list | a canvas window opened from the graph editor | `geoCanvasWindow` in `src/app/ui_creator.cpp` |
| Graph checks | messages of the compiler | the same messages plus warnings, attached to the node that causes them, for all three graphs | `GraphIssue`, `eventGraphIssues`, `geometryGraphIssues` |
| Transition graphs | none | `New transition` makes a graph with From Picture, To Picture and Progress nodes, saved as a `.nyxtr` file and as a generated transition shader | `newTransitionGraph`, `src/core/node_transition.*` |

## Decision
1. **One engine.** A group never reaches the shader as a function or a second pass. `flattenGraph` copies the body into the root graph with new node ids for every instance, replaces the group's input and output nodes by the links of the instance, and the result goes through the existing `compileGraph`. The shader of a graph with groups is the shader of the same graph written without them, and the shader cache keys on the text as before.
2. **Groups are snapshots inside the file.** The bodies are stored in `subgraphs` of the document. A group node refers to one by name (`"type": "group"`, `"ref"`). Every `.nyxfx` and `.nyxtr` file is therefore self contained and can be copied to another computer without a library of groups next to it. A group that is pasted into another effect brings its body. There is no shared library of groups and no live link between two effects.
3. **Bounded.** 16 groups per file, a nesting depth of 4, 8 ports per side of a group, 384 nodes and 1,024 links after flattening, 96 nodes and 256 links in the root graph as before. A body refers only to groups that come before it in the list, so a loop of groups cannot be written. The checks run when a file is read, when a group is made and when a graph is compiled.
4. **Typed ports from the links.** A port of a group has the type of the link that crosses the border (Number, Vector 2, Colour, Colour with alpha). The group input and output nodes exist once per type. A node that works for several types keeps its widest type inside the group. A connection of the wrong kind or one that would make a loop is refused when you drop it, and the status line says why in one sentence.
5. **No compile inside a group.** The body of a group is compiled as part of the whole effect. Inside a group the editor shows a hint and checks the whole effect when you go back, because a body alone has no Output node and no picture.
6. **Undo stays on one level.** The history of the editor is cleared when the level changes, so Ctrl+Z never reaches across a group border and never restores a body that another level changed.
7. **File version only when needed.** `kGraphVersion` is 2. A file is written as version 1, byte for byte as before, as long as it has no group, no comment, no node label and no transition mode. A program older than 0.90.0 reads every version 1 file and refuses a version 2 file with the message that names the version, like any file with a version it does not know. Comments of the event and geometry graph are an optional key `comments` that older programs ignore without changing the version, because both files are read tolerantly.
8. **Clipboard.** The clipboard holds JSON with `"format": "nyrexvj-graph-fragment"`, a version, the kind (effect, event or geometry) and the picked nodes with the links between them. Text of another kind, of a newer version, over 256 KiB or damaged is refused with a message and changes nothing. A paste applies every limit again, drops what does not fit and says how many parts were skipped. Ids are renewed, so a paste never overwrites a node.
9. **The canvas is one function.** `drawGraphCanvas` draws nodes, pins, links, comments, a box selection, drag, a context menu with search, and a status for any list of nodes that a caller describes in a plain model (title, inputs, output, accent colour, severity, note). The event graph and the geometry graph describe themselves in that model, the editor of the effect graph keeps its own drawing function with its value boxes. Editing goes back through the existing functions of each graph, so the checks, the limits and the runner see the same changes as before.
10. **A layout edit is not a logic edit.** Moving a node or a comment writes the new place without a restart of the event runner (`eventGraphLogicEqual`, `EventRunner::applyLayout`) and without a new key for the geometry cache (the hash is made with `layout = false`). A running event graph keeps its state while you arrange it.
11. **Transition graphs use the existing renderer.** A graph of the mode Transition has nodes `From Picture`, `To Picture` and `Progress`, which exist only in this mode (the field `scope` of a node spec: any, effect only, transition only). `compileTransitionGraph` flattens and compiles it and wraps the result in the shader text that a hand written transition uses (`#pragma nyrexvj transition`, `colFrom`, `colTo`, `uProgress`). The file is written to the shader folder, `refreshCustomTransitions` finds it like any other transition, and the transition renderer, its fallback to a plain mix when a shader fails, and the preview are unchanged. The file starts with a marker line (`// nyrexvj node transition: <name>`), a file that has the same name and no marker is never overwritten, and removing the graph removes only a file with the marker.
12. **Graph checks name the node.** Every check gives a message and the id of the node. The canvas marks the node red or yellow and shows the message as a tooltip. The messages of the groups, the clipboard and the files are plain English texts that end in a colon and a value where they carry one, so the existing prefix translation of `trMessage` handles them in all seven languages.
13. **No claim of binary compatibility.** The prompt names another program's graph files. No file of another program was available, no specification is licensed for reuse, and a binary format that is guessed would load wrong graphs silently. NyrexVJ writes its own plain JSON files. A converter is possible later from a documented export, not from the binary file.
14. **Not built here.** Groups in the event graph and the geometry graph, a shared library of groups across effects, a live link between a group instance and its definition, a node that runs a group more than once per pixel, a debugger that shows the value on a link, a minimap, and a node graph for anything that is not an effect, an event, a geometry or a transition.

## Alternatives considered
- **Groups as GLSL functions.** A function call needs the types of its inputs fixed at the definition, hides the dependency on the incoming picture, and makes the texture read count and the use of the previous frame a property that the compiler would have to track across calls. Flattening reuses the compiler and its counters as they are.
- **A shared library of groups.** An effect would not load on a computer that lacks the library, and a change of a group would change every effect that uses it, with no undo in those effects. Snapshots can be copied by copying one file. The cost is that two effects can hold two versions of a group, which is what copying an effect already does.
- **A second canvas for every graph.** The three graphs would drift apart in their keys and their feel. One drawing function with a plain model is a smaller amount of code to test, and the effect editor keeps its own because its nodes carry value boxes and choice lists that the other two do not have.
- **Transitions as a second render path.** A node transition would have needed its own pass in the engine and its own fallback. The generated shader file reuses the loader, the checks and the fallback of the transition renderer, and a user can open it and read it.
- **Compile a group on its own.** A body without an Output node cannot be a picture. A test render of a group would need a made up input and would say little about the whole effect.
- **A binary compatible loader for the other program's files.** See Decision 13.

## Measured
All values come from a shared machine with two processor cores, software OpenGL (Mesa llvmpipe) and no graphics card.
- **Unit tests.** `ctest` runs 95 tests and all pass (about 70 s). `nvj_graph_workspace_tests` 572 checks, `nvj_node_tests` 2546 checks, `nvj_compat_tests` 205 checks (every frozen file of earlier versions loads unchanged), all with a stack of 1 MB (`ulimit -s 1024`).
- **Cost of the new functions** (`nvj_graph_workspace_tests --bench`, median of 30 runs, one core):

  | Case | Time | Size |
  |---|---|---|
  | Compile an effect with 96 nodes | 0.20 ms | 3,977 bytes of GLSL |
  | Compile an effect with 16 groups of 20 nodes (324 nodes after flattening) | 1.16 ms | 14,342 bytes of GLSL |
  | Flatten that effect | 0.39 ms | |
  | Write and read that effect as JSON | 0.31 ms | 11,172 bytes |
  | Compile the default transition graph | 0.006 ms | 936 bytes of shader text |
  | Copy 96 nodes to the clipboard | 0.60 ms | 9,975 bytes |
  | Paste 96 nodes | 0.67 ms | |
  | Place 384 nodes in layers | 0.14 ms | |
  | Search 400 node names | 0.023 ms | |
  | Place and check an event graph of 64 nodes | 0.008 ms and 0.006 ms | |

  A graph with the most groups the limits allow compiles in about one millisecond, so no check or compile of the new parts is a cost on the render thread.
- **Real renderer** (`NyrexVJ --shader-selftest`, Mesa llvmpipe): 276 checks, 0 failed. A transition graph with a single mix node renders (127,0,128) at half progress between a red and a blue deck and ends on (0,0,255). The same transition with the mix node inside a group gives the same values. A transition graph with an open Output gives no shader and the message that names both missing connections. Built-in transitions and hand written ones run as before. `--check-shaders`: all shaders compile, the node catalogue compiled 140 graphs with 0 failures.
- **Generated code against hand written code** (`NyrexVJ --bench-nodes 5`, software OpenGL): Wavy Rainbow graph 26.26 ms against 25.78 ms by hand, Mirror Swirl 18.25 against 17.72, Kick Pulse 13.89 against 14.44, Trails 16.68 against 15.56. The compiler is unchanged for effects that use no group, so these are the same numbers as before within the noise of a shared machine.
- **Interface test** (`--interface-uitest`): 264 checks, 0 failed, 4,001 frames. The node editor draws a graph with a group and a comment inside the main window, the transition graph appears in the transition list and is usable, and after removing it the file is gone and the transition is marked gone. The event canvas draws every node kind, placing the nodes keeps the running graph valid and in its state, and the geometry graph canvas opens inside the window and leaves the graph as it was.
- **Frame time with a canvas of 64 nodes** (event graph at the limit, 90 frames each, software OpenGL with the whole window at a full 1280 x 720 picture, so the frames are long): open p50 224.6 ms, p95 271.8 ms, p99 280.0 ms; closed p50 212.8 ms, p95 252.8 ms, p99 286.2 ms. The open canvas costs about 12 ms at the median and about 19 ms at p95 on this machine, and p99 lies inside the noise. The test fails if the open canvas exceeds 1.5 times the closed time plus 15 ms (p50) or plus 30 ms (p95).
- **Texts.** `check_i18n.py`: all 4,479 keys are covered in the seven tables (96 new texts).
- **Manual and release.** `build_manual_site.py --check`: 88 pages, 38 chapters, 54 pictures, no change after a rebuild. `check_release.py`: release consistency ok, version 0.90.0.

## Not tested
- A real graphics card: the generated shaders were compiled and rendered by Mesa llvmpipe only. A stricter driver could refuse a graph that llvmpipe accepts.
- Windows at run time. The Windows build compiles all new code and runs the unit tests, and the stack of 1 MB was checked with `ulimit -s 1024`.
- A person with a mouse, a tablet or a touch screen in the canvases. The interface test sets up graphs and checks what the windows draw and what stays unchanged, but it does not click or drag in the new canvases. Dragging, box selection, the context menu and the keys in the new canvases were only exercised through the model functions and the unit tests (`M-NWF-1`).
- The feel and the speed of the canvases with a graph at the limit on a real display, and the cost of a transition graph next to VRChat.
- GPU time and video memory. There was no graphics card, so only the cost on the processor and the frame time on software OpenGL are measured. A generated transition is one more shader program and no new texture or buffer, so no extra video memory is expected, but this was not measured.
- A group that is edited by two sessions at once (collaboration does not carry node graphs).

## Consequences
- A project, an effect, an event graph and a scene that never use the new parts are written as before, byte for byte. `nvj_compat_tests` (every frozen file of earlier versions loads unchanged) passes.
- An effect that uses a group or a comment is a version 2 file that a program older than 0.90.0 refuses with the version in the message. An event graph or geometry graph with comments is read by an older program without the comments.
- A transition graph adds one shader file with a marker line to the shader folder. Deleting the graph deletes that file. Editing the file by hand turns it into a file the program no longer overwrites.
- The list of the node catalogue has two new groups of entries: Transition (three nodes, only in transition graphs) and Group (eight input and output nodes, only inside a group).
- Messages that carry a number or a text now end in a colon and the value so that they translate. The text of a few existing messages about limits changed from "more than N" to "Too many ...: N".

## Open questions
1. **Wire binary compatibility.** Should a converter be written when a documented export of that program's graphs exists? Which files and which license?
2. **Groups for the event and geometry graph.** Should these graphs get groups with the same file layout?
3. **A shared library of groups.** Should there be one, with the cost of effects that depend on it?
4. **Live link to the definition.** Should a group instance follow later changes of its group in another effect?
5. **Undo across group levels.** Should the history survive a change of level?
6. **A canvas click path in the interface test.** The interface test cannot click in the new canvases today. Should it get a pointer driver that the existing zoom tests could use too?
7. **A debugger for values.** A value on every link of a running graph would need a readback from the shader.
8. **Real hardware.** The behaviour on a real graphics card, on Windows and with a person at a mouse is open (`M-NWF-1`).
