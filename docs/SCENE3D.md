# Native 3D scene player (prototype)

This is the 3D scene player that [ADR 0001](adr/0001-native-3d-runtime.md) asked for. It plays 3D scenes as ordinary clips inside the existing layer and effect pipeline. Since v0.9.0 the scenes can also come from the Clip Creator and from `.nyxclip` files ([ADR 0004](adr/0004-scene-document-and-clip-pack.md), [ADR 0005](adr/0005-pbr-shading.md), [ADR 0006](adr/0006-clip-creator.md)); see "Decisions" at the end.

## How it fits into the renderer

```text
.glb / .gltf file or built-in scene
    -> gltf.cpp / procedural.cpp          (src/scene3d, no OpenGL, loads on a worker thread)
    -> Scene (nodes, meshes, materials, images, animations)
    -> ScenePlayer                         (src/render/scene_player.*, uploads to the GPU on the render thread)
    -> SceneRenderer                       (src/render/scene_renderer.*, draws into the layer's own texture; the depth buffer is one per world since 0.70.0;
                                            a scene with the look of 0.137.0 goes through a target of its own first)
    -> layer effect chain -> composite     (unchanged)
```

- A scene clip is a `ClipDef` with `kind` `BuiltinScene`, `ModelFile` or `ScenePack` (a `.nyxclip` file) instead of a fragment shader body. Presets store it by name like any other clip, an unknown name stays an empty cell.
- `SceneRenderer` attaches the layer texture (`layerA_`) to its own framebuffer together with one depth renderbuffer. For a scene without the look of 0.137.0 there is no extra colour target, no blit and no per-clip framebuffer. There is one depth renderbuffer that every scene clip uses, and it is cleared before each draw, so it is one resource and not a depth that the layers share. Since 0.70.0 layers in a shared world use a depth buffer of their own that is kept between the layers of the world (see Shared 3D scene).
- `Engine::renderDeck` draws a scene clip and a shader clip through the same code path afterwards: effects, blend mode, opacity and master chain are untouched.
- Scene data is loaded by `std::async`, so file reading, parsing and image decoding never run on the render thread. The upload to the GPU is done on the render thread the first time the clip is in a deck cell. Until it is ready the layer is simply empty.
- After the upload the CPU copy of the geometry and images is released. Several layers (and several decks) that play the same scene share one set of GPU buffers.

## What is supported

| Area | Supported | Not supported (yet) |
| --- | --- | --- |
| Container | `.glb` and `.gltf` (external `.bin`, `data:` URIs, relative image files), `EXT_meshopt_compression` (the decoder of meshoptimizer, on by default), `KHR_draco_mesh_compression` (Draco, off by default, see "Compressed files") | any other required extension |
| Geometry | triangles, triangle strips, triangle fans, indexed or not, `POSITION`, `NORMAL` (computed when missing), `TEXCOORD_0`, `COLOR_0`, normalized and quantized integer attributes, sparse accessors, `JOINTS_0` and `WEIGHTS_0`, morph targets with `POSITION` and `NORMAL` deltas | points, lines, second UV set, tangents, morph target tangents and colours |
| Materials | base colour factor and texture (PNG and JPEG), metallic-roughness factors and texture, normal texture, emissive factor, texture and `KHR_materials_emissive_strength`, alpha mode opaque, mask and blend, double sided | occlusion, texture transforms, other material extensions |
| Hierarchy | node tree with translation, rotation, scale or matrix, mesh sharing between nodes, skins (joints with inverse bind matrices), default morph weights per mesh and per node | lights from the file are not applied by themselves; perspective cameras (since 0.69.0) and lights (since 0.137.0) can be added to a scene by hand (see "Lights and cameras in a file") |
| Animation | translation, rotation and scale channels, weights channels (morph targets), skeletal animation through the joints of a skin, linear and step, cubic spline approximated as linear, looping | none that was asked for |

Shading is a fixed, cheap model: two directional lights, a little ambient light and a rim light. Built-in scenes are drawn in the layer palette (Color A to Color B, or the rainbow switch); models keep their own colours. The camera orbits the scene automatically, is fitted to its bounding sphere and zooms with the layer Scale. Layer Speed drives both the orbit and the animation, Bass pulses the scale and Kick adds a small punch and a stronger rim.

## Skins, morph targets and blended transparency (v0.32.0)

[ADR 0025](adr/0025-3d-engine-2.md) has the reasons. The short version of what a file with these features does:

- **Skinning** runs on the graphics card. Each skin's joint matrices (`world of the joint node x inverse bind matrix`) are evaluated once per frame on the processor, written into one floating point texture (four texels per joint) and read by the vertex shader with four influences per vertex (`JOINTS_0`, `WEIGHTS_0`). A skinned mesh is drawn with an identity model matrix, as the glTF specification says, so the transform of its own node is ignored. All meshes of one node share one set of joint matrices. Several figures made from the same model each get their own joints.
- **Morph targets** are stored as one floating point texture of position and normal deltas per mesh and are blended in the vertex shader. A mesh may have up to 32 targets and the shader applies the **eight strongest weights** of each draw (the others are dropped, the strongest first, so a file with more active targets looks nearly right instead of failing). Default weights come from the mesh and the node, animated weights from a `weights` channel; a skinned and morphed mesh applies the morph first and the skin second, as the specification says.
- **Blended transparency** (`alphaMode` `BLEND`) is drawn in a second pass after all opaque and masked meshes, with depth testing on and depth writing off, sorted back to front **per mesh instance** (by the distance of the centre of the instance, for a skinned mesh the average of its joints). It is not sorted per triangle, so two blended triangles of the same mesh can overlap in the wrong order, the usual limit of this method. A double sided blended mesh draws its back faces first and then its front faces. Draw order in the file does not matter (a test renders the same two planes in both orders and compares the pixels). Opaque and masked materials and the built-in scenes are drawn exactly as before.
- **Limits** protect the video memory next to VRChat: 128 joints per skin, 64 skins, 32 morph targets per mesh, 1024 joints per frame for all skinned figures together (a figure that would exceed it is skipped, counted, and the first time logged as `N animated figures were skipped`; the other figures keep playing), 128 MiB of morph data when loading and 640 MiB of graphics memory per scene (`kSceneMaxGpuBytes`, checked when loading, in the Clip Creator and again before the upload). A skin is about 24 bytes per vertex, a morph target 24 bytes per vertex and target.
- The Clip Creator accepts a model with skins and morph targets as a model object. A model that would take the scene over the skin limit is left out with a warning in the clip window, and a scene that would need more than the memory limit is refused with a message there. The details in the library (hover over a clip) list skins, joints, morph targets and blended materials.

## Compressed files

| Extension | Where it is decoded | Build option | Default |
| --- | --- | --- | --- |
| `EXT_meshopt_compression` | on the buffer views, before any accessor is read (modes attributes, triangles and indices, filters octahedral, quaternion and exponential) | `NYREXVJ_MESHOPT` | on |
| `KHR_draco_mesh_compression` | on the primitive, instead of its accessors (the number of decoded points must match the accessors) | `NYREXVJ_DRACO` | **off** |

The meshoptimizer decoder (v1.3, MIT) is a few small C++ files that are compiled into the program. Draco 1.5.7 (Apache 2.0) is large, so it is only built when you ask for it with `-DNYREXVJ_DRACO=ON`; it is **not** fetched or built by default. Without a decoder a file that needs it is refused before anything is read, and the message names the CMake option (for example `the file needs KHR_draco_mesh_compression, which this build of NyrexVJ was made without (CMake option NYREXVJ_DRACO)`). A file that lists Meshopt only as used and brings a fallback buffer (`gltfpack -cf`) loads in a build without the decoder from the fallback buffer (tested with a model and its `.fallback.bin`; the fallback file is not read when the decoder is there); a Draco primitive that also has plain accessors takes them when there is no Draco decoder (in the code, no test file for it). Both decoders get the same limits as plain data (vertex, index, memory and morph limits), and truncated or tampered compressed data fails with a message and does not reach the GPU (tests cut and flip bytes of every test file).

## Lights and cameras in a file

Lights (`KHR_lights_punctual`) and cameras of a `.glb` are read and counted (up to 16 each; the library details show the numbers), but **they are not applied automatically**. Since 0.137.0 a spot light stays a spot light with its cone (outer angle doubled to the full angle, the inner angle becomes the softness); before it was stored as a point light with a note. The scene keeps its own lights, sky and automatic or authored camera, so a model that brings its own lights looks like it did before, and a scene made in the Clip Creator is not changed by a model that is added to it. The data is in `Scene::fileLights` and `Scene::fileCameras`. Since 0.69.0 a perspective camera can be added to a scene as a choice, see "Virtual camera (0.69.0)". Since 0.137.0 a light can be added too: Add, Light, Lights in the models. It becomes an ordinary light of the scene with the transform of the object applied. glTF gives candela and lux, which can be thousands of times too bright here, so all lights of the file are scaled by one factor that brings the strongest one to 4 at the middle of the scene when it is above 12 or below 0.2 there. A test renders a model with lights and cameras and compares it with the same model without them.

## Loading safety

Files come from the user's disk, but model packs come from the internet, so the loader treats them as untrusted. All limits are in `GltfLimits` and can be changed in code.

| Check | Limit |
| --- | --- |
| File size, buffers together | 192 MiB |
| JSON text and nesting depth | 16 MiB, 64 levels |
| Vertices, indices | 2 000 000, 6 000 000 per scene |
| Nodes, meshes, animation keys | 10 000, 4 096, 200 000 |
| Node hierarchy depth, one parent per node | 64, no cycles |
| Image size, decoded image memory | 4096 x 4096, 192 MiB in total |
| Accessors | every range is checked against its buffer view and buffer with overflow safe arithmetic, indices must be in range, values must be finite |
| External files | relative paths only, no drive letters, no `..`, no symlink escape from the model folder, in-memory data may not reference files |
| Required extensions | anything outside a short allow list is refused with its name; Draco and Meshopt are allowed only when their decoder is built in |
| Skins, morph targets | 64 skins, 128 joints per skin, 32 morph targets per mesh, 128 MiB of morph data, joint indices inside the skin, weights finite and not negative, 640 MiB of graphics memory per scene |

