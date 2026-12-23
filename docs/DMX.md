# DMX, VRSL strip and VRChat control

NyrexVJ can turn its own controls into stage lighting data and can take DMX from a light program. The parts work independently of each other and are set up in Settings, Stage:

- **Light** has a master and a blackout for the DMX light, separate from the picture.
- **Input from a light program** takes Art-Net or sACN and puts it into the strip, and on request into the outputs.

- **Art-Net output** sends DMX channels over the network, for example to HNode, QLC+ or a lighting console.
- **DMX strip in the video** draws the same channels as a row of grey blocks into the output picture, the way VRSL (VR Stage Lighting) reads DMX inside a video stream.
- **VRChat avatar parameters** send values to VRChat over OSC so an avatar can follow the music or the beat. VRChat passes OSC only to the avatar, not to a world.

The settings are saved in `settings.json` under `dmx` and `vrchat`.

## Channels

Every channel row has a universe (1 to 9), a channel (1 to 512), an optional 16 bit mode, a switch for the light master and a source:

- **Fixed** sends the value you set with the slider.
- Any other source is one of the modulation sources used everywhere in NyrexVJ: the audio bands, LFO 1 to 4, Macro 1 to 8, Beat and Bar, timecode, plugins, the person tracking, Mixxx, group sound, pitch, the crossfader and OSC 1 to 8 (0.136 and older only offered the first 20). The two numbers set the value at source 0 and at source 1 (turn them around or tick Invert to reverse the direction). A macro therefore moves a light exactly like it moves an effect.
- 16 bit uses the chosen channel for the high byte and the next channel for the low byte (not possible on channel 512).

Up to 128 channels can be set. Channels that are not used send 0.

## Light master and light blackout

- The light master (`dmx.lightLevel`, 0 to 1) scales every channel row that has M ticked, before a 16 bit value is split into two bytes. Rows without M (pan, tilt, color wheel) keep their value.
- The light blackout sets the same channels to 0. It is never saved.
- Blackout also turns the light off (`dmx.blackoutLight`) couples it to the blackout of the picture. It is on in new settings. In a settings file from 0.136 or older that uses the light (a channel row, Art-Net, sACN or the strip) it stays off, so an old show behaves as before.
- Test patterns ignore the light master but follow the blackout.
- Controls: `light/master` and `light/blackout`.

## Input from a light program

Settings, Stage, Input from a light program. A program such as Nyrex Magic DMX or QLC+ fills the strip without HNode in between.

- **Art-Net** uses the port and the remote switch of the DMX input in Settings, Control (`dmxInPort`, `dmxInAllowRemote`), because both parts share one socket (`DmxReceiver`). The port is opened exclusively. When another program holds it, the page says so and NyrexVJ tries again every two seconds.
- **sACN** listens on UDP port 5568 (shared with other sACN programs) and joins the multicast group of every universe it uses, on the chosen network card. Unicast to this computer arrives too. Packets with the preview flag, a start code other than 0 or the CID of NyrexVJ itself are ignored, old sequence numbers are dropped.
- **Several senders of one universe.** Up to four. The highest sACN priority wins, equal priorities (and all Art-Net senders) are merged by the highest value. A sender that is silent for 2.5 seconds drops out while another one still sends.
- **Universes.** First universe is the incoming number for universe 1 of the strip, the next ones follow. For each universe: Own channels, Input, or Highest value (of both, the default).
- **When the input stops** the last values stay, or the light fades out after the time you set. An sACN sender that ends its stream counts as stopped at once.
- **Channels of the light master** limits light master, light blackout and the fade to the channels that carry brightness, for example `1-24, 30` or `6/13` (channel 6 of every fixture with 13 channels). An empty field means all channels.
- **Also send the input to the outputs** is off at first. Then the Art-Net and sACN outputs carry the mixed universes, otherwise only the channel rows.
- An Art-Net output that sends to the input port of this computer would feed itself. The input then stays closed and the output is named.

## Art-Net

