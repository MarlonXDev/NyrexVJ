# DMX, VRSL strip and VRChat control

NyrexVJ can turn its own controls into stage lighting data. Three parts work independently of each other and are set up in Settings, Stage:

- **Art-Net output** sends DMX channels over the network, for example to HNode, QLC+ or a lighting console.
- **DMX strip in the video** draws the same channels as a row of grey blocks into the output picture, the way VRSL (VR Stage Lighting) reads DMX inside a video stream.
- **VRChat avatar parameters** send values to VRChat over OSC so an avatar or a world prop can follow the music or the beat.

The settings are saved in `settings.json` under `dmx` and `vrchat`.

## Channels

Every channel row has a universe (1 to 4), a channel (1 to 512), an optional 16 bit mode and a source:

- **Fixed** sends the value you set with the slider.
- Any other source is one of the modulation sources used everywhere in NyrexVJ: the audio bands Bass, Mid, High, Level and Kick, LFO 1 to 4, Macro 1 to 8, Beat and Bar. The two numbers set the value at source 0 and at source 1 (turn them around or tick Invert to reverse the direction). A macro therefore moves a light exactly like it moves an effect.
- 16 bit uses the chosen channel for the high byte and the next channel for the low byte (not possible on channel 512).

Up to 128 channels can be set. Channels that are not used send 0.

## Art-Net

- Universe 1 to 4 of NyrexVJ are sent as Art-Net universes First universe, First universe + 1 and so on, inside the Net you pick (0 to 127). Only universes that have a channel are sent.
- Packets go out as ArtDmx (UDP port 6454 by default, 512 channels each) at the rate you choose (1 to 44 per second), with a running sequence number.
- The address is an IPv4 address or `localhost`. Unicast to one node is the safe choice; a broadcast address such as `2.255.255.255` also works because broadcasting is allowed on the socket.
- NyrexVJ only sends. It does not answer Art-Net polls, so a node that needs a poll reply to list a controller will not show it. The VRChat stage toolkit can send one ArtPoll of its own to the configured address when you press a button and read the replies, which is not the same as answering polls. Most receivers take ArtDmx sent to their address without that, but this was not tried with HNode.

## sACN and ArtSync

- Send sACN sends the same four universes as E1.31 data packets on UDP port 5568, at the Art-Net packet rate. Universe 1 of NyrexVJ goes out as First universe (1 to 63995), the next ones follow. Priority is 0 to 200, 100 by default. Each run picks a random CID.
- With Multicast on (the default) each universe goes to `239.255.hi.lo` of its universe number; with it off everything goes to one IPv4 address or `localhost`. One connected socket is kept per universe.
- Send ArtSync sends an ArtSync packet after the universes of each Art-Net frame, so receivers that support it latch all universes together.
- Packet layout is checked byte for byte in `tests/test_sacn.cpp`. Neither was tried with real lighting hardware.

## DMX strip in the video (VRSL)

With Draw the strip into the video switched on, the output picture (the one Spout, NDI, the preview and every output window carry) gets a strip of 120 x 13 blocks at its top or bottom edge. At 1920 x 1080 every block is 16 x 16 pixels and the strip is 1920 x 208 pixels. A block shows one channel as grey: value 0 is black, 255 is white. The strip covers the picture underneath, so keep that edge free in your visuals.

The Channel layout decides which block belongs to which channel:

- **Universes back to back (512 cells)**: cell number = (universe - 1) x 512 + channel - 1. Universe 4 only has room for 24 channels.
- **40 columns per universe (520 cells)**: every universe gets 40 columns of 13 blocks, so universe 1 is columns 1 to 40, universe 2 columns 41 to 80 and universe 3 columns 81 to 120 (universe 4 does not fit). This is the layout in which 13 channel fixtures (39 per universe) never cross a universe border. It is an assumption, not confirmed.

In both layouts cells run down a column first: cell 0 is column 1 row 1, cell 1 is column 1 row 2, cell 13 is column 2 row 1. The Channels list shows the column / row of each channel.

**Not verified.** The 120 x 13 grid, the value range and the 16 pixel blocks come from the public VRSL description. The exact channel to block order (and how a real VRSL world numbers the universes) is taken from third party documentation and has not been compared with a real VRSL world or with the output of HNode. Do not rely on it on a show before you have checked it:

1. Set the same Art-Net universe in HNode and NyrexVJ.
2. Run the Chase test pattern in NyrexVJ with the strip on, and in HNode send a single channel that you step through.
3. Compare where the lit block appears for the same channel. If the order differs, use the other Channel layout, and if both differ please open an issue with a screenshot of both strips so the mapping can be fixed.