A refused file produces an error text (in the log and in the clip tooltip) and never reaches the GPU. A texture that cannot be read only produces a warning, the model still loads without it. `tests/test_scene3d.cpp` covers these cases (truncated and tampered files, lying chunk lengths, out of range indices, cycles, shared children, huge counts, deep JSON, path tricks, bad base64, broken images, limits).

Not done yet: a time limit or cancellation for a very slow load. Closing the program while a huge model is still loading waits for that load to finish.

## Built-in scenes

| Clip | Vertices | Triangles | GPU geometry |
| --- | --- | --- | --- |
| Torus Knot Mesh | 5 061 | 9 600 | 349 KiB |
| Crystal Cluster Mesh (16 instances of one crystal) | 72 | 24 | 3 KiB |
| Orbit Rings Mesh (three animated rings and a pulsing core) | 5 744 | 10 560 | 393 KiB |

They are generated by code (`src/scene3d/procedural.cpp`) and use the same `Scene` type and the same renderer as loaded files. `writeGlb` turns any `Scene` back into a `.glb`, which the tests use for round trips.

## Measuring

```
NyrexVJ --bench-scene LAYERS:FRAMES[:CLIP] [--bench-out result.json]
```

It puts CLIP (default `Torus Knot Mesh`, a shader clip such as `Plasma` works too, which gives a baseline) on 1 to 4 layers, waits for the load, warms up for 30 frames and then measures FRAMES frames: CPU submit time, GPU time (`GL_TIME_ELAPSED`), scene statistics, the estimated GPU memory split into render targets, depth and geometry, and the resident memory of the process.

Memory is deterministic and was measured with 4 layers at 1920 x 1080:

| Part | Size |
| --- | --- |
| Render targets (5 full size textures, no scene needed) | 39.5 MiB |
| Depth buffer, only once a scene clip has drawn (one more of this size for each shared world in use, at most four) | 8.0 MiB |
| Geometry of Orbit Rings Mesh, shared by all 4 layers | 0.7 MiB |
| Clip thumbnails and layer previews | 2.4 MiB |

So the fixed cost of the first 3D clip is about 8 MiB of depth buffer, every further layer and every further instance of the same scene costs almost nothing, and the geometry of a model is paid once per model.

Since v0.32.0 the benchmark JSON of `--bench-scene` also has `skins`, `joints`, `morphTargets` and `blendMaterials` under `scene`. Models for it can be made with `scripts/make_bench_models.py OUTPUT_FOLDER` (a tube of 64,000 vertices, plain, skinned, morphed, both and blended; copy them to the `models` folder of the data folder and use `--bench-scene 1:60:"Model: bench_skin"`). Measurements and the comparison with the previous version are in [PERFORMANCE.md](PERFORMANCE.md). `NyrexVJ --scene-selftest tests/data/models` renders the test models and checks the pixels.

**Frame times are not measured yet on real hardware.** The numbers collected so far come from a software OpenGL renderer (llvmpipe) on a build server: 4 layers of Torus Knot Mesh took 190 ms per frame, 4 layers of the Plasma shader 209 ms. They show that the mesh path is not slower than a full screen shader there and that the benchmark works, they say nothing about a real GPU. The benchmark has to be run on the target PC (and on a weaker one) before anything is decided from it.

## Music on materials (0.68.0)

[ADR 0062](adr/0062-audio-reactive-3d-materials-sources-and-targets-for-scene-bindings.md). Every object, light and camera of a scene has up to four audio bindings (it was two): a source, a target and an amount. Rows on the same target add up and a child node takes the sum of its parent.

| Sources | What they are |
| --- | --- |
| Bass, Mid, High, Level, Kick | the five values the scene player always had |
| Beat | a pulse `exp(-5 * fract(beat))` from the beat position, so it follows tap tempo, MIDI clock or Link and works without sound |
| Band 1 to 8 | the mean of 16 neighbouring bins of the 128 logarithmic bins of the spectrum, about 30, 66, 144, 316, 690, 1,500, 3,300, 7,300 and 16,000 Hz between the edges; no new analysis |

| Targets on an object | Effect | Limit of the sum |
| --- | --- | --- |
| Size, Glow, Twist, Lift | as before | as before |
| Colour shift | turns the hue of the base colour and of the glow colour, 1.0 is one whole turn | plus and minus 8 turns |
| Roughness | added to the roughness before the shader's own clamp (0.045 to 1) | plus and minus 1 |
| Texture shift X, Y | added to the texture coordinates of every lookup of the material; the textures repeat, so a whole number comes back to the start | plus and minus 8 |
| Inflate | moves each vertex along its normal by 0.25 * amount * source times the half diagonal of the mesh bounding box | plus and minus 1 |
| Ripple | a travelling wave along the normal, 0.12 * amount * source * radius * sin(dot(p / radius, (3.1, 4.3, 2.7)) + 5 * time) | plus and minus 1 |

Lights keep Light intensity and the camera keeps Zoom. Inflate and Ripple run in the vertex shader after the morph targets and before the skin, in the local space of the mesh. They keep the old normals, so a deep ripple on a sharp shape is lit as if it were flat. Colour shift, Roughness and Texture shift live in the PBR fragment shader, which every scene from the Clip Creator and every glTF file uses; Inflate and Ripple also work in the classic shading of the built-in scenes, which have no material bindings of their own.

A scene document is written as `"version": 1` while it uses only the old sources, the old targets and two rows, and as `"version": 2` otherwise; programs older than 0.68.0 refuse version 2 with their message about a newer program. A binding with an unknown source or target, a binding that is not an object and a binding after the fourth are dropped, the scene still plays, and each one adds a line to the warnings (at most 16) in the Clip Creator and the log. Settings, Performance, **Music moves 3D materials** (on at the start, written to `settings.json` only when off) leaves the six material targets out and draws the material as authored. The preview in the Clip Creator uses `virtualAudio(beat, time)` when Simulate audio is ticked, a fixed function, so the same moment always gives the same picture.

## Virtual camera (0.69.0)

[ADR 0063](adr/0063-virtual-camera-glide-roll-offsets-and-gltf-cameras-for-3d-scenes.md). The camera of a scene is a virtual one: it moves inside the scene. It does not follow a real camera (see the open question in the ADR).

| Camera setting | What it does | Range |
| --- | --- | --- |
| Distance, Height angle, Start angle, Field of view, Orbit speed, Height sway | as before | as before |
| Roll | turns the picture around the line of sight | plus and minus 180 degrees |
| Move X, Y, Z | moves the point the camera looks at, in scene radii, and the camera with it | plus and minus 4 |
| Shot length (beats) | how long this camera stays in the cut sequence, 0 uses Cut (beats) | 0 to 32 |
| Glide into the next camera (scene) | the share of each shot used to move to the next camera; 0 is the old hard cut | 0 to 1 |
| Glide curve (scene) | Smooth or Linear, the same curves as the keys of the Show timeline | |

| Camera target of a binding | One unit of the source is | Limit of the sum |
| --- | --- | --- |
| Zoom | as before | as before |
| Orbit | 90 degrees around the scene | none (it turns) |
| Tilt | 45 degrees up | the height angle stays between plus and minus 85 degrees |
| Roll | 45 degrees | none (it turns) |
| Field of view | 30 degrees | 15 to 110 degrees |
| Move X, Y, Z | half a scene radius | plus and minus 4 |

Rows on the same target add up. The camera has the same four rows as every other node.

**The glide.** With Cut (beats) above 0 and two or more cameras, a camera plays for its shot (its own length or Cut (beats)). Over the last part of the shot, as long as Glide says, the pose moves to the pose of the next camera, with the curve chosen. The blend is of poses: yaw and roll take the short way round, the distance changes by a ratio, field of view, height angle and look-at offset change in a straight line. Glide 0, or a scene with one camera, is a hard cut as before. A glide needs the beat, so it follows the beat clock, tap tempo and MIDI clock like the cuts do.

**Controls for the automation.** `layer/N/camera-orbit` (plus and minus 180 degrees), `layer/N/camera-tilt` (plus and minus 60) and `layer/N/camera-fov` (plus and minus 30) are control targets like `layer/N/scale`. They add to the camera of the scene the layer plays and do nothing for other clips. MIDI mapping, OSC, the web interface, macros and Show timeline lanes can drive them, so a camera move over time is a lane with keys (Hold, Linear, Smooth), not a second keyframe system. The Clip window shows them under Camera for a scene clip. They are saved in presets only when not 0.

**Model cameras.** The Clip Creator lists the perspective cameras of the models of the scene under Cameras in the models. Use camera adds one as a normal camera: its world matrix, with the transform of the object, becomes a height angle, a start angle, a distance, a roll and a look-at offset relative to the middle and size of the whole scene, with the field of view of the file. It is the rest pose at that moment (animation of the camera node is not applied), it follows the scene and not the model if you move the model later, the distance is held between 0.2 and 6 and the height angle between plus and minus 85 degrees. Orthographic cameras are listed and cannot be used. At most eight cameras per scene.

**The switch.** Settings, Performance, **Camera moves in 3D scenes** (on at the start, written to `settings.json` only when off). Off draws the old camera: no glide (a hard cut), no roll, no look-at offset, no shot lengths, and the seven camera targets and the three layer controls are ignored; cuts and Zoom still work.