- Universe 1 to 9 of NyrexVJ are sent as Art-Net universes First universe, First universe + 1 and so on, counted from the Net you pick (0 to 127). Only universes that have a channel are sent.
- When a universe is no longer used, when the output is switched off or gets another address, and when the program ends, three packets with zeros go out for every universe that was sent.
- While this PC waits as a hot standby, neither Art-Net nor sACN is sent, and no packets with zeros go out either, see [Hot standby](SYNC.md#hot-standby-a-backup-pc).
- Packets go out as ArtDmx (UDP port 6454 by default, 512 channels each) at the rate you choose (1 to 44 per second), with a running sequence number.
- The address is an IPv4 address or `localhost`. Unicast to one node is the safe choice; a broadcast address such as `2.255.255.255` also works because broadcasting is allowed on the socket.
- The output does not answer Art-Net polls. The Art-Net input does: it answers with one ArtPollReply for up to four universes that share a net and sub-net, as output ports (it receives Art-Net), with a bind index and the address of the network card that faces the sender. The VRChat stage toolkit can send one ArtPoll of its own to the configured address when you press a button and read the replies, which is not the same as answering polls. Most receivers take ArtDmx sent to their address without that, but this was not tried with HNode.

## sACN and ArtSync

- Send sACN sends the same universes as E1.31 data packets on UDP port 5568, at the Art-Net packet rate. Universe 1 of NyrexVJ goes out as First universe (1 to 63999), the next ones follow. Priority is 0 to 200, 100 by default. Each run picks a random CID.
- With Multicast on (the default) each universe goes to `239.255.hi.lo` of its universe number; with it off everything goes to one IPv4 address or `localhost`. One connected socket is kept per universe. When a universe ends, one packet with zeros and three packets with the stream terminated flag are sent.
- Send ArtSync sends an ArtSync packet after the universes of each Art-Net frame, so receivers that support it latch all universes together.
- Packet layout is checked byte for byte in `tests/test_sacn.cpp`. Neither was tried with real lighting hardware.

## DMX strip in the video (VRSL)

With Draw the strip into the video switched on, the output picture (the one Spout, NDI, the preview and every output window carry) gets the VRSL strip. A block shows one channel as grey: value 0 is black, 255 is white. The strip covers the picture underneath, so keep that edge free in your visuals.

| Position | Blocks | At 1920 x 1080 | Room |
|---|---|---|---|
| Top or bottom edge | 120 x 13 | 1920 x 208 px, 16 px blocks | 3 universes |
| Left or right edge | 13 x 67 | 208 x 1072 px, 16 px blocks | universe 1 and channels 1 to 351 of universe 2 |

**Draw into** (since 0.137.0) chooses where the strip goes. *Composition* is the behaviour described above: every output, Spout, NDI and the recording carry it, and an output with slices, warp, a gamma or a brightness changes it like the rest of the picture. *Output 1 to 4 with mapping* draws the strip last on that one output, after slices, warp, masks and colour correction, at the size of the output, so its values stay exact; the composition and the other outputs stay free of it. NDI, Spout, the recording and the network output of that output carry the strip. Give that output 1920 x 1080 pixels (a virtual screen can have any size) and send it without scaling. The setting is `stripOutput` in the object `dmx` (0 for the composition, 1 to 4).

Size gives the two smaller strips that the camera of VRSL knows (1280 x 139 and 852 x 92, vertical 139 x 720 and 92 x 480, measured in a 1920 x 1080 picture). They can be shifted along their edge. A 1280 x 720 output with the full size gives 1280 x 139 as well.

### Order of the blocks

Every universe takes 40 columns of 13 blocks (520 blocks, the last 8 stay empty):

    block  = (universe - 1) * 520 + channel - 1
    column = block / 13, row = block % 13            (top and bottom edge)
    x = block % 13, y from the bottom = block / 13   (left and right edge)

This is what the public sources do: `ConvertToRawDMXChannel` in `VRSLDMX.cginc` of VRSL counts `channel + (universe - 1) * 512 + (universe - 1) * 8`, and the VRSL serializer of HNode moves every universe by 40 columns of 16 pixels. `tests/test_stage.cpp` compares the place of every channel with both formulas, for the horizontal, the vertical and the red, green and blue strip. Up to 0.136 the default was Universes back to back (512 blocks), which is only right for universe 1. Settings that were saved with it keep it, and the page shows a hint with the button Use 40 columns per universe.

VRSL reads a horizontal strip at the bottom edge and a vertical one at the right edge in its example worlds, HNode writes to the top edge by default. The world builder can move the camera, so ask or try with the pattern Strip corners.

### Nine universes in red, green and blue

Universes 1 to 3 go into the red, 4 to 6 into the green and 7 to 9 into the blue of the same blocks. This is the extended universe mode of VRSL (`_NineUniverseMode`) and the RGB grid mode of HNode.

### Channels that VRSL cannot read

The shader works out the universe again with `ceil(channel number / 512)` although a universe takes 520 numbers. The last channels of every third universe land in the wrong color group and cannot be read: universe 3 from 497, and with nine universes also universe 6 from 473 and universe 9 from 449. The page and the toolkit warn when a channel row or the input uses them.

### Things to know about the video route

- The strip has to survive video compression. Big blocks and the centre of each block are what make this work. Keep the bitrate high, and prefer the full size.
- To use only the strip in OBS, crop the Spout capture so that just the strip stays, for example crop the bottom 872 pixels of a 1920 x 1080 picture when the strip is at the top.
- The block value equals the DMX value divided by 255 in the output picture. HNode has a gamma switch because it writes into a linear texture that is converted on the way out, which gives the same picture.
- An output that does not take the master picture (Spout or NDI from a layer or a group) carries no strip. The brightness and gamma of an output window change a strip that is drawn into the composition. A strip that is drawn into this one output (Draw into) keeps its exact values.
- **Not tried:** a real VRSL world, HNode next to it, and the strip after the compression of a real stream.

## VRChat avatar parameters

VRChat listens for OSC on port 9000 of the machine it runs on (address 127.0.0.1 when NyrexVJ runs on the same PC). Turn OSC on in the VRChat action menu (Options, OSC, Enabled). Every row sends one parameter as `/avatar/parameters/<name>`:

- **Float** sends 0 to 1.
- **Int** sends 0 to 255 (the 0 to 1 value times 255, rounded).
- **Bool** sends true when the value is 0.5 or higher.

The name must exist as a parameter of the avatar (letters, digits, `_`, `-`, `.` and `/` inside the name, at most 64 characters, no duplicates), otherwise VRChat ignores it. Values are sent when they change and once per second as a refresh. Up to 32 parameters can be set. VRChat decides which parameters of an avatar may be driven and how they are synced, that is outside NyrexVJ.

### The title in the chatbox

Show the title in the VRChat chatbox (off at first) sends a text to `/chatbox/input` with the arguments text, true, false: VRChat shows it at once, without its keyboard and without a sound. Address and port are those of the parameters, and it works without any parameters and with Send to VRChat off.

- **Text:** a pattern of at most 400 bytes with the same words in braces as a text clip (`{title}`, `{dj}`, `{next}`, `{time}` and the others in `core/text_tokens`), at first `{title}`. When every known word in it is empty, nothing is shown, so `Now: {title}` does not leave a lonely "Now:".
- **Limits:** 144 UTF-16 units and 9 lines. A longer text is cut at a whole character: combining marks, joined emoji, skin tones and flags stay in one piece. Control codes are removed and spaces at both ends are trimmed.
- **Timing:** a text goes out when it changes, at most one message every 2 seconds, and again every 22 seconds, because VRChat hides it after about 30 seconds. An empty text is sent once and clears the chatbox. A packet that could not be sent is tried again after 2 seconds.
- **Off:** switching it off, another address and closing the program send one empty text. A PC that waits as a standby sends no text, and none is sent during an offline render.
- **Profiles** of the stage toolkit do not hold the switch and the text. A profile that changes the VRChat address switches the chatbox off, like Send to VRChat.

## Test patterns

Off, All 255, Ramp (0 to 255 over the 512 channels of every universe) and Chase (one channel after the other in universe 1) replace the channels on Art-Net and in the strip, to check the cabling and the strip layout. They are not saved, and are off at every start. The VRChat stage toolkit (below) adds three more: Single channel (one channel of one universe at a value), Sector (the 13 blocks of one column) and Strip corners (the four corner blocks). While a pattern runs, all nine universes are sent when Art-Net is on.

## VRChat stage toolkit

Output, VRChat stage toolkit... (or the button in Settings, Stage) opens a window with five tabs. It is closed at the start and while it is closed it opens no socket and does no work. It does not contain a second DMX or OSC engine: the sender is the one described above, and the toolkit reads its state. See [ADR 0069](adr/0069-vrchat-stage-toolkit-on-existing-dmx-and-osc.md).

- **Overview.** What Art-Net, the strip and VRChat are doing (address, packets per second, errors), a table of the universes with their Art-Net universe numbers, a list of checks (two rows on one channel, a 16 bit row that also writes the next channel, a channel that has no block in the strip with the chosen layout, a broadcast address, an unusual port, VRChat output with no parameters, a universe that the LED pixel mapper also writes, a strip that does not fit the output width, a running test pattern) and a table of the VRChat parameters with the value each would send. The parameter table uses the same functions as the sender, so it shows the number that goes on the wire.
- **Strip.** The strip as the program computes it from your rows, in the layout that is in use and in the other one, with the rows outlined, a line where the next universe starts and a tooltip per block (block, universe and channel, value, row).
- **Test patterns.** The patterns above with their settings, and for every setting the block where the program expects it in both layouts. This is the way to compare with HNode: send the same channel from HNode and see whether the same block lights up.
- **Connection.** Only on a button press. One ArtPoll to the configured Art-Net address (never to a broadcast address, at most once every two seconds, three seconds of waiting, at most 16 nodes shown) with the node name, address and the universes it reports for output, and whether it lists the universes you use. A listener for what VRChat sends back (port 9001 by default, 5 to 60 seconds, localhost only unless you tick Also accept from other computers) that shows the avatar id and the parameter addresses it saw. One OSC test value to the VRChat address for a name you pick. VRChat only reports values that changed and only one program can listen on port 9001, so a name that is not seen is not proof that it was refused.
- **Profiles.** A profile keeps the channel rows, the strip layout, the Art-Net net, first universe and rate and the VRChat parameters and rate under a name (up to 32, `stageprofiles.json`, version 1, strict reader, atomic save, a `.damaged` copy when the file cannot be read, written only after an edit and loaded only when the window is first opened). Addresses and ports are kept only when you tick it. Applying a profile never switches Art-Net, the strip or VRChat on, and switches a sender off when the profile carries a different address or port. Export and import use a file with one profile; importing adds it under a free name and does not apply it.

Nothing in the toolkit sends on its own: Art-Net and OSC are sent by the existing outputs only when you switched them on in Settings, Stage.

## DMX input as control mapping

A fourth part receives Art-Net and turns DMX channels into controls, so a lighting desk, a DMX fader box or QLC+ can move NyrexVJ the way a MIDI controller does (Settings, Control, DMX input). It is separate from the output above: it has its own list and uses none of the channel rows. It shares its socket with the light input for the strip. It is off at the start.

- **What it reads.** ArtDmx packets (OpCode 0x5000, protocol version 14 or higher, a data length of 2 to 512 bytes). ArtPoll is answered (see above). Anything else on the port is counted as an other packet and ignored.
- **Where it listens.** Port 6454 at the start (1 to 65535), bound to this computer only. Accept packets from other computers binds it to all network interfaces and the window warns that anyone on the network can then control NyrexVJ. The port is opened exclusively, so a program that already holds it (QLC+ on the same port, for example) makes the window show that the port may be in use, and the input stays closed.
- **Mappings.** A mapping is a universe (the flat Art-Net number 0 to 32767), a channel (1 to 512), a control (any control id that MIDI and OSC use), a range (the file keeps a low and a high, each 0 to 1, and the window offers Invert, which swaps them) and an optional 16 bit mode that uses the channel for the high byte and the next channel for the low byte. Up to 256 mappings. Add DMX mapping picks a control and then waits for you to move a fader (Learn takes the first channel that moves by at least 6 steps, in up to 16 universes at once); Add by number takes the numbers you type.
- **A control stays where it is.** The first packet of a universe only records the values. A control is written when its channel changes after that, so starting NyrexVJ or the desk never makes the picture jump to a fader position.
- **Overlaps.** Two mappings may not overlap channels unless they cover exactly the same channels (a 16 bit mapping uses two). Adding one that overlaps, or the same channel for the same control again, is refused with the reason, and a file that contains overlapping mappings keeps the first one and blocks the later ones; the window lists them as errors. The same channel for two controls, one control on two channels and a control that a MIDI mapping also drives are warnings, because they work but fight each other.
- **Loop protection.** When an enabled Art-Net output (the channel rows or the pixel mapper) sends to this computer (`localhost`, `127.x.x.x`, `0.0.0.0`) on the port that the input listens on, NyrexVJ would control itself. The input then does not open, and the window names the output. A broadcast address (`x.x.x.255`) to that port is only a warning, and only when remote packets are accepted.
- **Saving.** The list is saved in `dmxinput.json` in the data folder (format `nyrexvj-dmx-input`, version 1) a moment after a change. A file larger than 256 KiB or one that cannot be read is kept as `dmxinput.json.damaged` and the list starts empty. A mapping that is not valid is skipped and counted in the window. The settings keys are `dmxInEnabled`, `dmxInPort` and `dmxInAllowRemote`, each written only when it differs from the default.
- **Not tested:** a real lighting desk, a real Art-Net node or QLC+ sending to this port, and several computers on one network. Tested with ArtDmx packets over loopback UDP (`nvj_dmx_input_tests`) and the settings window (`--interface-uitest`).

## LED pixel mapping

A second, separate part sends the finished output picture to LED matrices, strips and single lights as Art-Net colours (Output, Pixel mapping...). It is off at the start and does not use the channel rows, the strip in the video or the VRChat parameters; see [ADR 0067](adr/0067-fixture-and-led-pixel-mapper-on-top-of-art-net.md) and the manual.

- It uses the same socket class and the same ArtDmx packet as the channel rows, with its own socket, address (127.0.0.1 and port 6454 at the start), sequence numbers per universe and rate (1 to 44, lowered so that no more than 1,500 packets per second go out).
- Universes are the flat Art-Net numbers 0 to 32767. The Net field of the Stage settings is not used by the mapper. Up to 64 universes, 64 fixtures and 8,192 pixels (16 fixtures before 0.131.0).
- With the same address and port, a universe that the channel rows and the mapper both use gets two writers. The window lists this as a check.
- Whole pixels per universe is the default: 170 RGB pixels or 128 RGBW pixels fill a universe, and the next pixel starts the next universe.
- Leaving Live, closing the program or removing a universe from the layout sends two frames of zeros to the universes concerned.
- While this PC waits as a hot standby, the mapper sends nothing at all, see [Hot standby](SYNC.md#hot-standby-a-backup-pc).
- **Fixture types.** A fixture no longer has a fixed colour order. It has a type that says what every channel of one pixel does: red, green, blue, white, a single intensity channel, a fixed value or off. A type has 1 to 16 channels and needs at least one channel that carries the picture. Twelve types are built in and cannot be changed or removed: RGB, RBG, GRB, GBR, BRG, BGR, RGBW, GRBW, Dimmer RGB, RGB Dimmer, RGBW Dimmer and Dimmer. Your own types live in the layout (up to 32 per layout) and in the library file `fixtures.json` (up to 128, format `nyrexvj-fixtures`, version 1), which is only read when the window opens and only written when you press a button. A fixture that names a type that does not exist is an error and is left out, the others still send. A type with an intensity channel gets its colour scaled to the brightest channel and the rest in the intensity channel, so a dimmer plus RGB par shows the same colour as the plain RGB one. Fixed and Off channels count for the patch and the packet size but not for the power limit or for the lit pixel count.
- **Old layouts.** The earlier `order` key is still read and written for every fixture. A layout without own types is written as version 1 as before, and a program older than 0.89.0 reads it and ignores the new `personality` key, so an older program patches such a fixture by its colour order. The version number is 2 only when a layout has its own types, and an older program refuses that file and keeps it as `pixelmap.json.damaged`.
- **Patch check.** The checks of the layout are the ones that existed (too many pixels or universes, a patch past universe 32767, channels two fixtures share, DMX rows on the same universe) plus a fixture whose type does not exist, which is an error. Patch one after the other puts every picked fixture on channel 1 of its own universe, in the order of the list, counting from a First universe that you choose, and the checks run again at once.
- **Points, snapping and many fixtures.** A fixture of the kind points has a point editor: drag a point, drag a box to pick several, double click to add one, Delete to remove, Ctrl+A to pick all, arrow keys to nudge. Snap to the grid offers 1/4, 1/8, 1/16, 1/32 and 1/64 of the picture or Off (the choice belongs to the window and is not saved), a drag keeps the shape of a picked group and snaps the point you grabbed. Picked points can be moved, snapped, mirrored, turned, scaled, aligned, spread evenly, duplicated, deleted or have their order reversed. In the fixture list, Ctrl+click picks several fixtures. Edit the picked fixtures together then sends or stops them, sets their group, brightness and type, moves them (Left, Right, Up, Down), snaps them to the grid and patches them one after the other.
- **Not built:** a second pixel engine (the fixtures still read the same small picture and write the same ArtDmx packets), sACN, a library of moving lights, and a fixture whose channels do not come from the picture (pan, tilt, gobo).
- Not tested: a real LED controller, a real Art-Net node, HNode, QLC+, the power draw of a real panel. Tested with a UDP receiver on the same computer (`nvj_pixelmap_tests`, `NyrexVJ --pixelmap-selftest`, `scripts/test_pixel_mapping.py`).
- The pixel mapper does not write the VRSL strip.

## Tested and not tested

- Tested automatically: the value mapping, the Art-Net packet bytes, the strip layout and the settings (`nvj_stage_tests`), real UDP delivery of Art-Net and OSC over loopback, and the rendered strip (block position, size and value) on Linux with software OpenGL.
- Tested automatically for the toolkit: the channel report and the checks, the profiles and their JSON (`nvj_stagetool_tests`), the real ArtDmx and OSC delivery, an ArtPoll answered by a simulated node on the same computer, the listener fed by a simulated VRChat, the profile store and what happens when nothing is switched on (`NyrexVJ --stagetool-selftest`), and the window itself (`--interface-uitest`).
- Tested automatically for the light: the order of the blocks against the formulas of VRSL and HNode, the position and size of every strip, the light master and blackout, the merge of input and own channels, input loss, sACN parsing with priorities and sequence numbers, the packets at the end (`nvj_stage_tests`, `nvj_light_input_tests`), and the drawn strip with its pixels, Art-Net into the strip and the pages (`NyrexVJ --interface-uitest`, section `light`).
- Tested automatically for the chatbox: the limits, the words, the timing and the packets over loopback (`nvj_stage_tests`), profiles and checks (`nvj_stagetool_tests`), and the switch in the settings (`NyrexVJ --interface-uitest`, section `light`).
- Not tested: a real Art-Net node, HNode, QLC+, Nyrex Magic DMX, sACN multicast over a real network, a real VRSL world, VRChat itself (parameters and chatbox), the strip after video compression and a long run next to VRChat (`M-VST-1` in the hardware matrix).
- Tested automatically for the DMX input: the parser, the bank, the mappings, learn, the overlap and loop checks and the file (`nvj_dmx_input_tests`), real ArtDmx over loopback UDP, and the Control page of the settings with a mapping that moves a control (`--interface-uitest`). Not tested: a real lighting desk, a real node or QLC+ as the sender, and several computers (`M-DIN-1`).
- Tested automatically for fixture types and editing: the built-in and own types, the library file, the bytes for dimmer, fixed and unused channels, the layout file, snapping, the point tools, the editing of many fixtures and the patch one after the other (`nvj_fixture_edit_tests`, `nvj_pixelmap_tests`), and the windows (`--interface-uitest`). Not tested: real lights with a dimmer or fixed channels, and the point editor with a mouse (`M-FXT-1`).

## Not built

More than nine universes for the channel rows, BinaryStageFlight, MIDI-DMX into VRChat, a gamma option, and a switch that hides the toolkit.