The proven route stays: NyrexVJ sends Art-Net to HNode and HNode builds the strip. The built-in strip is for setups where you want one video stream that already carries the light data.

Things to know about the video route:

- The strip has to survive video compression. Big 16 pixel blocks and the centre of each block are what make this work, but a heavily compressed stream shifts grey values slightly. Keep the bitrate high.
- To use only the strip in OBS, crop the Spout capture so that just the strip stays, for example crop the bottom 872 pixels of a 1920 x 1080 picture when the strip is at the top.
- No gamma correction is applied. The block value equals the DMX value divided by 255 in the output picture.
- The RGB mode (three universes in the red, green and blue of one block) and the vertical strip are not built.

## VRChat avatar parameters

VRChat listens for OSC on port 9000 of the machine it runs on (address 127.0.0.1 when NyrexVJ runs on the same PC). Turn OSC on in the VRChat action menu (Options, OSC, Enabled). Every row sends one parameter as `/avatar/parameters/<name>`:

- **Float** sends 0 to 1.
- **Int** sends 0 to 255 (the 0 to 1 value times 255, rounded).
- **Bool** sends true when the value is 0.5 or higher.

The name must exist as a parameter of the avatar (letters, digits, `_`, `-` and `.`, at most 64 characters, no duplicates), otherwise VRChat ignores it. Values are sent when they change and once per second as a refresh. Up to 32 parameters can be set. VRChat decides which parameters of an avatar may be driven and how they are synced, that is outside NyrexVJ.

## Test patterns

Off, All 255, Ramp (0 to 255 over the 512 channels of every universe) and Chase (one channel after the other in universe 1) replace the channels on Art-Net and in the strip, to check the cabling and the strip layout. They are not saved, and are off at every start. The VRChat stage toolkit (below) adds three more: Single channel (one channel of one universe at a value), Sector (the 13 blocks of one column) and Strip corners (the four corner blocks). While a pattern runs, all four universes are sent when Art-Net is on.

## VRChat stage toolkit

Output, VRChat stage toolkit... (or the button in Settings, Stage) opens a window with five tabs. It is closed at the start and while it is closed it opens no socket and does no work. It does not contain a second DMX or OSC engine: the sender is the one described above, and the toolkit reads its state. See [ADR 0069](adr/0069-vrchat-stage-toolkit-on-existing-dmx-and-osc.md).

- **Overview.** What Art-Net, the strip and VRChat are doing (address, packets per second, errors), a table of the four universes with their Art-Net universe numbers, a list of checks (two rows on one channel, a 16 bit row that also writes the next channel, a channel that has no block in the strip with the chosen layout, a broadcast address, an unusual port, VRChat output with no parameters, a universe that the LED pixel mapper also writes, a strip that does not fit the output width, a running test pattern) and a table of the VRChat parameters with the value each would send. The parameter table uses the same functions as the sender, so it shows the number that goes on the wire.
- **Strip.** The strip as the program computes it from your rows, in both channel layouts, 120 x 13 blocks, with the rows outlined, a line where the next universe starts and a tooltip per block (block, universe and channel, value, row).
- **Test patterns.** The patterns above with their settings, and for every setting the block where the program expects it in both layouts. This is the way to compare with HNode: send the same channel from HNode and see whether the same block lights up.
- **Connection.** Only on a button press. One ArtPoll to the configured Art-Net address (never to a broadcast address, at most once every two seconds, three seconds of waiting, at most 16 nodes shown) with the node name, address and the universes it reports for output, and whether it lists the universes you use. A listener for what VRChat sends back (port 9001 by default, 5 to 60 seconds, localhost only unless you tick Also accept from other computers) that shows the avatar id and the parameter addresses it saw. One OSC test value to the VRChat address for a name you pick. VRChat only reports values that changed and only one program can listen on port 9001, so a name that is not seen is not proof that it was refused.
- **Profiles.** A profile keeps the channel rows, the strip layout, the Art-Net net, first universe and rate and the VRChat parameters and rate under a name (up to 32, `stageprofiles.json`, version 1, strict reader, atomic save, a `.damaged` copy when the file cannot be read, written only after an edit and loaded only when the window is first opened). Addresses and ports are kept only when you tick it. Applying a profile never switches Art-Net, the strip or VRChat on, and switches a sender off when the profile carries a different address or port. Export and import use a file with one profile; importing adds it under a free name and does not apply it.

Nothing in the toolkit sends on its own: Art-Net and OSC are sent by the existing outputs only when you switched them on in Settings, Stage.

## DMX input as control mapping