**Files.** A scene is written as `"version": 3` when it uses a camera feature (roll, offset, shot length, glide, a camera target), as 2 when it uses the 0.68.0 bindings and as 1 otherwise; a program that does not know the version refuses it with its message about a newer program. The keys `move`, `roll` and `beats` of a camera and `glide` and `glideShape` of the scene are written only when they are not 0 (the curve only when the glide is above 0). The Free camera of the editor ignores all of it, as it ignored the camera of the scene before.

## Shared 3D scene (0.70.0)

[ADR 0064](adr/0064-shared-3d-scene-hierarchy-model-reuse-and-shared-worlds-across-layers.md). Objects of one clip always hid each other, because a clip is drawn as one scene with one view and one depth test. 0.70.0 adds three things on top: a parent for an object, a model that is used twice and is built once, and **worlds** in which several layers are drawn into one space with one depth buffer, so the objects of two layers hide each other where they overlap. Physics, collisions and ray casts are not part of it.

**Hierarchy.** An object has an `id` (up to 24 characters of `A-Z a-z 0-9 _ -`, "o1", "o2" and so on when none is given) and a `parent`. A child is built under the node of its parent and so takes its move, turn and scale and the music reactions its parent got. Up to 8 levels. A parent that does not exist, is the object itself, forms a loop or is nested too deep is cleared on load and on build, the object goes to the top level and the warnings name it; the scene plays. A hidden parent hides its children. Deleting a parent moves its children to the parent of the deleted object; duplicating an object gives the copy a new id and the same parent, without its children. In the Clip Creator the object list is indented under the parents and each object has a Parent drop-down that offers only objects that make no loop and stay within 8 levels.

**One model, several objects.** When objects name the same model, its meshes, materials and images are added to the scene once; nodes, skins and animations are made per object. The vertex limit counts the geometry once. A model used twice has 24 vertices and 2,448 bytes of graphics memory where a copy per use has 48 and 4,896, and draws the same picture. It is not GL instancing: each mesh of each object is still one draw call.

**Worlds.** In the Layer panel a scene clip has a **Shared 3D world** section. The choice **World** is Own scene (the default and the old behaviour) or World 1 to 4. Layers in the same world are drawn into one space:

| Part | What it does |
| --- | --- |
| Owner | the lowest visible layer of the world that has a scene which is ready; the first one drawn. It sets the camera (with all the camera features of 0.69.0), the lights, the sky and the exposure, and it clears colour and depth of the depth buffer of the world |
| Member | every other layer of the world. It clears only its own colour (transparent), keeps the depth that is already there and draws with the view, projection, lights and sky of the owner. It keeps its own scene, its own animation time and its own audio rows |
| World position X, Y, Z | where the layer sits, in sizes of the owner (the radius of the owner's bounding sphere), minus 4 to 4; the owner moves too, relative to the camera |
| World turn | a turn around the vertical axis, minus 180 to 180 degrees |
| World size | the size of the layer in sizes of the owner, 0.1 to 4 (a logarithmic slider); 1 fits the layer to the size of the owner |

Each layer is still drawn into **its own texture**, so the layer effects, the blend mode, the opacity and the master chain work on every layer as before. The order is explicit: 3D draw with the shared depth, then the layer effects, then the 2D composite in the order of the layers, then the master chain. The effects see the colour of their layer and never the depth of the world. Where the geometry is opaque, a member composited over the owner with Normal blend is the picture of one joint scene (differing share 0.00 percent in the test, in front and behind). The occlusion comes from the depth, not from the order of the layers.

The old renderer had **one depth renderbuffer for all scene layers** and cleared it before each layer, so the geometry of two layers never met. That is why the layers covered each other in the order of the list. A world has its own depth renderbuffer and framebuffer (at most four, one per world), kept from layer to layer and cleared only by the owner; two worlds do not see each other. A world that no layer used for 180 frames gives its depth buffer back.

**Limits.**
- **Transparency.** A translucent surface (blend material) blends with what is behind it inside its own layer only, sorted as before. Between layers the blend mode of the layer applies to the layer picture, so a translucent surface of a member does not blend with the geometry of the owner by depth. Since 0.110.0 such a surface keeps its alpha over empty space of its own layer (before, it was drawn with colour and alpha 0, and the compositor added it to the layers below instead of mixing it); see [Transparent background](#transparent-background-scene-opacity-and-translucent-objects-01100).
- **Camera.** A world has one view. A member ignores its own camera and its own Zoom.
- **Resolution.** The layers of a world need the same size. A member with another size draws on its own.
- **Lights.** PBR scenes (every scene from the Clip Creator and every glTF file) take the lights and the sky of the owner; the classic-shaded built-in scenes keep their fixed lights.
- **Who is not in a world.** A hidden or bypassed layer, a scene that is not ready or failed to load, and every layer when the switch is off draw on their own. A broken owner leaves the others on their own. None of this writes to the log; the layer is an ordinary layer.
- **Owner.** It is the lowest visible layer of the world, so hiding it hands the camera to the next one.

**Culling.** An instance that is not skinned and has no Inflate, Ripple or morph target is tested with its bounding sphere (the mesh radius times the largest axis scale, with 2 percent and a small constant of margin) against the six planes of the view, and is not drawn when it is outside. It is conservative: the built-in scenes at three zoom levels and four test models are byte for byte the same picture with it on and off. In the test scene 26 of 40 instances were skipped. Skinned, inflated, rippled and morphed instances are always drawn.

**Controls.** `layer/N/world-x`, `world-y`, `world-z` (minus 4 to 4) and `world-yaw` (minus 180 to 180) are control targets like `layer/N/scale`, so MIDI, OSC, the web interface, macros and the lanes of the Show timeline can move a layer in its world. The world number and the world size are choices and not controls.

**The switch.** Settings, Performance, **Shared 3D worlds** (on at the start, written to `settings.json` only when off). Off draws every 3D layer on its own, whatever world the layers are set to.

**Files.** A scene document is written as `"version": 4` only when an object has a parent; `id` and `parent` are written only then. A document without a parent is version 1, 2 or 3 and byte for byte the old file; a program older than 0.70.0 refuses version 4 with its message about a newer program. A layer is written to a preset with `world`, `worldX`, `worldY`, `worldZ`, `worldYaw` and `worldScale` only when they are not the default (0, 0, 0, 0, 0 and 1); old presets load with every layer on its own scene.

**Demo.** `docs/examples/shared-3d-world/` has three clips and a preset. `World Demo Arm.nyxclip` is a skinned arm with a smaller copy of the same model as its child (one model used twice, with a parent). `World Demo Cube.nyxclip` is a spinning cube with a moon as its child. `Shared Scene Demo.nyxclip` puts the arm and the cube, two separately added models, into one scene where they overlap in space, with the moon as a child of the cube. `Shared 3D World.json` is a preset that plays the first two clips on two layers in World 1, the cube placed at 0.45 owner sizes in X and 0.6 in Z, turned 20 degrees and at 0.8 of the size, so the two clips overlap and hide each other by depth. Copy the clips to the `clips` folder and the preset to the `presets` folder of the user data folder (`%APPDATA%\NyrexVJ` on Windows, `~/.config/NyrexVJ` on Linux). `nvj_world_tests --write-demo <folder>` writes the same files.

## Geometry graphs (0.71.0)

[ADR 0065](adr/0065-procedural-geometry-graph-for-3d-scenes.md). Until 0.70.0 every object of a scene was one of eight fixed primitives or an imported model. 0.71.0 adds an optional **geometry graph**: a small node graph that builds a mesh from a primitive, changes it and repeats it. It is a graph of its own for 3D shapes. It does not use the 2D effect node editor, and it does not touch model import (glTF) or GPU particles.

**Where it lives.** A scene document has up to 8 graphs (`graphs`). An object of the kind **Geometry graph** names one of them. The graph is evaluated **once** on the processor, in the loader thread of the scene, and the result is cached by the content of the graph, so a scene that is shown again, a second layer with the same clip or a graph used by two objects does not build it again. Nothing is rebuilt per frame.

| Node | What it does |
| --- | --- |
| Primitive | one of the eight built-in shapes |
| Subdivide | splits every triangle at its edges, 1 to 4 levels (a cube at level 4 has 1,734 vertices) |
| Transform | move, turn and scale; normals are corrected for uneven scale; a mirror (negative scale) flips the triangles so the shape stays solid |
| Noise | pushes vertices along their normals with 3D noise (1 to 4 octaves), in relation to the size of the mesh, then recomputes the normals |
| Twist | turns the mesh around the vertical axis by an angle per unit of height |
| Merge | joins two meshes into one |
| Instance | repeats the mesh as a Ring, Line, Grid or Scatter (up to 1,024 instances); the seed decides the places and turns of Scatter and the jitter varies the size of each instance |
| Material | colour, metallic, roughness, emissive and Follow palette for the result |
| Audio | one music reaction (a source, a target and an amount); at most four in a graph |
| Output | the end of the graph; there must be exactly one |

**Limits.** 48 nodes, 200,000 vertices, 1,000,000 indices, 1,024 instances, 4 subdivision levels, 4 noise octaves, 8 graphs per document. A scene as a whole keeps its own limits: 10,000 nodes, and the flattening of a scene stops at 8,192 instances. The cache keeps 8 graphs and at most 600,000 vertices. A limit that is hit is an error of the graph (the node is named), never a crash.

**Instances.** An Instance node does not make one huge mesh. The scene gets **one node per instance, all using the same mesh**, so the geometry is stored and uploaded once (114,480 bytes for 1, 10 or 1,000 instances of a sphere in the test) and the frustum culling of 0.70.0 applies to every instance. It is **not GL instancing**: each instance is still one draw call. The cost therefore grows with the number of instances times their triangles (see below).

**Music.** The Audio node writes the same music reactions as the Audio rows of an object (ADR 0062) onto the object. The children, which are the instances, take them from their parent. Only the targets that work in the shader or on the whole object can be chosen: Scale, Emissive, Twist, Lift, Hue, Roughness, Texture scroll X and Y, Inflate and Ripple. Inflate and Ripple move vertices in the vertex shader, so a shape that swells with the bass does not make a new mesh. Music never runs the graph again.

**Errors.** A loop (a node that reaches itself through its inputs), a missing input, an input that does not exist, no Output or a second Output, a limit that is hit, a Merge that is fed with repeated geometry and an Instance that is fed with repeated geometry make the graph fail. The object is **left out**, the warnings say which node, and the rest of the scene plays. In the editor an input that would make a loop is not offered.

**Files.** A scene document is written as `"version": 5` only when it has graphs or an object of the kind Geometry graph; a document without them is version 1 to 4 and byte for byte the old file. A program older than 0.71.0 refuses version 5 with its message about a newer version; version 6 is refused by this program.

**The switch.** Settings, Performance, **Geometry graphs** (on at the start, written to `settings.json` only when off). It is read when a scene is loaded. Off leaves every graph object out of newly loaded scenes and names it in the warnings; the rest of the scene plays as before. A document without a graph does not depend on it.

**The editor.** In the Clip Creator, the Add to scene menu has **Geometry graph**. The object has a Graph drop-down, New graph, Duplicate graph, Delete graph and a name field, and below them a list-based graph editor: every node is a row with its kind, its inputs (a drop-down that offers only nodes that would not make a loop) and its values, with Add node and Remove node, and a line that shows the vertices, the triangles, the instances and the time the graph took. Objects that use the same graph and have a Material node in it share one mesh. There is no canvas with draggable boxes yet.

**Demo.** `docs/examples/geometry-graph/Rock Garden.nyxclip` has two graphs: a ring of 14 rocks (a sphere subdivided twice, roughened with noise and flattened, with a stone material) that grows with the kick, and a crystal (a twisted torus knot with a glowing material) that swells with the bass. The scene has 16 nodes and 2 meshes. Copy it to the `clips` folder of the user data folder. `nvj_geometry_tests --write-demo <folder>` writes the same file.

### Canvas and comments (0.90.0)

The geometry graph editor in the scene creator has **Open the canvas**, a window that shows the nodes with their connections, with search in the add menu, comments (up to 32), a box selection, copy, cut, paste, duplicate and **Arrange the nodes** ([ADR 0084](adr/0084-node-workflow-groups-comments-transition-graphs-and-shared-canvas.md)). The places of the nodes and the comments are part of the saved graph, but not of the key of the geometry cache: the hash is made with the layout left out, so moving a node never rebuilds a mesh. The checks of the graph (`geometryGraphIssues`) show on the node that causes them. Groups are not available in the geometry graph.

## Transparent background, scene opacity and translucent objects (0.110.0)

[ADR 0129](adr/0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md). A 3D scene always cleared its picture to opaque black, so a scene clip could only be a full frame. 0.110.0 lets a scene be drawn without a background, so it can sit as a foreground over a video layer, and it fixes the alpha rules of the whole path from the scene to the output. Nothing changes for a scene that does not use it.

**Controls (Clip Creator, scene panel, Background).**

| Control | What it does |
| --- | --- |
| Transparent background | the scene is drawn with nothing behind the objects: colour and alpha are 0 where no object is. Off is the old picture |
| Background color | the colour of the empty part of the picture when Transparent background is off (black by default, as before); greyed out while the background is transparent |
| Scene opacity | 0 to 1, fades the whole scene (background included) like the opacity of a layer, but is stored in the clip, so it travels with it |
| Opacity (an object's material) | 0 to 1, below 1 the object is translucent: it becomes a Blend material with that alpha in its base colour. It is for the built-in shapes and for a graph object without a Material node; an imported model keeps the materials of its file |
| Preview | a transparent scene shows a chequerboard behind it in the Clip Creator preview; the thumbnails in the library are always drawn solid |

**Alpha convention.** One rule for the whole chain: **a layer picture is premultiplied** (colour already multiplied by alpha). The accumulator that the layers are composited into starts as (0,0,0,1) live and as (0,0,0,0) in an offline job with Transparent background. A scene with a transparent background clears its own picture to (0,0,0,0) and draws into it as follows.

| Stage | What is written | Where |
| --- | --- | --- |
| Scene, solid background (the default) | clear to the background colour with alpha 1; translucent surfaces mix their colour and leave alpha as it is (the old function `SRC_ALPHA, ONE_MINUS_SRC_ALPHA, ZERO, ONE`), so every old picture is the same bytes | `SceneRenderer::draw` |
| Scene, transparent background, or a member of a shared world | clear to (0,0,0,0); colour is mixed with `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` and alpha with `ONE, ONE_MINUS_SRC_ALPHA`, so the result is premultiplied (an opaque object gives alpha 1 with no soft edge, a translucent one gives its alpha) | `SceneRenderer::draw` |
| Scene opacity | one pass over the finished picture that multiplies colour and alpha by the opacity (`glBlendColor`), which keeps the picture premultiplied | `SceneRenderer::scaleOutput` |
| Depth | the depth buffer does not depend on the background or on alpha: the same pixels are in front with a solid and with a transparent background (a test compares them) | `SceneRenderer::draw` |
| Layer effects | see Limits below | `kEffectFooter` |
| Layer opacity and blend | Normal is `ONE, ONE_MINUS_SRC_ALPHA` on the premultiplied picture; the grading and the linear-light path take the colour back to straight alpha and multiply once; Add, Screen and Multiply use alpha once. The Subtract-type modes write alpha 1 (ADR 0071) | `kCompositeBody`, `kLinearCompositeBody` |
| Live output (output window, Spout, NDI, recording) | the final pass writes the premultiplied picture over black with alpha 1, so a transparent scene is seen **over black**, without a halo | `kFinalBody` |
| Offline render with Transparent background | the final pass writes the straight colour and the alpha (`uKeepAlpha`); a 3D layer therefore gives colour and alpha that belong together | `kFinalBody`, [OFFLINE.md](OFFLINE.md) |

**Materials.** The glTF material fields `alphaMode` (OPAQUE, MASK, BLEND), `alphaCutoff`, `doubleSided` and the alpha of `baseColorFactor` were already read, drawn and written by the glb writer (ADR 0025); 0.110.0 verified them and did not rebuild them. One thing changed. A texture with partly transparent texels that is used only as the base texture of a Mask or Blend material is now uploaded **premultiplied** and divided again in the shader, so the mip levels and the filtering at the edge of the picture no longer mix the colour of fully transparent texels (black) into the visible ones. Without it a white shape on a transparent black texture showed a dark ring. A texture that is also used as a normal, glow or opaque base texture is not touched. The glb writer still writes no images or textures (existing limit), so a texture alpha does not survive an export to glb.

**Order.** Opaque and Mask parts are drawn first with the depth test and depth writes. Translucent (Blend) parts follow with the depth test on and depth writes off, **sorted back to front per mesh instance by the distance of its centre**; parts of a Blend material with an alpha of 0.98 or more are drawn in an opaque pass of their own before that. The draw order in the object list does not change the picture (tested: largest difference 0).

**Limit at intersections.** The sort is per mesh instance and not per triangle or per pixel. Two translucent instances that cut through each other (two crossing planes) are therefore drawn in one fixed order, and in the part of the overlap where the instance that is drawn first is really the nearer one, the result is not the true depth order. In the test of two planes crossing at 90 degrees the picture agrees with the fixed order within 0.75 of 255 on 5,302 pixels of overlap on each side, and differs from the other order by a mean of 26.7 and 26.9 levels, so the effect is visible but small, and only where the objects intersect. Translucent objects that do not intersect are exact. Splitting meshes per triangle, depth peeling or weighted blended transparency would remove it and were not built (ADR 0129, open decision).

**Files.** A scene document carries the new fields as optional keys and **the version is not raised**:
- `"background": {"transparent": true, "color": [r, g, b], "opacity": 0.8}` at the top level of the document, written only when the background is not the default (not transparent, black, opacity 1); `opacity` only when it is below 1.
- `"opacity"` in the material of an object, written only when it is below 1. It builds an `alphaMode` of Blend with the alpha in `baseColor[3]`.
- A value of the wrong type is ignored and the default stays; a number out of range is clamped, and a value that is not finite becomes colour 0 or opacity 1. A document without these keys is the byte for byte file of 0.109.0 (the fixture `tests/data/compat/scene_doc_v0.109.0.json` was written by the 0.109.0 library; the test checks that this program reads it with the defaults, builds opaque materials and writes it back to the same bytes).
- A program older than 0.110.0 reads a file with the new keys without an error and draws the scene solid and fully opaque (run by hand: the 0.109.0 library read such a file as version 1, one object). It does not keep the keys: if the old program saves the clip again, the background and the opacities are gone.
- A `.nyxclip` round trip (`writeScenePackFile`, `readScenePackFile`) and the library keep the fields; the clip in the library shows the same picture as the document.

**Limits and what is not done.**
- **Layer effects on a source with alpha** (since 0.121.0, [ADR 0153](adr/0153-alpha-aware-layer-effects-on-sources-with-alpha.md)). In the chain of a layer whose source has alpha, 45 spatial effects take the alpha their body returns and limit the colour to it, and 7 colour effects (Invert, Duotone, Film Grain, Posterize, Hue Cycle, Solarize, Dither) work on an unpremultiplied copy; the other effects, the group and master chains and every chain of an opaque source keep the old footer (`alpha = 1` where the source is opaque, otherwise the larger of the source alpha and the brightest channel). Measured with `--scene-selftest` (group `alpha engine`): 40 effects keep the transparent area, 17 fill it (the light effects Glow, Light Rays, Anamorphic Streak, Star Burst, Oscilloscope, Line Art and Hyperspace on purpose, and Radial Blur, Shockwave, Infinite Zoom, Color Echo, Prism, Glass Orb, Shatter, Time Echo, Feedback Transform and Slit Scan with the repeated or smeared object), 13 lower the alpha where the object was (the three keyers on purpose, ten because they move the object). The 33 spatial effects that add no picture of their own match the same scene over black within 0.16 of 255 in premultiplied colour, no alpha aware effect leaves colour at alpha 0, and the opaque picture of all 92 effects is bit for bit unchanged. The lists are in [KI-67](KNOWN_ISSUES.md).
- **Emission and highlights fade with alpha.** The emission of a material is part of its colour in the shader, and alpha scales all of it, so a glowing translucent object glows less. Nothing was changed there.
- **Bloom-like effects.** Glow, Anamorphic Streak and Light Rays add light around the object. In the test they gave colour, and with it alpha, to 7.2, 7.5 and 22.3 percent of the empty pixels, so the glow reaches into the transparent area of the layer; that is part of KI-67 and is not a defect of the scene renderer.
- **Particles.** The nine particle clips (Sparks, Snow, Embers, Fountain, Confetti, Bubbles, GPU Nebula, GPU Beat Burst, GPU Rain) were rendered in an offline export with alpha. All nine keep alpha: between 192 and 3,620 of 57,600 pixels are partly transparent, the rest is empty and at most 6 pixels are opaque. They are generators of their own and not part of a 3D scene.
- **Motion blur and feedback effects** (Motion Smear, Pixel Smear, Time Echo, Trails, Hue Feedback, Feedback Transform) read the colour of the previous frame and not its alpha; the trail fills a little transparent area (Trails 1.5 percent, Time Echo 5.2 percent of the empty pixels in the test).
- **Live outputs stay opaque.** Spout, NDI, a live recording and the output window show a transparent scene over black. A receiver that wants the alpha channel needs an offline render with Transparent background; nothing was changed for the live path because a receiver that expects an opaque picture would see something different.
- **Shared worlds.** A member of a world is drawn into its own transparent target as before; a translucent surface of a member over empty space now keeps its alpha. Between layers the blend of the layers decides, not the depth (see the Transparency limit above).
- **Thumbnails.** The thumbnail of a clip in the library is always drawn solid and at full opacity, so the library looks the same.
- **Stage simulator.** It is a renderer of its own ([ADR 0124](adr/0124-3d-mapping-depth-cpu-reference-and-fitted-planes.md)) and was not touched.

**What was measured (Linux, 2 cores, virtual display, software OpenGL `llvmpipe (LLVM 20.1.2, 256 bits)`).**
- **Old pictures.** The seven built-in scenes with the default settings give the same picture as 0.109.0: the hash of the editor camera and of the scene camera of each scene agrees with the value recorded from the 0.109.0 program (7 of 7, compared only when the renderer string is the one it was recorded on), and all 72 hashes of the whole self test are equal between the 0.109.0 binary and this one.
- **Transparent against solid.** The colour of a picture with a transparent background equals the solid picture over black (largest difference 0 of 255), the depth order is the same (same pixels in front), the corner is (0,0,0,0), 13,690 pixels are covered and every covered pixel has alpha 255 with no soft edge.
- **Blend oracle (CPU over operator).** Two translucent planes over a transparent background agree with the CPU within 0.70 of 255 (mean 0.05 over 65,536 pixels); over a colour within 1.0. The oracle tells the right order from the wrong one (36.8 against 0.7). Opaque in front of and behind a translucent object: within 0.5; ignoring the depth test the same scene would differ by 91.5.
- **Scene opacity.** 0.5 halves colour and alpha within 0.5; 0 leaves no pixel; on a solid background the corner becomes (26,51,77,128).
- **Double sided.** A single sided translucent sphere has an alpha of 128 at the centre, a double sided one 192 (back and front).
- **Mask.** A cutoff of 0.25, 0.50 and 0.75 shows 75.0, 50.0 and 24.4 percent of the width (75, 50 and 25 expected, tolerance 5 points) with no soft pixel, and the colour is not darkened by its own alpha (worst 0.0).
- **Halo.** The darkest edge pixel of a translucent texture keeps 99.1 percent of the inside brightness (2,944 edge pixels); the same texture drawn the old straight way keeps 27.7 percent, so the test can see the halo.
- **Whole chain, 3D foreground over a moving video layer** (engine, offline with alpha, `readOutput`), against a reference computed from the two layers as foreground times alpha plus video times the rest: at layer opacity 0, 0.5 and 1 the worst difference is 0.0, 1.5 and 2.0 of 255 (mean 0.00, 0.06 and 0.09) after 2 frames and the same 0.0, 1.5 and 2.0 after 30 frames; the video moves between the two test frames (mean difference 70.0). The live output shows the scene over black within 0.11 and has no pixel below alpha 255.
- **Export.** A 3D layer with a transparent background exports alpha 0 outside (49,984 of 57,600 pixels), alpha 255 on the opaque object (5,160) and about 128 on the translucent one (2,456), with no pixel that has colour but no alpha. At layer opacity 0.5 and at scene opacity 0.5 the exported alpha halves (drift 0.5) and the straight colour stays (drift 2.0), so there is no dark edge from the compositor.
- **Cost.** In two runs of the self test a solid frame took 7.70 and 7.45 ms, a transparent one 7.56 and 7.66 ms and one with the scene opacity pass 7.68 and 8.02 ms (Chrome Orbs Mesh, software OpenGL on a machine that other programs shared; the spread between the runs is as large as the differences, so this shows that nothing became visibly slower, not what a card does).
- **Checks.** `nvj_alpha3d_tests` 90 checks; `NyrexVJ --scene-selftest tests/data/models` 163 checks, 0 failed (113 before, 35 new `alpha:` and 15 new `alpha engine:`; the 113 earlier ones have the same result as with the 0.109.0 program); the interface test section `alpha-creator` (`NYREXVJ_UITEST_SECTION=alpha-creator`) 3 checks, 89 frames, 0 failed, with the screenshots `creator-transparent`, `creator-solid` and `creator-object-opacity`. The full interface test was not run for this change.

**What to measure on real hardware (nothing here is measured).** The numbers above come from a software renderer. A real card, the 4K size, Windows and real receivers are not checked.
1. Run `NyrexVJ --scene-selftest tests/data/models --bench-out scene.json` on the card and keep the report. Every `alpha:` and `alpha engine:` check must pass; the hash comparison of the seven built-in scenes says "not compared" on any renderer other than the one it was recorded on, so compare the hashes against a run of 0.109.0 on the same card instead (same card name, same driver).
2. Look at the worst values of `alpha.blendOracle`, `alpha.depthOracle`, `alpha.halo` and `alphaEngine.overVideo`: on a card they may differ from the software renderer by a level or two (rounding of the blend and of the 8 bit target); write down the new numbers and propose the limits from them.
3. For 4K, build a show at 3840 x 2160 with a video layer and a scene clip with a transparent background above it, let it run for 10 minutes and read the work time P50, P95 and P99 in the Performance window (or sample the running program with `scripts/measure_live.py`). Repeat with the same clip and a solid background. The only extra cost of the transparent clip is one pass for the scene opacity, and only when the opacity is below 1; the proposal is a difference of less than 0.3 ms at P95 on a card. The soak scenarios play their own clips and cannot choose a scene clip, so they were not used for this.
4. For a real receiver, take an offline render of the scene with Transparent background to a PNG or a video with alpha (ProRes 4444, PNG sequence) and look at it in a player or an editor that shows alpha: the edge of a translucent object must show no dark ring or light halo on a light and a dark background. Do the same with Spout or NDI to a receiver that reads alpha; the live path writes alpha 1, so expect the scene over black.
5. On Windows repeat steps 1 and 2 with the same files; the new code is plain OpenGL 4.5 and a blend function, but nothing was run there.

## Translucent surfaces: draw order, stable order, weighted blending and the depth range (0.111.0)

[ADR 0142](adr/0142-transparent-3d-surfaces-stable-order-weighted-blending-depth-range-and-draw-order-evidence.md). 0.110.0 sorted translucent objects per instance and named the crossing of two planes as a limit. This section says what is drawn in which order on every path that puts 3D or additive light on a screen, adds two choices per scene for translucent objects, and records the depth range and the mask and halo tests over camera distances. A scene without the new choice draws the same bytes as before.

**Draw order and blending, path by path.** Depth test and depth write say what the depth buffer does while the pass runs; "none" means there is no depth buffer in that pass.

| Path | Order of the passes | Depth test and write | Blend function | What decides the order of two things |
| --- | --- | --- | --- | --- |
| 3D scene, opaque and Mask parts | first, in the order of the object list | test on, write on | none (Mask discards below the cutoff) | the depth buffer, so the list does not matter |
| 3D scene, Blend material with alpha 0.98 or more | second, as an opaque pass | test on, write on | none | the depth buffer |
| 3D scene, Blend parts below 0.98, mode Sorted per object (default) | third, far to near | test on, write off | `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` and alpha `ZERO, ONE` over a solid background; `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` and alpha `ONE, ONE_MINUS_SRC_ALPHA` over a transparent one or in a shared world | distance of the instance centre along the line from the camera to the scene centre; at an equal distance the position in the list |
| same, mode Sorted per object, stable order | third, far to near | as above | as above | distance from the camera to the centre, then (inside a tolerance of 0.01 percent of the scene size) size, material and position; never the list |
| same, mode Weighted blended | third, all parts in one pass, no order | test on, write off | `ONE, ONE` into two float targets, then one resolve pass with the blend function of the line above | none, a weight by depth |
| Shared 3D world, member | colour only is cleared, the owner's depth stays | one depth buffer for the world | as for a transparent background | the depth of the world; between layers the blend of the layers |
| Stage simulator, Depth buffer and Depth buffer fitted planes | floor and wall bodies, a dark base per surface (depth written), one lit pass per projector, LED points, lines, cones, translucent platform faces last | base: test and write on; lit passes: `LEQUAL` with polygon offset (-1,-1), write off; platforms: test on, write off | lit passes `ONE, ONE` (additive); platforms and lines `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` | the depth buffer for solids; the additive passes add up in any order; fitted planes draw the platform faces far to near |
| Stage simulator, Sorted drawing | one list far to near by the centre of each element | none | as above | distance of the centre, then the list position |
| Output window with 3D mapping | the slices in list order; a slice from the second on, or with a mask, blends with `SRC_ALPHA, ONE_MINUS_SRC_ALPHA` | test and write only when the window got depth bits, depth cleared per spatial slice; without depth bits none | as left | the depth buffer, or the list order of the surfaces when there is none (KI-14) |
| Additive particles (generators) | in the order of the layer, one pass per generator | none | `ONE, ONE`, alpha `ONE, ONE_MINUS_SRC_ALPHA` | none: addition does not depend on the order, apart from the rounding of an 8 bit target |
| LED wall in the Stage simulator | the points after the surfaces, before the translucent platforms | test on, write off | the colour of the pixel, additive over the dark base | the depth buffer |

**Stable order.** *Translucent objects* in the Background box of the Clip Creator has three entries. *Sorted per object* is the default and is bit for bit the order of 0.110.0. *Sorted per object, stable order* measures the distance from the camera to the centre of each instance (so turning the camera on the spot cannot change it) and puts instances whose distances differ by less than 0.01 percent of the scene size into one group; inside the group it decides by the radius (larger first), a key made of the mesh size and the material (colour, alpha, metal, rough, emissive, double sided, textured, skinned) and the position of the centre, and only last by the list position. The key does not use the index of the mesh or of the material, which depend on how the file was written. Equal distances therefore give the same picture whichever way the list is ordered, and a rounding error of one unit in the distance cannot make two objects swap between frames. The choice is stored in the scene document as the optional key `"translucency"` (`"stable"` or `"weighted"`), written only when it is not the default; the document version is **not** raised, an older program ignores the key and sorts as before, and an unknown or wrongly typed value is ignored.

**Weighted blended.** The third entry draws all parts below 0.98 alpha in one pass with the depth test on and the depth write off, into two 16 bit float targets of the size of the picture (colour times alpha times a weight, and the logarithm of one minus alpha, both added with `ONE, ONE`, which GL 3.3 allows for every attachment), then one pass over the picture divides, takes the coverage `1 - exp(sum)` and blends the result over the opaque picture with the blend function of the solid or of the transparent background, so alpha stays premultiplied. The weight is `alpha * clamp(0.03 / (1e-5 + d^4), 0.01, 1000)` with `d` the eye depth between near and far, so near surfaces count more. It needs no sorting, it does not depend on the order of the list, and it never has a hard flip between two frames. It is an **approximation**: the colour of a far bright object seen through a near dim one is only roughly right, and two surfaces with the same depth and alpha mix evenly whichever is really in front. The coverage (how much of the background shows) is exact. The targets take 10 bytes per pixel (19.8 MiB at 1920 x 1080 for one surface), are created when the first scene with this choice draws, and are freed after 180 frames without one. When the card refuses the targets (incomplete framebuffer) the log says `3D weighted blending is not available on this graphics card`, the scene is drawn with the stable order from then on and the check in the self test says `used stable`.

**Depth range.** The scene camera uses near = max(0.02 times its distance, 0.001) and far = distance + radius times (8 + Move). The 24 bit depth buffer has a step that grows with the square of the eye depth (`depthResolution` in `src/core/spatial_depth.hpp`); the function `sceneDepthPlanes` in `src/scene3d/scene_world.hpp` is the one place that holds these numbers, so the renderer and the tests use the same. Over a grid of 75 combinations of distance, radius and Move the test measures that the step at the centre of the scene is at most 3.0e-06 of the camera distance and the step at the far side of the scene at most 6.6e-05 of the radius; at the far plane of a close camera with a large Move one step is up to 2.4 percent of the distance of that plane, which is information and not something the renderer relies on. Two opaque planes that are less than one step apart cannot be told apart by any depth buffer. In the software test two planes 0.29 steps apart at 3 metres let the far one show through on every pixel (2,052 of 2,052), and from 0.9 steps up none did, at 0.4, 1 and 3 metres, up to a gap of 0.1 metre; a gap of 4 steps or more is asserted. Mask edges and the halo of translucent textures were measured at five and four camera distances (below).

**What was measured (Linux, 2 cores, virtual display, software OpenGL `llvmpipe (LLVM 20.1.2, 256 bits)`; nothing here is a graphics card).**
- **Sort order without OpenGL (`nvj_translucent_order_tests`, 108 checks).** The sorted mode is the old order in 3,000 random sets. The stable order is the same for every list order of six objects (720 orders) and for 400 random sets shuffled 20 times each, and it does not change when 500 random sets get up to 3 units of rounding noise (ulps) on every coordinate. A camera orbit with a dolly gives 54 order changes in the stable order: 40 are real crossings of two distances and 14 are a pair entering or leaving the tolerance band; none happened inside the band and none reversed within 2 frames (the sorted mode also has 54 changes on that path, with ties decided by the list). A camera that turns on the spot changes the stable order 0 times and the sorted mode, whose key follows the line from the camera to the scene centre, 54 times.
- **Crossing planes in the renderer.** Two planes crossing at the same distance: the sorted mode differs by 50 of 255 between the two list orders, the stable mode by 0 and the weighted mode by 1 (the rounding of 16 bit adds). The stable picture is one of the two fixed orders on the whole overlap of 11,940 pixels (0.75 from the first, 49.75 from the other). Three planes at three distances give one picture in all six list orders (stable 0, weighted 1).
- **Weighted blending against a CPU model.** The picture is within 1.30 of 255 (mean 0.07, 9,927 pixels with two or more layers) of the formula above computed in double on the processor, over an opaque plane within 1.00, and over a background colour within 1.65 with alpha 255. Against the exact order the weighted picture is off by up to 16.5 (mean 0.93) where layers overlap; the sorted picture is off by 0.96 (mean 0.07). Computed on the processor for 4,000 random sets of two to six layers (random colours, alpha 0.05 to 0.95, random depths) the colour of the weighted formula differs from the exact order by a mean of 0.13 and at most 0.85 on a scale where white is 1, which is large and is why this is an optional approximation; for a layer with alpha 0.97 near the camera in front of one far away it is at most 0.026. The coverage equals the exact one within 6e-08 and the list order changes nothing.
- **Depth.** Two opaque planes at least 4 steps apart never show the far one, at 3 distances and 7 gaps (smallest asserted gap 8.95 steps); 21 combinations were measured, 20 had no leaked pixel and one (0.29 steps) leaked 2,052 of 2,052.
- **Mask and halo over distance.** A gradient with a cutoff of 0.5 shows 49.6, 50.0, 50.0, 50.0 and 50.0 percent at 0.5, 1, 2, 4 and 8 metres (widths 256 to 20 pixels) with no soft pixel; the checker texture shows 50.0 percent at all five. The darkest edge pixel of a translucent texture keeps 99.1, 99.1, 99.9 and 99.6 percent of the inside brightness at 0.5, 1, 2 and 4 metres (8,514, 2,944, 296 and 320 edge pixels), so no black halo appears at any of them.
- **Stage simulator, additive passes (`--stagesim-selftest`, checks beginning with `draw order:`).** Three overlapping projectors with the outputs in all six list orders and in the three depth orders (18 pictures): the largest difference between orders is 0 of 255 in each mode, and the picture equals the CPU sum with its clamp at 255 on 55,694 pixels with 0 differing (167,082 compared in three modes); 3,090 pixels saturate at 255 in the three modes together, so the clamp is part of what is compared.
- **Old pictures.** The seven built-in scenes with the default settings are the same pictures as in 0.109.0 (the hashes of 7 of 7 agree on this renderer); the stage regression pictures `wall_grid`, `pillar_two_projectors`, `platforms_led` and `far_orbit` have the same hashes as before.
- **Checks.** `nvj_translucent_order_tests` 108 checks, 0 failed; `NyrexVJ --scene-selftest tests/data/models` 182 checks, 0 failed (163 before, 19 new `translucency:`); `NyrexVJ --stagesim-selftest` 246 checks, 0 failed (220 before, 26 new `draw order:`). Only these parts of the self tests were run for this change.

**What the numbers do not say.** A graphics card rounds blends and depth differently, may give fewer depth bits, and may refuse the float targets; Windows, a real projector, an LED processor and a person looking at the weighted mode were not part of any run. The weighted mode is an approximation by design and was only compared with a formula and with the exact order, not judged by eye on a scene with many layers.

**What to measure on real hardware (nothing is measured).** The protocol is [docs/templates/3d-transparency-gpu-log.md](templates/3d-transparency-gpu-log.md) and the manual tests `M-TRANS-1` to `M-TRANS-4`, every step of which says "not run".
1. Run `NyrexVJ --scene-selftest tests/data/models --bench-out new.json` and read the group `translucency:` and the block `translucency` of the report; note the log line about the float targets.
2. Look at crossing planes with the three entries of Translucent objects while the camera moves and the objects are reordered in the list.
3. Place pairs of planes a few millimetres apart and look from 0.4, 1 and 3 metres for the far plane showing through; look at Mask edges and translucent textures over a light and a dark background.
4. In the Stage simulator reorder the outputs and switch the depth orders; look at the output window with and without a depth buffer.

## Glass and material shaders (0.135.0)

[ADR 0170](adr/0170-3d-material-shaders-glass-refraction-and-the-picture-behind-a-layer.md). An object in the Clip Creator has a **Material type**: Standard PBR (as before; for a model the entry is Original glTF material), **Glass refraction** or **Custom GLSL**. A scene where every object keeps the standard type draws the same picture as 0.134.0.

**Glass refraction** bends and splits the picture of the layers below the layer of the scene. Its values: Index of refraction (1.0 to 2.4), Refraction strength (0 to 2), Dispersion (0 to 1, red, green and blue bend by a different amount), Edge reflection (the sky by Fresnel), Tint, Transmission and Frost (a blur of the picture behind). Four presets set them at once: Clear Glass, Crystal Prism, Rainbow Dispersion and Frosted Glass. The glass reads the layers below as they look before its own layer is mixed in, and the opaque parts of its own scene, then adds the sky at the edges. It needs a transparent scene background to show the layers below; with a coloured background the Clip Creator says so and the glass shows only its own scene.

**Custom GLSL** runs a material shader from the shaders folder, with its sliders and colours under the material. The format is in [SHADERS.md](SHADERS.md#3d-material-shaders-01350); the glass is written in the same format.

**Models.** A model keeps its glTF materials unless its object gets another type. Material slot chooses all slots or one (slot 1 is the first material of the file); an override is stored on the object, so one file used twice can have glass on one copy and its own materials on the other. A slot the file does not have gives a warning and every slot gets the material. Add, Glass prism model (example .glb) writes a small prism `glass_prism.glb` into the models folder and gives it Crystal Prism.

**Presets.** Save as preset stores the type, the glass values, the shader and its values under a name in `material_presets.json` in the user data folder (format `nyrexvj-material-presets`, version 1); Saved presets puts one on the selected object. Since 0.136.0 the Presets tab of the Browser lists them too, under 3D material presets, together with the four glass presets: a click puts the preset on every object selected in the open Clip Creator as one undo step, and a saved preset can be deleted there. With the Clip Creator closed or nothing selected the list is greyed out and changes nothing.

**Music.** The audio rows of an object have six new targets: Glass refraction, Glass dispersion, Edge reflection, Tint strength, and Shader value A and B (the first two params of a custom shader). The layer has two controls under Glass, Glass refraction and Glass dispersion (0 to 2, 1 leaves the material as it is), which MIDI, OSC, DMX, the timeline and presets can move as `layer/N/glass-refraction` and `layer/N/glass-dispersion`. They are not shared over the network show sync.

**Order of the values.** Each frame a glass value is worked out in one place, the draw of the object: the value of the material (typed in, from a preset or from the file), plus the sum of the audio rows of the object for that target (the audio bands are smoothed by Smoothing in the Audio panel), then times the layer control for refraction and dispersion, then clamped to its range (refraction 0 to 4 after the layer control, dispersion, edge reflection and frost 0 to 1, tint strength 0 to 2). Shader value A and B add to the first two params of a custom shader, scaled to the range of the param. The layer controls are ordinary controls: MIDI, OSC, DMX, the timeline and presets write them the same way as the other layer controls, with the same rules for who wins. Nothing else writes material values during the show, so there is no second modulation path. The values of a material go to the shader once per object and frame as one array of 8 values.

**Built-in scene.** Glass Prism Mesh: a hexagonal prism with Crystal Prism and an icosphere with Rainbow Dispersion on a transparent background, Bass on the dispersion and the beat on the refraction. Put a video on the layer below and the scene on the layer above.

**Draw order.** Opaque and Mask parts first; then, only when the scene has a material that reads the picture behind it, one copy of the picture drawn so far (`glBlitFramebuffer` of the colour, RGBA8, 8.3 MB at 1920 x 1080 per scene surface, freed with the surface); then glass and custom materials far to near (depth write on, except for `blend: alpha`); then the blended parts as in 0.111.0. The picture of the layers below is not copied: the layer reads the texture the composition already has (the accumulation, the bus or the inside of a group).

**Document.** The material of an object gets the optional keys `shading` (`standard`, `glass`, `custom`), `glass` (`ior`, `refraction`, `dispersion`, `fresnel`, `tint`, `transmission`, `blur`), `shader` (a file name in the shaders folder), `values` (name to four numbers) and `slot`. A document that uses them, or one of the six new audio targets, is written as version 6; other documents keep the version they had before, so older programs refuse only scenes that use the new materials. A `.nyxclip` pack carries the shader files under `assets/shaders/`; a file in the shaders folder wins over the one in the pack. An unknown `shading` value is read as standard with a note.

**Limits (screen space).** The glass bends a picture of the screen, not the world behind it:
- It sees the layers below in the composition. Inside a group it sees only the layers of the group, on a bus only the layers of the bus.
- Objects of other layers in the same shared 3D world are not seen through the glass, and two glass objects do not see each other; a blended object behind the glass is hidden by it.
- The picture behind is mapped as if the layer fills the composition; a moved, scaled or cropped layer shows the picture behind at a slightly wrong place.
- The layer needs the blend mode Normal to look right; other blend modes mix the glass, which already holds the picture behind, with that picture again.
- A ray that bends off the screen takes the colour at the edge; back faces, thin meshes and the inside of closed objects are not traced, one surface bends once.
- On the linear compositing path the picture behind is converted back for the glass; this path was not looked at.

**What was measured (Linux, 2 cores, virtual display, software OpenGL; nothing here is a graphics card).**
- `nvj_material_tests` 136 checks, 0 failed.
- `NyrexVJ --scene-selftest tests/data/models`, 17 new checks beginning with `materials:`, 0 failed: a glass object over stripes differs from the same object with Refraction strength 0 by a mean of 86 of 255 where it covers the stripes; with refraction 0, dispersion 0, transmission 1 and no edge reflection it passes the picture through within 0.00; dispersion changes the picture by 16.7; the rim shader draws; a broken shader falls back to the standard material with the line in the message; a later broken edit keeps the last working version; a glTF override on one copy of a model leaves the other copy unchanged; the built-in scene draws 2 glass objects.
- `NyrexVJ --interface-uitest` section `materials`, 9 checks (5 more in 0.136.0: a glass preset and a saved preset from the Browser reach the selected object with one undo step, nothing happens with the Clip Creator closed, and no item of the Clip Creator shares an ID while a glass and a custom material are shown): a video below and Glass Prism Mesh above in the real program; the centre of the prism differs from the picture below by 40.2, a corner without glass by 0.0, and moving the two layer controls changes the prism by 32.2 (26.6 and 21.5 in an earlier run at another moment of the video).
- Not measured: a graphics card, Windows, macOS, frame times with glass, the linear compositing path, groups, buses, moved layers, and a person looking at it on a projector.

## The look of a scene: smooth edges, glow, fog, spotlights, shadows, beams, pictures and text (0.137.0)

[ADR 0172](adr/0172-scene-light-smooth-edges-glow-fog-spotlights-shadows-beams-pictures-and-3d-text.md). Everything here is off in scenes that were saved before, and such a scene draws the same bytes as before. A new scene in the Clip Creator starts with smooth edges 4x, glow, a shadow of its light and a black fog.

**Two paths.** `SceneRenderer::draw` decides per frame (`chooseLook`):

| Path | When | Where it draws |
| --- | --- | --- |
| Plain | nothing new is used | the old shaders, straight into the layer picture |
| Extended shaders | fog, visible sky, shadows, spotlights, more than four lights or pictures | the same place, with the shaders that know these things |
| Stage | smooth edges | a multisampled target in the format of the layer picture, then a resolve blit |
| Stage with scene light | glow or light beams | a 16 bit float target (multisampled or not) with the light after the exposure and before the tone curve, then beams, glow and the tone curve per sample |

The parts are in `scene_shaders.*` (all GLSL), `scene_targets.*` (targets and their sizes), `scene_shadows.*` (shadow maps), `scene_post.*` (glow, beams, tone curve, depth picture) and `scene_look.*` in `src/scene3d` (the values and all formulas without OpenGL, covered by `nvj_scene_look_tests`).

**Smooth edges.** 2, 4 or 8 samples, limited by what the driver gives for colour and depth textures and by 320 MiB for one stage. Mask materials use alpha to coverage, so cut-out edges get smooth too. Weighted transparency uses multisampled float targets, the copy for glass is a resolved picture. With a transparent background the edge pixels are premultiplied.

**Glow.** Light above Threshold (soft knee of a quarter of the threshold) goes through up to 7 halved pictures and back and is added before the tone curve. Radius mixes the wide levels in. LED walls, glass, own shaders, the plain background and classic shading carry a weight that keeps their display values from glowing on their own; an LED wall with Brightness above 1 glows by the part above 1.

**Fog.** `1 - exp(-density * way through the fog)`, with start, density and height in radii of the scene and the height measured from the lowest point of the geometry. The colour is a display value, so the background and far things end exactly in it. With a transparent background only objects get fog. **Sky as background** draws the analytic sky behind the scene, with fog in front of it; fog without a height covers a visible sky only near the horizon, as if it were as high as the radius of the scene, otherwise it would hide the sky completely.

**Lights.** Up to 8 (4 before). A spotlight has a position, a target, an angle (4 to 150 degrees), a softness, an intensity that falls with the square of the distance, a shadow switch and a beam. **Shadows** come from the first directional light and the first two spotlights with the switch on: one depth array per scene, 512 to 4096 texels, a tent filter of 5 x 5 (3 x 3 when reduced), polygon offset, an offset along the normal that follows the width of the filter, and depth clamping. Softness is a width in the map and not in texels, so it looks the same at every resolution; a wide edge is drawn with a smaller map. Glass, see-through and wireframe objects cast none. More than 4,000,000 triangles for all maps of a frame are not drawn into the shadows. A **light beam** is marched in half resolution through the cone of the light (24 steps, fewer when reduced), with the shadow map of the light, at most four per scene.

**Pictures on objects.** The material of an object names a source: the layers below, or a clip that is not a 3D scene, a sequence, a stack or a sound. `Engine::prepareScene` (`scene_pictures_engine.cpp`) draws every source into its own picture with mip levels (at most 1920 x 1080, at most 12 at a time, freed after 180 frames) before the scene is drawn. The layers below are the composition so far, the same picture glass gets. A clip that is a route is only allowed when its layer lies below, and the routing plan then renders that layer even when it is hidden. A video that plays in a layer is not driven twice, the wall shows the frame of the layer. A missing source is black, and the clip window and the Clip Creator name the reason. Thumbnails and the preview use a test pattern for the layers below.

The shape of the surface is measured per pixel from the derivatives of position and texture coordinates, so Fit and Fill are right on a stretched cube, on a cylinder and on a model with even texture coordinates. Spheres, tori, cones and capsules have fixed values and get texture coordinates without a seam when they show a picture. The middle of the picture faces the front (positive Z) on every round shape. An object that is shown as an LED wall has no colour of its own and almost no reflection, so its black is black and its colours are those of the picture; the music target Glow makes it brighter. A model without texture coordinates gets some from its bounding box.

**3D text.** `src/scene3d/text_mesh.*` turns the outlines of the font (`FontFace::outline`, with the same checks as the text clips) into a mesh: contours are cleaned, holes are found by their direction and joined to the outside, an own ear clipping fills the faces, walls follow with split normals at corners above about 35 degrees, and the bevel runs outwards in three steps, limited to 45 percent of the free space. Limits: 1,000 bytes of text, 256 letters, 20 lines, 200,000 triangles (80,000 for live text); up to 24 letters curves are finer, above 80 letters curves and bevels get coarser. Text with live values is a `SceneText` of the scene: `SceneTexts` expands it every frame, builds a new mesh on a worker only when the text changed (at most about 30 times a second) and swaps it in on the render thread. An offline render waits for it.

**Motions, wireframe, depth.** A motion can count turns per beat instead of per second. A material can be drawn as a wireframe, with the line width the driver allows. Depth effects on a layer that shows a 3D scene get the real depth of the scene (near is 1, the far side 0.1, empty 0) as long as neither the clip nor the layer is moved, scaled or turned.

**Controls.** `layer/N/scene-light`, `scene-sky`, `scene-beams`, `scene-fog-height` (0 to 2, 1 is the scene), `scene-glow`, `scene-fog` (minus 1 to 1, 0 is the scene; above 0 adds glow or fog also to scenes and models without it), `scene-fog-start` (minus 3 to 3), `scene-fog-color` (0 to 1, towards color A of the layer) and `scene-sky-background` (0 to 1, fades the sky in as the background of a scene that does not show it). They are in the clip window under Light, glow and fog, are saved in presets when changed and are not shared over the network show sync.

**Cost and quality.** Settings, Performance, Render quality, **3D effects**: Automatic, Full quality, Reduced, Off. Automatic has five steps:

| Step | Samples at most | Shadow map at most | Shadow filter | Beam steps |
| --- | --- | --- | --- | --- |
| 0 | 8 | 4096 | 5 x 5 | 24 |
| 1 | 4 | 2048 | 5 x 5 | 18 |
| 2 (Reduced) | 2 | 1024 | 3 x 3 | 14 |
| 3 | off | 1024 | 3 x 3 | 10 |
| 4 | off | 512 | 3 x 3 | no beams |

It uses the same rule as the automatic layer resolution (above 92 percent of the budget for 20 frames down, below 60 percent for 180 frames up) and goes first; the layer resolution is only lowered when the last step is reached. **Smooth 3D edges** overrides the choice of the scenes, also for models and built-in scenes. An offline render always draws step 0. The targets, shadow maps and pictures count in the graphics memory estimate.

**Shared worlds.** The owner decides edges, light target, fog, sky, glow, lights, shadows and beams. Members draw into the same stage, get the shadows and the fog, and cast no shadows of their own.

**Files.** The scene document has the optional keys `look` (`fog`, `glow`, `shadows`, `sky`, `antialias`), `type: "spot"` with `target`, `angle` and `softness`, `shadow` and `beam` on lights, `picture` and `wireframe` in a material, `text` on an object of the kind `text` and `beats` on a motion. The version is 7 when a scene has a spotlight, more than four lights, a picture or a text, otherwise it stays as it was; older programs ignore the other new keys and draw the scene without them.

**Limits.** Point lights cast no shadows. Glass and own material shaders get fog but no shadows, and a material shader that moves vertices casts the shadow of the mesh as it was. A round shape shows a picture with a fixed aspect, so an uneven scale stretches it.

**Tested.** `nvj_scene_look_tests` and `nvj_text_mesh_tests` (all formulas and meshes without OpenGL), the group `look:` of `NyrexVJ --scene-selftest tests/data/models` (58 checks on pictures: edges, glow, fog, sky, shadows, spotlights, beams, glass, LED walls, all shapes, text, wireframe, depth, shared worlds, quality steps, memory) and the section `scene-stage` of `NyrexVJ --interface-uitest` in the real program. `NyrexVJ --scene-selftest look=FOLDER` runs only the group and writes its pictures into the folder. The 331 pictures that the self test made before this version are the same byte for byte. Everything on Linux with a software renderer; not on a graphics card, not on Windows, not on macOS and not next to VRChat.

## Decisions

ADR 0001 said to benchmark before committing. The decisions that followed are recorded in the ADRs and implemented in v0.9.0:

- A scene graph of our own: the scene runtime evaluates node motions, repeats, framing and audio bindings itself ([ADR 0004](adr/0004-scene-document-and-clip-pack.md)).
- Scene file and asset packaging: a JSON scene document inside a `.nyxclip` container with embedded `.glb` models and textures; a missing asset gives a warning and the rest of the scene still plays.
- Physically based shading with an analytic sky and up to four lights (eight since 0.137.0), next to the unchanged classic shading ([ADR 0005](adr/0005-pbr-shading.md)).
- The Clip Creator as a floating window with a live preview ([ADR 0006](adr/0006-clip-creator.md)).
- Unloading: a scene that is in no cell and was not used for 120 seconds releases its GPU memory and loads again on demand; the models folder is rescanned without a restart.
- glTF breadth (v0.9.0): materials and textures as listed above.
- 3D Engine 2.0 (v0.32.0): skinning, morph targets, blended transparency, Meshopt and Draco import and the limits above, see [ADR 0025](adr/0025-3d-engine-2.md). glTF lights and cameras are read but not applied (cameras can be chosen by hand since v0.69.0, lights since v0.137.0).
- Music on materials (v0.68.0): eight spectrum bands and the beat as new sources, six material targets, four rows, see [ADR 0062](adr/0062-audio-reactive-3d-materials-sources-and-targets-for-scene-bindings.md).
- Virtual camera (v0.69.0): roll, look-at offset, shot lengths and a glide between cameras, seven camera targets, three layer controls, model cameras as a choice, see [ADR 0063](adr/0063-virtual-camera-glide-roll-offsets-and-gltf-cameras-for-3d-scenes.md).
- Shared 3D scene (v0.70.0): a parent for objects, a model used twice is built once, shared worlds with one depth buffer across layers, culling, four layer controls, see [ADR 0064](adr/0064-shared-3d-scene-hierarchy-model-reuse-and-shared-worlds-across-layers.md).
- Geometry graphs (v0.71.0): an optional node graph that builds, changes and repeats a mesh once on the processor, cached, music through the shader, at most 1,024 instances, scene version 5 only when used, see [ADR 0065](adr/0065-procedural-geometry-graph-for-3d-scenes.md).
- Transparent background (v0.110.0): a scene can be drawn without a background (colour and alpha 0), with a background colour, a scene opacity and an opacity per object; premultiplied alpha through the whole chain, textures with partial alpha uploaded premultiplied for Mask and Blend materials, optional keys in the document and no version change, the old picture byte for byte as the default, see [ADR 0129](adr/0129-transparent-3d-scene-background-scene-and-object-opacity-and-the-alpha-convention.md) and [KI-67](KNOWN_ISSUES.md).
- Translucent surfaces (v0.111.0): a per-scene choice Translucent objects (Sorted per object as before, stable order that does not depend on the list, weighted blended without sorting, off by default), the table of the draw order and the blending of every path that draws 3D or additive light, the depth range checked at several camera distances, Mask and halo measured over distance, the additive passes of the Stage simulator compared with a CPU sum in every list order; nothing was run on a graphics card, see [ADR 0142](adr/0142-transparent-3d-surfaces-stable-order-weighted-blending-depth-range-and-draw-order-evidence.md) and [KNOWN_ISSUES.md](KNOWN_ISSUES.md) KI-13, KI-14, KI-40 and KI-67.

- Glass and material shaders (v0.135.0): Standard, Glass refraction and Custom GLSL per object, one material shader format for the built-in glass and files of one's own, the layers below as the picture behind without a copy, the opaque scene copied once only when needed, overrides on glTF models per slot, presets, six audio targets and two layer controls, document version 6 only when used; screen space only and nothing run on a graphics card, see [ADR 0170](adr/0170-3d-material-shaders-glass-refraction-and-the-picture-behind-a-layer.md) and [KNOWN_ISSUES.md](KNOWN_ISSUES.md) KI-74.
- The look of 0.137.0: smooth edges, glow, fog, a visible sky, spotlights, shadows, light beams, pictures on objects, 3D text, motions in beats, wireframe and the real depth for depth effects, all off in saved scenes, a target of its own only when a scene needs it, a cost ladder before the layer resolution, document version 7 only when used; nothing run on a graphics card, see [ADR 0172](adr/0172-scene-light-smooth-edges-glow-fog-spotlights-shadows-beams-pictures-and-3d-text.md) and [KNOWN_ISSUES.md](KNOWN_ISSUES.md) KI-75.

Still open: frame times on a real GPU. Run `NyrexVJ --bench-scene 4:300:"Torus Knot Mesh" --bench-out result.json` and the same with `Chrome Orbs Mesh` on the target PC and on a weaker one.