A fourth part receives Art-Net and turns DMX channels into controls, so a lighting desk, a DMX fader box or QLC+ can move NyrexVJ the way a MIDI controller does (Settings, Control, DMX input). It is separate from the output above: it has its own socket and its own list, uses none of the channel rows, and sends nothing back. It is off at the start.

- **What it reads.** ArtDmx packets (OpCode 0x5000, protocol version 14 or higher, a data length of 2 to 512 bytes). Anything else on the port is counted as an other packet and ignored. A packet is never answered, so the input does not appear in an Art-Net node list.
- **Where it listens.** Port 6454 at the start (1 to 65535), bound to this computer only. Accept packets from other computers binds it to all network interfaces and the window warns that anyone on the network can then control NyrexVJ. The port is opened exclusively, so a program that already holds it (QLC+ on the same port, for example) makes the window show that the port may be in use, and the input stays closed.
- **Mappings.** A mapping is a universe (the flat Art-Net number 0 to 32767), a channel (1 to 512), a control (any control id that MIDI and OSC use), a range (the file keeps a low and a high, each 0 to 1, and the window offers Invert, which swaps them) and an optional 16 bit mode that uses the channel for the high byte and the next channel for the low byte. Up to 256 mappings. Add DMX mapping picks a control and then waits for you to move a fader (Learn takes the first channel that moves by at least 6 steps, in up to 16 universes at once); Add by number takes the numbers you type.
- **A control stays where it is.** The first packet of a universe only records the values. A control is written when its channel changes after that, so starting NyrexVJ or the desk never makes the picture jump to a fader position.
- **Overlaps.** Two mappings may not overlap channels unless they cover exactly the same channels (a 16 bit mapping uses two). Adding one that overlaps, or the same channel for the same control again, is refused with the reason, and a file that contains overlapping mappings keeps the first one and blocks the later ones; the window lists them as errors. The same channel for two controls, one control on two channels and a control that a MIDI mapping also drives are warnings, because they work but fight each other.
- **Loop protection.** When an enabled Art-Net output (the channel rows or the pixel mapper) sends to this computer (`localhost`, `127.x.x.x`, `0.0.0.0`) on the port that the input listens on, NyrexVJ would control itself. The input then does not open, and the window names the output. A broadcast address (`x.x.x.255`) to that port is only a warning, and only when remote packets are accepted.
- **Saving.** The list is saved in `dmxinput.json` in the data folder (format `nyrexvj-dmx-input`, version 1) a moment after a change. A file larger than 256 KiB or one that cannot be read is kept as `dmxinput.json.damaged` and the list starts empty. A mapping that is not valid is skipped and counted in the window. The settings keys are `dmxInEnabled`, `dmxInPort` and `dmxInAllowRemote`, each written only when it differs from the default.
- **Not tested:** a real lighting desk, a real Art-Net node or QLC+ sending to this port, and several computers on one network. Tested with ArtDmx packets over loopback UDP (`nvj_dmx_input_tests`, 255 checks) and the settings window (`--interface-uitest`).

## LED pixel mapping

A second, separate part sends the finished output picture to LED matrices, strips and single lights as Art-Net colours (Output, Pixel mapping...). It is off at the start and does not use the channel rows, the strip in the video or the VRChat parameters; see [ADR 0067](adr/0067-fixture-and-led-pixel-mapper-on-top-of-art-net.md) and the manual.

- It uses the same socket class and the same ArtDmx packet as the channel rows, with its own socket, address (127.0.0.1 and port 6454 at the start), sequence numbers per universe and rate (1 to 44, lowered so that no more than 1,500 packets per second go out).
- Universes are the flat Art-Net numbers 0 to 32767. The Net field of the Stage settings is not used by the mapper. Up to 64 universes, 64 fixtures and 8,192 pixels (16 fixtures before 0.131.0).
- With the same address and port, a universe that the channel rows and the mapper both use gets two writers. The window lists this as a check.
- Whole pixels per universe is the default: 170 RGB pixels or 128 RGBW pixels fill a universe, and the next pixel starts the next universe.
- Leaving Live, closing the program or removing a universe from the layout sends two frames of zeros to the universes concerned.
- **Fixture types.** A fixture no longer has a fixed colour order. It has a type that says what every channel of one pixel does: red, green, blue, white, a single intensity channel, a fixed value or off. A type has 1 to 16 channels and needs at least one channel that carries the picture. Twelve types are built in and cannot be changed or removed: RGB, RBG, GRB, GBR, BRG, BGR, RGBW, GRBW, Dimmer RGB, RGB Dimmer, RGBW Dimmer and Dimmer. Your own types live in the layout (up to 32 per layout) and in the library file `fixtures.json` (up to 128, format `nyrexvj-fixtures`, version 1), which is only read when the window opens and only written when you press a button. A fixture that names a type that does not exist is an error and is left out, the others still send. A type with an intensity channel gets its colour scaled to the brightest channel and the rest in the intensity channel, so a dimmer plus RGB par shows the same colour as the plain RGB one. Fixed and Off channels count for the patch and the packet size but not for the power limit or for the lit pixel count.
- **Old layouts.** The earlier `order` key is still read and written for every fixture. A layout without own types is written as version 1 as before, and a program older than 0.89.0 reads it and ignores the new `personality` key, so an older program patches such a fixture by its colour order. The version number is 2 only when a layout has its own types, and an older program refuses that file and keeps it as `pixelmap.json.damaged`.
- **Patch check.** The checks of the layout are the ones that existed (too many pixels or universes, a patch past universe 32767, channels two fixtures share, DMX rows on the same universe) plus a fixture whose type does not exist, which is an error. Patch one after the other puts every picked fixture on channel 1 of its own universe, in the order of the list, counting from a First universe that you choose, and the checks run again at once.
- **Points, snapping and many fixtures.** A fixture of the kind points has a point editor: drag a point, drag a box to pick several, double click to add one, Delete to remove, Ctrl+A to pick all, arrow keys to nudge. Snap to the grid offers 1/4, 1/8, 1/16, 1/32 and 1/64 of the picture or Off (the choice belongs to the window and is not saved), a drag keeps the shape of a picked group and snaps the point you grabbed. Picked points can be moved, snapped, mirrored, turned, scaled, aligned, spread evenly, duplicated, deleted or have their order reversed. In the fixture list, Ctrl+click picks several fixtures. Edit the picked fixtures together then sends or stops them, sets their group, brightness and type, moves them (Left, Right, Up, Down), snaps them to the grid and patches them one after the other.
- **Not built:** a second pixel engine (the fixtures still read the same small picture and write the same ArtDmx packets), sACN, a library of moving lights, and a fixture whose channels do not come from the picture (pan, tilt, gobo).
- Not tested: a real LED controller, a real Art-Net node, HNode, QLC+, the power draw of a real panel. Tested with a UDP receiver on the same computer (`nvj_pixelmap_tests`, `NyrexVJ --pixelmap-selftest`, `scripts/test_pixel_mapping.py`).
- **The VRSL channel mapping above is still not verified.** The pixel mapper does not write the VRSL strip and says nothing about how a real VRSL world numbers universes and blocks.

## Tested and not tested

- Tested automatically: the value mapping, the Art-Net packet bytes, the strip layout and the settings (`nvj_stage_tests`), real UDP delivery of Art-Net and OSC over loopback, and the rendered strip (block position, size and value) on Linux with software OpenGL.
- Tested automatically for the toolkit: the channel report and the checks, the profiles and their JSON (`nvj_stagetool_tests`), the real ArtDmx and OSC delivery, an ArtPoll answered by a simulated node on the same computer, the listener fed by a simulated VRChat, the profile store and what happens when nothing is switched on (`NyrexVJ --stagetool-selftest`), and the window itself (`--interface-uitest`).
- Not tested: a real Art-Net node, HNode, QLC+, a real VRSL world, VRChat itself, the strip after video compression and a long run next to VRChat (`M-VST-1` in the hardware matrix).
- Tested automatically for the DMX input: the parser, the bank, the mappings, learn, the overlap and loop checks and the file (`nvj_dmx_input_tests`), real ArtDmx over loopback UDP, and the Control page of the settings with a mapping that moves a control (`--interface-uitest`). Not tested: a real lighting desk, a real node or QLC+ as the sender, and several computers (`M-DIN-1`).
- Tested automatically for fixture types and editing: the built-in and own types, the library file, the bytes for dimmer, fixed and unused channels, the layout file, snapping, the point tools, the editing of many fixtures and the patch one after the other (`nvj_fixture_edit_tests`, `nvj_pixelmap_tests`), and the windows (`--interface-uitest`). Not tested: real lights with a dimmer or fixed channels, and the point editor with a mouse (`M-FXT-1`).

## Not built

sACN, input of anything but ArtDmx (no ArtPoll replies), more than 4 universes for the channel rows, BinaryStageFlight, RGB and vertical VRSL layouts (they are not added before the order of the blocks is checked against a real VRSL world), a gamma option, OSCQuery, discovery by broadcast, and a switch that hides the toolkit.
