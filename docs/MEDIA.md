# Image and video clips

Pictures and videos are clips like any other: they sit in the Library, go into any cell, take effects, blend modes, the grade, speed and scale, and react to the audio.

## Where the files go

Put the files into the `media` folder (Library, Files, Media folder opens it) or drag them onto the NyrexVJ window. Dragging copies the files into the media folder in the background and shows the progress below the clip grid, where Cancel stops it. Pictures may have up to 256 MiB, videos and sounds up to 512 GiB. Before a file is copied the free space of the drive is checked (512 MiB stay free for videos and sounds). A copy gets its real name only when it is complete, and the Library finds it at once. A second file with the same name but other content gets a number, `name (2).png`; the same file twice is only added once.

**A folder.** Dropping a folder copies its pictures and videos (up to 3 levels, at most 256 clips) and makes a deck named after the folder with these clips, 16 to a layer. If the current deck is empty, the clips go into it, otherwise into the next free deck. The new deck does not go live by itself. A folder of numbered pictures becomes one clip.

**A file that is exported again.** When a file in the media folder or an extra folder gets a new version under the same name, the clip loads it again. The program looks every 10 seconds. It waits until size and time stay the same between two looks, and for MP4, MOV and PNG until the end of the file is there. A file that never looks complete is loaded after five looks without a change. A clip that is on screen changes to the new version while it plays.

| Kind | File types | Clip name |
|------|------------|-----------|
| Image | `.png` `.jpg` `.jpeg` `.bmp` `.tga` `.gif` (first frame) | `Image: <file name without the ending>` |
| Video | `.mp4` `.mov` `.m4v` `.mkv` `.avi` `.webm` | `Video: <file name without the ending>` |
| Audio | `.wav` `.mp3` `.flac` `.ogg` `.opus` `.m4a` `.aac` | `Audio: <file name without the ending>` |

At most 512 media clips (128 before 0.137.0) and, separately, 128 audio clips are listed. The small pictures of the Library are made one clip after the other; a picture or video that no deck uses is released a few seconds later. An audio clip has a sound and no picture, see [CLIP_AUDIO.md](CLIP_AUDIO.md). Presets store the clip name, so a preset keeps working when the file is still in the media folder under the same name. A missing file keeps its clip: the name stays in the project, the cell shows File missing, and the clip plays again when the file is back. The [media manager](MEDIA_MANAGER.md) lists such clips, links them to files again, finds duplicates, collects the media of a project and adds extra media folders.

## Transparency

Images with an alpha channel (PNG, TGA) keep it. Every layer is composited with premultiplied alpha, so a logo with soft edges lies over the layers below it without a halo. The same holds for HAP Alpha and other videos that carry alpha. All older clips, scenes and effects produce a fully opaque picture and render exactly as before: all 18 factory looks were compared pixel by pixel against v0.12.0 and are identical.

**Large pictures.** Pictures and 3D scenes are read and decoded on two background threads, and only a few wait in line at a time. A picture is shown with at most 4096 pixels on its longer side: a photo of 8000 x 6000 is scaled down once while it loads and needs 64 MiB of graphics memory with its smaller copies instead of 244. The file is not changed. A GIF keeps as many frames as fit into 192 MiB. The pixels go to the graphics card in portions of at most 8 MiB per frame, so one large picture arrives over several frames instead of holding one. If there is not enough memory, the clip shows an error and the show goes on.

The thumbnails in the Library show transparent areas as a checkerboard.

The picture is fitted into the layer with its own aspect ratio (nothing is stretched, empty areas are transparent), like a Spout input. The Scale slider of the Clip window zooms it.

## Video

Video is decoded with FFmpeg on a worker thread. The decoder never blocks the render loop: if a frame is late, the previous one stays on screen.

- Codecs: whatever your FFmpeg build can decode. Tested: H.264 and HEVC (also 10 bit) in `.mp4`, AV1, ProRes with alpha, HAP, HAP Alpha and HAP Q in `.mov`.
- The video loops without dropping frames at the seam. The position follows the layer clock, so Speed, Tap, Pause and the BPM move it like everything else.
- The picture that reaches the effects is at most 1920 pixels in its longer side. Larger videos are decoded in full and scaled down, on the graphics card when the colour conversion runs there.
- A video that is not on a layer for a few seconds is released; an image after two minutes. Both load again when needed.
- **Closing never waits.** A decoder that sits on a drive which does not answer is told to stop and is closed on a thread of its own. Opening a file gives up after 20 seconds.
- The sound of videos is off by default and plays when Clip sound is turned on, see [CLIP_AUDIO.md](CLIP_AUDIO.md).

### How a video gets to the screen

NyrexVJ picks the cheapest route that works and falls back by itself, so a video always plays:

| Video | Route | What the processor does |
| --- | --- | --- |
| HAP, HAP Alpha, HAP Q (and chunked or uncompressed HAP) | The DXT blocks are read from the file, unpacked from Snappy where needed and uploaded to the graphics card as a compressed texture. HAP Q is converted from YCoCg in the media shader. | Almost nothing: file read, Snappy and one copy into the upload buffer. |
| H.264, HEVC, AV1, VP9, ProRes and other formats, hardware decoding available | The graphics card decodes, the picture is copied back as NV12 or P010 and converted to colours on the graphics card. | Almost nothing. |
| The same, no hardware decoder | The processor decodes. The raw colour planes (8 to 16 bit, with an alpha plane when the video has one) go to the graphics card, which converts them with the right matrix (601, 709 or 2020, limited or full range). | Decoding only. No colour conversion, no scaling. |
| Anything the shaders do not know, or when you turn the conversion off | FFmpeg converts to RGBA on the processor and the picture is uploaded as before. | Decoding, conversion and scaling. |

HAP needs a graphics card with S3TC (DXT) textures. NyrexVJ checks this at start with a real test upload. Without it, or when a HAP file uses something unusual, FFmpeg's own HAP decoder takes over on the processor and the monitor says so.

### Colour spaces, bit depth and HDR

The shader that converts the colour planes on the graphics card reads the matrix and the range from the stream and handles these cases:

| Property | Handled | How |
| --- | --- | --- |
| Matrix | BT.601 (SMPTE 170M, BT.470 BG), BT.709, BT.2020 (non constant and constant luminance, both as non constant), YCoCg | From the colour space tag. Without a tag a picture of 720 lines or more is 709 and a smaller one 601. SMPTE 240M has no matrix of its own and uses that height rule. |
| Range | Limited (16 to 235) and full | From the range tag of the stream. |
| Bit depth | 8 to 16 bit, also most significant bit aligned samples (P010) | Planes of 8 or 16 bit are uploaded as they are and scaled in the shader. |
| Chroma | 4:2:0, 4:2:2, 4:4:4, packed UYVY | The sampler interpolates the chroma planes bilinearly. Chroma siting (left, centre, top left) is not read. |
| Alpha | A fourth plane (for example ProRes 4444, yuva420p) and HAP Alpha | Kept and composited with premultiplied alpha like every layer, see Transparency. |
| HDR (PQ, HLG) | **Detected; tone mapped to SDR only if you switch it on** | By default the picture is shown with the matrix and range of the file as an ordinary picture, without tone mapping, so it looks flat. The monitor, the Clip window and the Library tooltip say `HDR video (PQ)` or `HDR video (HLG)` (with the primaries and the peak of the file when it carries them, for example `HDR video (PQ, BT.2020, 900 nit)`) and a line that says what happens to the picture: shown without tone mapping, tone mapped on the graphics card, or tone mapping is on but the processor converts this video. Since 0.53.0 the setting **Tone map HDR videos to SDR** (Settings, Video, Colour, off by default) turns such videos into the normal SDR picture inside this conversion shader, with a reference white, a peak and a soft shoulder or filmic curve; it works only while **Convert video colours on the graphics card** is on, and processor conversion and HAP videos are not changed. The steps and their limits are in [COLOR.md](COLOR.md). |
| Frame rate | Constant and variable, taken from the time of every frame | Each frame is shown from its own time; a 30 frames per second video on a 60 Hz output shows every frame twice. Since 0.54.0 **Optical flow mode** (Settings, Video, Optical flow, off by default) can create the pictures in between, add motion blur or show the measured motion; backwards playback, compressed sources and a gap in the frame times are shown as before. See [FLOW.md](FLOW.md). |

How well this matches FFmpeg's own conversion was measured with test clips made for each case (mean difference per colour channel of 255 over the picture, one run of `nvj_media_tests` with software OpenGL): BT.601 limited 0.75 to 0.77, BT.709 full 0.60, 4:2:2 10 bit 1.0 to 1.07, and 3.2 to 3.6 for the BT.2020 10 bit clips in 4:2:0 (the PQ and HLG test clips are BT.2020 10 bit and give the same numbers). The 4:4:4 clips (8 bit BT.709 and 10 bit BT.2020) differ by 0.002, so matrix and range are exact; the 3 of 255 for 10 bit 4:2:0 is the chroma filter (bilinear on the graphics card against FFmpeg's), not the matrix. Every test also requires that the wrong matrix gives a difference at least 1.5 times larger, so a clip that cannot tell the matrices apart fails instead of passing.

### Hardware decoding

The program asks FFmpeg for the graphics card's decoder and tests every interface once with a tiny built-in clip for H.264, HEVC and AV1. The order is Windows: Direct3D 11 (D3D11VA), DXVA2, NVIDIA CUDA, Intel QSV. Linux: NVIDIA CUDA (NVDEC), VA-API, Intel QSV, VDPAU. Settings, Video, Video playback shows the result as a table (H.264, HEVC and AV1 per interface: works, not supported or failed, with the reason as a tooltip; VP9 has no test clip and is only tried when a VP9 video plays) and a Test hardware decoding button.

Settings, Video, Decoder:

- **Automatic**: large videos (H.264, HEVC, AV1, VP9 at 1280 x 720 or more) use the graphics card, small ones stay on the processor because the copy back costs more than it saves. This is the default.
- **Prefer hardware**: always try the graphics card first.
- **Force software**: never use the graphics card for decoding, for comparing or when a driver misbehaves.

Settings, Video, Graphics card for decoding (since 0.102.0, [ADR 0096](adr/0096-decoder-graphics-card-choice-and-failure-reasons.md)):

- **Automatic**: every graphics card is tried, the one with the most dedicated memory first: Direct3D 11 once per card, VA-API once per render node, NVIDIA CUDA with the first NVIDIA card, the other interfaces with their default device. The first attempt that decodes the start of the real file wins. The software adapter of Windows is never tried.
- **One card**: only that card is used, with the interfaces that can run on it (Direct3D 11 and VA-API on any card, CUDA and VDPAU on an NVIDIA card, QSV on an Intel card). DXVA2 is skipped, because it cannot name a card here. If the card cannot decode a video, the processor takes over. The choice is saved by the name that the system reports; when that card is not in the computer any more, Automatic is used and the page says so.
- This sets the decoder only. The card that draws the picture does not change, and a picture decoded on another card is copied to memory as before.

If a hardware decoder fails for a video (unsupported profile, driver error, no free decoder session), the processor takes over and the reason is shown: the clip panel lists the video format (codec, size, picture format) and one line for every interface and card that was tried, with the reason it failed. The table of Test hardware decoding uses tiny built-in videos of 8 bit 4:2:0, so a real clip (10 bit, 4:2:2, a large size or a profile the card does not take) can fail where the table says it works; the lines of the clip panel say why. Before 0.102.1 every real video fell back to the processor, because the check at its start compared the picture with a format that was set only after the check ([KNOWN_ISSUES.md](KNOWN_ISSUES.md), KI-39); the fix has not been seen on a real graphics card. This also holds when the decoder stops in the middle of playback: the video restarts on the processor after a short gap. That last case could not be tried without a real graphics card. Which graphics cards decode which codec is decided by the card and the driver, so there is no fixed list: the table on the Performance page is the compatibility matrix of your computer. As a rule of thumb, H.264 and HEVC work on most NVIDIA, AMD and Intel cards of the last ten years, VP9 on newer ones, and AV1 on NVIDIA RTX 30 and newer, AMD RX 6000 and newer and Intel Arc and 11th generation and newer. This comes from the vendors' feature lists, it was not tested here.

Codecs that none of these interfaces decode (DXV, ProRes, DNxHD/DNxHR and CineForm) are never tried on the graphics card, not even with Prefer hardware. They are decoded on the processor, and with Prefer hardware the clip says so ("this is normal") instead of listing a failure for every interface.

### DXV clips (Resolume)

DXV is decoded by FFmpeg's own DXV decoder on the processor. It is not decoded by the graphics card and it is not uploaded as a compressed texture like HAP: the format has no public specification, the only open code is FFmpeg's (LGPL) and cannot be copied into this MIT licensed program, and the processor path is cheap (see [ADR 0019](adr/0019-dxv-software-codecs.md) for the reasoning and the sources). Variants: Normal Quality (DXT1, and DXT5 with alpha) arrives as RGBA, High Quality (and High Quality with alpha) arrives as planar YUV in the YCoCg colour space and is converted on the graphics card with its own matrix. To get the lowest processor load NyrexVJ can make a HAP copy of a DXV video itself, see the next section. This was tried with one real DXV file (Normal Quality, no alpha); please report wrong colours or a missing alpha channel for the other variants.

#### Converting DXV videos to HAP

DXV is decoded on the processor. HAP is not: its compressed blocks go to the graphics card as they are. A HAP copy of a DXV video therefore costs much less processor time and, in video memory, 0.5 byte per pixel (HAP) or 1 byte (HAP Alpha, HAP Q) instead of 4. NyrexVJ can make that copy in the background and play it instead of the original; the reasoning and the limits are in [ADR 0021](adr/0021-dxv-hap-conversion-and-ffmpeg-setup.md).

- **Import mode** (Settings, Video, Convert DXV videos to HAP): **Off** never converts. **Ask** (the default) shows a notice card with the DXV videos it found in your library and converts them after you answer; Not now is remembered. **Automatic** converts every DXV video it finds. Only `.mov` files are looked at. Convert library now looks at the whole library again.
- **Which HAP.** The variant in the file decides: Normal Quality becomes HAP, Normal Quality with alpha becomes HAP Alpha, High Quality becomes HAP Q, High Quality with alpha becomes HAP Alpha. Under HAP format you can pick HAP, HAP Alpha or HAP Q yourself, but that format is only used when it keeps the picture as it is (a video with transparency is never turned into HAP or HAP Q). **HAP Q with transparency (HAP Q Alpha) is not supported**, neither by NyrexVJ nor by FFmpeg's HAP encoder, so such videos become HAP Alpha.
- **What is kept.** Width and height, every frame and its time (so the frame rate, also a changing one), the alpha channel, and the colours (High Quality uses YCoCg, converted with the full range as on the graphics card). The copy is read back and compared with the source (HAP codec, size, number of frames) before it is used. The copy is a second lossy step: for the Normal Quality test file the mean difference was 0.19 of 255 (HAP) and 1.05 (HAP Q).
- **Background, with progress and Cancel.** One video at a time on one thread with a lowered priority. Notice cards and Settings, Video show the progress and a Cancel button. The video plays as it is until the copy is ready and then switches over without a gap (the new decoder is opened first and swapped in). If the copy cannot be opened or played, it is marked bad and the DXV original plays on; a conversion that fails leaves no partial file.
- **Originals are never changed.** They are only opened for reading. The copies are in the cache folder (`cache/hap` in the NyrexVJ data folder, Open cache folder opens it). The name of a copy comes from the size and the beginning and end of the file and the settings, so a moved or renamed file finds its copy again and a changed file does not. The cache size limit (default 4 GB) deletes the copies that were used longest ago first and never one that is playing. Clear cache deletes all copies.
- **FFmpeg.** The conversion needs FFmpeg with a DXV decoder, a HAP encoder and the MOV writer. NyrexVJ checks that at start (silently, on another thread), shows the result in Settings, Video and can download a ready-made LGPL build on request, see [FFMPEG.md](FFMPEG.md). Without it everything works as before.

The decoded picture is copied back to normal memory and uploaded again. Since 0.121.0 an opt-in route on Windows with NVIDIA keeps an 8 bit picture on the graphics card with one copy inside it ([ADR 0154](adr/0154-hardware-pictures-stay-on-the-graphics-card-on-windows.md), see Zero copy: status). A hand-over without any copy (zero copy) is not implemented, see [ADR 0010](adr/0010-video-decode-pipeline.md) for why.

### Zero copy: what was checked and what stays open

[ADR 0024](adr/0024-video-pipeline-audit-and-measurement.md) examined the three possible ways to hand a decoded picture to OpenGL without the copy through normal memory. None was built, because none can be tried without the matching hardware, and a path written blind for a graphics driver can crash a live show. What runs today is the cheapest path that does not need such a hand-over: with a hardware decoder one copy of the NV12 or P010 picture (about 3 MB for 1080p, 12 MB for 4K at 8 bit) and one upload through an orphaned pixel buffer, a conversion on the graphics card and nothing read back from it; HAP goes to the graphics card compressed; without a hardware decoder the processor decodes and the graphics card converts.

| Route | Needs | Status |
| --- | --- | --- |
| Direct3D 11 (D3D11VA) into OpenGL | `WGL_NV_DX_interop2`, an OpenGL context on the same adapter, texture array slices of the decoder | Not implemented, not tested |
| NVDEC through CUDA into OpenGL | A CUDA context shared with OpenGL, `cudaGraphicsGLRegisterImage` | Not implemented, not tested |
| VA-API through DMA-BUF into OpenGL | EGL (GLFW gives a GLX or WGL context here), `EGL_EXT_image_dma_buf_import`, tiling modifiers | Not implemented, not tested |
| Hardware decode, copy to memory, upload, convert on the graphics card | FFmpeg with a hardware interface | Implemented, probed with a built-in clip, **not run on a real card** |
| Processor decode, upload planes, convert on the graphics card | Nothing | Implemented, tested with software OpenGL |
| HAP, HAP Alpha, HAP Q | `S3TC` textures | Implemented, tested with software OpenGL |

Since 0.82.0 ([ADR 0076](adr/0076-gpu-zero-copy-audit-and-transfer-counters.md)) the copies are counted: the tooltip of a video in the video monitor and the `--bench-video` JSON show `hardwareDownloads` (pictures copied from the graphics card to memory), `downloadMs` (the time of one copy, smoothed), `downloadBytes` and `cpuConversions` (pictures the processor converted to RGBA). A zero copy path has to bring `hardwareDownloads` to 0; today the numbers show what a hardware decoded video moves. The test `M-FF-2` collects them on real hardware.

What a person with a real graphics card should run and send back (nothing here was measured without one):

1. Settings, Video, Video playback, Test hardware decoding. The table is the real compatibility matrix of that computer; send a screenshot with the card and driver version.
2. `NyrexVJ --bench-video 20:h264_1080,h264_4k,hevc_1080,av1_1080,hap_1080 --video-mode hardware --bench-out hw.json` and the same with `--video-mode software` (clips in the media folder). The JSON has the decoder, the route, `firstPictureMs`, `decodeMs`, `uploadMs`, `uploadP95Ms`, `uploadP99Ms` and `uploadMaxMs` per video, `hardwareDownloads`, `downloadMs`, `downloadBytes` and `cpuConversions`, and the processor and memory figures. Check that the hardware run says `hardware` as the decoder, that dropped and late pictures stay at zero, and that the upload p95 is small against the frame time.
3. The same next to VRChat in VR with the frame rate limit at 60, looking at the VRChat frame time with and without the video playing.
4. One HDR file and one 10 bit file from the real source of the videos, to see whether the HDR note appears and whether the colours are what the file should have.



### Zero copy: status

**Zero copy hardware video is not built.** Since 0.121.0 the interop copy route described below under Prerequisites is built for Windows ([ADR 0154](adr/0154-hardware-pictures-stay-on-the-graphics-card-on-windows.md)), off by default behind the option Keep hardware pictures on the graphics card (experimental) in Settings, Video, Video playback. With it, a decoded 8 bit `NV12` picture of the Direct3D 11 decoder on an NVIDIA card that also draws is converted by `ID3D11VideoProcessor` into one of 8 BGRA textures and copied into the OpenGL texture of the uploader under `wglDXLockObjectsNV`; it reports path `gpu-frame`, copy route `gpu-interop` and 1.0 copies per picture (the copy inside the card is counted as `cardCopies`). A full pool sends that one picture over the copy route; any other failure (no video processor, no interop functions, a failed open, registration, lock or blit, a lost device) sends all following pictures of that video over the copy route and shows the reason in the tooltip. `P010`, AMD, Intel, Linux (GLX context, no EGL dmabuf import), clips with alpha and clips with optical flow keep the copy route. None of this ran on Windows or on a card; the Windows files were compiled for syntax only with MinGW, and `M-FF-12` is the test to run. Without the option, and everywhere else, a hardware decoded picture still takes the same way as before: the decoder works on the graphics card, the picture is copied to memory, copied into the upload buffer, uploaded to the graphics card again and converted there by a shader. No number in the interface, in the tooltip or in the benchmark file is called zero copy. The reasons are in [ADR 0076](adr/0076-gpu-zero-copy-audit-and-transfer-counters.md) and [ADR 0102](adr/0102-copy-bookkeeping-upload-percentiles-and-video-memory-delta.md); the entry in [KNOWN_ISSUES.md](KNOWN_ISSUES.md) is KI-43.

What exists is the bookkeeping that a later zero copy route has to improve on. Every picture is counted at each step it takes:

| Route (`copyRoute`) | When | Copies of one picture | Passes |
| --- | --- | --- | --- |
| `cpu-download` | A hardware decoder works (Direct3D 11, DXVA2, NVDEC, VA-API, QSV, VDPAU) | 3: graphics card to memory, memory into the upload buffer, upload buffer to the graphics card | 1 conversion pass on the graphics card |
| `cpu-decode` | The processor decodes, colours are converted on the graphics card | 2: memory into the upload buffer, upload buffer to the graphics card | 1 conversion pass on the graphics card |
| `cpu-decode` | The processor decodes and converts (safe path, DXV, formats the shader does not take) | 2 | 1 conversion on the processor, counted as `cpuConversions` and not as a copy |
| `cpu-decode` | HAP, compressed upload | 2 (compressed data) | none |

The numbers, in the tooltip of a video in Settings, Video, Videos and in the file of `--bench-video`:

- `copyRoute`: `cpu-download`, `cpu-decode` or `none` while nothing is open. The names say where the decoded picture goes, not how good the route is.
- `hardwareDownloads`, `downloadMs`, `downloadBytes`: the copy from the graphics card to memory (since 0.82.0). `cpuConversions`: pictures the processor converted.
- `stagingCopies` and `stagingMs`: pictures copied into the upload buffer and the smoothed time of that copy. It is the processor time of the memory copy only. The time the graphics card needs to take the data is not measured, because the upload is asynchronous.
- `textureUploads`: pictures uploaded to the graphics card. `uploadBytes`: the bytes of those uploads (each of the two upload side copies moves this many).
- `conversionPasses`: conversion passes that ran as a shader on the graphics card. Their time is not measured; the GPU time of the whole frame is in the performance window.
- `presented`: pictures that reached the graphics card.
- `copiesCounted`: `hardwareDownloads + stagingCopies + textureUploads`.
- `copiesPerPicture`: the upload side copies per presented picture plus the downloads per decoded picture. A route with a hardware decoder shows 3.0 or a little more, a processor route 2.0. Pictures that were copied and never shown (dropped, seek, reverse buffer) push it above the fixed value; that is intended, they cost bandwidth too. **0 means that no picture was presented yet, never that nothing was copied.**
- `uploadP50Ms`, `uploadP95Ms`, `uploadP99Ms`, `uploadMaxMs`: the time of `present` for the last 120 uploads. The decode time and the download time are still smoothed means only, there is no percentile for them.
- `vramOpenDeltaBytes`, `vramSource`: the free video memory the driver reported before the video was opened minus the value when its first picture was shown (positive: more memory in use). It exists for NVIDIA (`GL_NVX_gpu_memory_info`) and AMD (`GL_ATI_meminfo`). Everywhere else the field is `null` and `vramNote` says `not measured`; the interface says "not measured" too. The value is an indication, not a measurement of the video alone: anything else that allocates in that time (other clips opening, render targets, memory the driver commits late) is in it. A value is also only as good as the driver behind it: Mesa's software renderer offers the same extension, and its readings alternate between nothing and meaningless values. `videoMemoryDelta` at the top of the benchmark file does the same for the whole run, taken before the clips were triggered and after 60 frames.

The counters belong to the opened decoder. A new decoder (another clip, the fallback to the processor, a converted HAP copy that takes over, a video that was released and loaded again) starts them at zero. A seek or a loop does not reset them, they only add; pictures that are decoded and never shown are counted in the downloads and not in the uploads.

**What is checked and what is not.** `nvj_zero_copy_tests` checks the bookkeeping without a graphics card: the percentiles of the upload times, the reset, the route names, the copy numbers of each route, the video memory difference with values that are made up, and the counters of the real software decoder over seeks, loops, clip changes and a reopened decoder. The step that copies into the upload buffer and uploads to the graphics card is mirrored there by a small stand-in with the same rules as `VideoUploader`; the real uploader needs OpenGL. Its counting is checked by `--video-selftest`, which compares the staging copies, the uploads and the conversion passes with the number of pictures on software OpenGL. The hardware download is counted inside the decoder and has no stand-in: it was not run with a hardware decoder. The video memory values were never read from a real driver.

**Why it is not built.** A route from the decoder to OpenGL without the copy through memory differs by vendor, operating system and driver, and none of them can be tried without the card. The Khronos specification of `WGL_NV_DX_interop2` does not name `NV12` or `P010`, so whether the picture of a hardware decoder can be registered as it is, is not specified; the texture has to be created with default usage, the Direct3D device has to be multithreaded, lock and unlock are the synchronisation points and OpenGL and Direct3D must not touch the resource at the same time. Reports quoted in ADR 0076 say that Intel and AMD behave differently from NVIDIA. A route written without a card can show a wrong picture in a live show.

**Prerequisites of the first route.** This is what has to be true before a first route is worth building, not a promise:

1. Windows, the Direct3D 11 decoder (the first in the Windows order), an NVIDIA card, and an OpenGL context on the same adapter. The adapter list has no LUID today, so the match between the decoding card and the drawing card does not exist yet (ADR 0096, open question 3).
2. A hardware frame pool made by NyrexVJ with the bind flags the interop needs and `extra_hw_frames` larger than the picture queue (5), the reverse window (up to 16) and the pictures held for the next frame, because the pool has a fixed size.
3. The conversion from `NV12` or `P010` to RGBA on the graphics card with `ID3D11VideoProcessor`, then the registration of the RGBA texture with `WGL_NV_DX_interop2` and one copy into the OpenGL texture. That route is **interop-copy**: one copy stays, inside the graphics card. It must never be called zero copy.
4. Lock and unlock around every use, a surface that stays alive until OpenGL is done, a fallback to `cpu-download` for a failed registration, a failed lock, a lost device or an empty pool, and a vendor list that is NVIDIA only at the start.
5. Clips with an alpha channel and clips that feed optical flow stay on the processor routes: the hardware formats have no alpha plane and the flow needs the pictures in memory.
6. FFmpeg headers for `hwcontext_d3d11va.h` in the Windows SDK of the build (the CI loads the SDK, its content was not checked here) and the answers to the open questions of ADR 0076.

**How to measure on a card.** The numbers decide whether a route is worth its cost. Close other programs that use the graphics card, then:

1. `NyrexVJ --bench-video 20:h264_1080 --video-mode hardware --bench-out hw-1080.json` and the same with `--video-mode software --bench-out sw-1080.json`. Do this once per clip (also `h264_4k`, `hevc_1080`, `hevc_4k`): the clips of one run open together, so the memory difference of one clip is only clean in a run with one clip.
2. In the file read for every video `decoder`, `copyRoute`, `copiesPerPicture`, `hardwareDownloads`, `downloadMs`, `downloadBytes`, `stagingMs`, `uploadP50Ms`, `uploadP95Ms`, `uploadP99Ms`, `dropped`, `underruns`, `vramOpenDeltaBytes` and `videoMemoryDelta`.
3. Check the video memory against the driver's own tool (for NVIDIA `nvidia-smi --query-gpu=memory.used --format=csv -l 1` or the Task Manager) before and after the video opens.
4. Send the files, the card, the driver version and the operating system. The tests are `M-FF-8` (an RTX card on Windows) and `M-FF-9` (AMD and Intel cards).
5. The whole matrix of 1080p and 4K, 60, 120 and 144 frames per second and H.264, HEVC and AV1, with the path of each clip, is the protocol under Video path diagnosis (`M-FF-10` for an RTX 4080 and `M-FF-11` for AMD and Intel).

### Video path diagnosis

Since 0.110.0 ([ADR 0132](adr/0132-video-path-diagnosis-adapter-match-lifetime-counters-and-a-measurement-protocol.md)) every clip says which path it takes and why, also when nothing went wrong. You find it in the tooltip of Settings, Video, Videos (Path, Why, Latency along the path, Decoding card and drawing card), in the clip panel (Path, Why) and in the text that the button **Copy video path report** puts on the clipboard. One function, `chooseVideoPath` in `src/media/video_path.cpp`, decides, and the decoder uses it when it opens a file.

| Path (`pathKind`) | What happens to a picture | Copy route |
| --- | --- | --- |
| `software` | The processor decodes, the picture is uploaded from memory | `cpu-decode` |
| `hardware-readback` | The graphics card decodes, the picture is copied to memory and uploaded again | `cpu-download` |
| `hap-compressed` | The compressed HAP picture is uploaded as it is | `cpu-decode` |
| `gpu-frame` | The decoded picture is converted and copied into OpenGL on the card that decodes it (Windows, NVIDIA, opt-in, since 0.121.0) | `gpu-interop` |

The reason has a code. These are the codes of a clip that opened:

| Code | When |
| --- | --- |
| `hardware-readback` | Automatic or Prefer hardware chose the graphics card |
| `small-picture` | Automatic, and an H.264, HEVC, AV1 or VP9 picture under 1280 x 720 |
| `light-codec` | Automatic, and a codec that is cheap to decode |
| `mode-software` | Force software is selected |
| `software-only-codec` | DXV, ProRes, DNxHD/DNxHR or CineForm, which no graphics card decodes |
| `alpha-plane` | The stream has an alpha plane. The pictures of a hardware decoder (`NV12`, `P010`) have none, so the processor decodes, also with Prefer hardware. Before 0.110.0 the hardware decoders were asked first. |
| `hap-direct` | HAP, uploaded compressed |
| `hap-option-off`, `hap-no-textures`, `hap-variant`, `hap-frames` | HAP that goes through the processor: the option is off, the driver cannot show compressed textures, the variant is not handled, or the frames need the processor path |
| `hardware-failed`, `hardware-stopped` | The graphics card was asked and did not take over, or stopped during playback; the lines of the interfaces that were tried are in the clip panel as before |

**Latency along the path** is the decode time per picture (which includes the copy back to memory and a conversion by the processor) plus the upload time per picture (which includes the copy into the upload buffer). It is processor time, not the time from the decoder to the screen: the conversion pass on the graphics card is not timed. It is empty until both times exist.

**Decoding card and drawing card.** The program compares the card that decodes with the card that draws (the vendor and name that OpenGL reports) as the same card, different cards or "cannot be told". The adapter list has no LUID or PCI id, so with two cards of one vendor the answer is often "cannot be told", and that is never taken as "the same". A software renderer or a card of another vendor counts as different. The GPU frame route is only chosen when the answer is the same card.

**The GPU frame route.** The rules (Windows, the Direct3D 11 interface, an NVIDIA card, 8 bit `NV12` pictures, the same card for decoding and drawing, and the option on) are a function with a table test. Until 0.120.0 a constant kept the route off everywhere; since 0.121.0 it is on in Windows builds, and the decoder only asks for it when the option is on and the video processor can be used. A clip on that route reports "Zero copy: no, one copy inside the graphics card remains", and the report says "Hand-over to OpenGL on the graphics card built (one copy inside the card, not zero copy)". The CUDA and VA-API routes and a 10 bit conversion are not written. None of it ran on a card ([ADR 0154](adr/0154-hardware-pictures-stay-on-the-graphics-card-on-windows.md)).

**The report.** Copy video path report writes, for the version, the platform and the card that draws, and for every playing clip: the path, the reason and its code, the card and interface that decode, the match of the cards, the formats, the copy route, the copies per picture and per stage, the time of each stage, the latency, the fallback reason and its lines. `videoPathJson` in `src/media/video_path.cpp` writes the same facts as JSON; no program file uses it yet.

**Objects that outlive a decoder.** `noteHeld` and `heldCount` (in `src/media/copy_ledger.*`) count the decoded pictures, the pool buffers, the decoders and the hardware devices that were created and released. `nvj_media_path_tests` opens, switches, resets and closes decoders and checks that the live count comes back to where it was.

**Measurement protocol for a graphics card.** Nothing in this section has been measured on a card. The cells to run are 3 codecs (H.264, HEVC, AV1) at 1080p and 4K at 60, 120 and 144 frames per second, each with `--video-mode hardware` and `--video-mode software`, 20 seconds each: 36 cells per card, for an NVIDIA GeForce RTX 4080 on Windows (`M-FF-10`) and for an AMD and an Intel card (`M-FF-11`).

1. `python3 scripts/video_path_protocol.py plan --card rtx4080` lists the FFmpeg commands for the 18 clips (a full FFmpeg with `libx264`, `libx265` and `libsvtav1`, because the LGPL build of NyrexVJ has no encoders) and the program command of each cell, for example `NyrexVJ --fresh --no-update-check --no-welcome --resolution 4 --video-mode hardware --bench-video 20:hevc_2160p_144 --bench-out hevc-2160p-144-hardware.json` (`--resolution 2` is 1920 x 1080, `4` is 3840 x 2160). Copy the clips into the media folder of the data directory.
2. `python3 scripts/video_path_protocol.py template --card rtx4080 --out rtx4080.json` writes the result file with every cell `not run`.
3. Run the cell. Take `decoder`, `copyRoute`, `copiesPerPicture`, `decodeMs`, `uploadMs`, `dropped` and `fallbackReason` from the benchmark file, and play the same clip for a minute in the running program to get the text of Copy video path report (the path, the latency and the match of the cards are in it). Put them into the cell, set `state` to `run`, and fill `environment` (operating system, card, driver version, FFmpeg build, program build, date). A cell the card cannot do is `not supported` with the reason; one that crashed or hung is `failed` with the reason.
4. `python3 scripts/video_path_protocol.py check rtx4080.json --markdown rtx4080.md` counts the states, lists problems (a missing number, a hardware run that ended on the processor with no reason, a software run that reports a hardware path, zero copy claimed on a path that is not `gpu-frame` or with two or more copies per picture, a measured cell with no card, driver or build) and writes the table. A file in which no cell was run says "no cell was measured".

### A video file that is cut short or damaged

A file that ends before its pictures do (a copy that stopped half way, a download that was not finished, a file on a drive that went away) used to open without any message: with no readable picture the layer stayed empty and the decoder went round the file again and again, with part of the pictures it looped over the part that was there. Since 0.108.0 ([ADR 0118](adr/0118-media-failures-time-based-trails-and-effect-bound-feedback.md)) the decoder tells the difference at the end of the file:

| What the file gives | What happens | Where it shows |
| --- | --- | --- |
| Not one picture, ever (the file was cut before the first picture, HAP included) | The clip stops at once with "the file is cut short or damaged, no picture could be read". With hardware decoding the clip first goes to the processor decoder, which says the same. A file that is empty or has lost its index is refused when it is opened ("The video cannot be opened"). | The clip details (Library tooltip, Clip window) say "Load failed" with the text, the layer shows nothing, `Engine::playingFaults` counts it (the failover and the soak read that count), the log has a line with the file and the last read error of FFmpeg |
| Some pictures, then the end of the data (the last picture is more than 0.15 s, three pictures or 5 percent of the video stream behind the length the stream declares) | The clip plays what is there and loops over it. | The Video monitor shows "the file is cut short or damaged, only part of it can be read", the log has one line with the second where the pictures end |
| Pictures before, but a whole pass over the file that gives none (a drive that went away) | The clip is not stopped. The notice above is shown and the decoder looks again about every 50 milliseconds, so the clip goes on when the file can be read again. | The notice in the Video monitor |
| A file with a length the stream does not declare | Judged as cut short only when it gives no picture at all. | |

Read errors that are not the normal end of the file are counted separately (`readErrors` in the status of the clip). Nothing is judged while the clip plays backwards, and a clip that ends at its Out point is not judged either. A file that is complete is never reported: the checks play the test videos (H.264, HEVC 10 bit, HAP) over the end of the file and read no notice and no read error.

### Monitoring

Settings, Video, Videos lists every playing video with:

- the codec, size and picture format, the decoder in use (processor or the hardware interface, with the graphics card that decodes) and the number of decoder threads,
- the route to the graphics card (compressed HAP upload, colour planes converted on the graphics card, or plain RGBA) and, when a faster route was not possible, the reason, for example "no hardware decoder worked on this computer" or "this graphics card cannot take compressed textures",
- the decode time per picture, the upload time per picture (hover for the median, the 95th and 99th percentile and the largest of the last 120), the time from opening the video to its first picture, dropped pictures (skipped to keep up) and late pictures (not ready in time),
- on hover over the name, the copy route, the copies per picture, the copies into the upload buffer, the uploads and the conversion passes, and the change of the video memory while the video opened or "not measured" (see Zero copy: status),
- on hover over the name, the path of the clip with the reason for it, the latency along the path and whether the card that decodes is the card that draws (see Video path diagnosis), and under the table a button **Copy video path report**,
- a note `HDR video (PQ)` or `HDR video (HLG)` when the file is HDR, with the primaries and the peak of the file when it carries them, and a line that says whether it is shown without tone mapping or tone mapped on the graphics card,
- the notice that a file is cut short or damaged (see above), when the decoder found one,
- the video memory, split into pictures, colour planes, compressed HAP textures and upload buffers.

The Clip window of a video and the tooltip of its Library entry show the same decoder and route for that clip. Settings, Performance, Memory explains each memory number.

Video memory is an estimate computed from the texture sizes NyrexVJ creates. It does not include what the driver adds. The upload buffers are counted as video memory although drivers often keep them in normal memory. The decoder's own pictures inside the graphics card (hardware decoding) are not counted.

### Frame rate limit

Settings, Performance, Frame rate limit: 30, 60, 90, 120, 144 or Unlimited, independent of VSync. The default is 60. After each frame the limiter sleeps until shortly before the next deadline and finishes with a very short precise wait, so the processor is idle in between and the frame times stay even. A frame that took too long does not make the next ones shorter. It is the biggest saving next to VRChat: a limit of 60 on a 144 Hz monitor stops NyrexVJ from drawing 144 frames a second that nobody needs. With VSync on, the limiter only acts when the monitor is faster than the limit.

### Playback control

The Clip panel of a video clip has a Playback section. The settings belong to the cell (the clip in one column of one layer) and are saved in the preset, so the same video can run forwards in one column and backwards in another. A preset without playback settings plays as before: forward, the whole video, loop.

| Control | What it does |
| --- | --- |
| Time and frame, scrub bar | Shows the position as time and frame number. Dragging the bar jumps to that picture exactly (the decoder seeks to the key frame before it and decodes up to it, so the picture is the right one, not the nearest key frame). |
| Step buttons | One picture back or forward. |
| Play, Pause | Pause sets the speed to 0 and keeps the picture, Play sets it to 1. |
| In point, Out point, Set here | The part of the video that plays. Drag the values or take the current position. An Out point at the end of the video means "to the end". |
| Loop mode | Loop, Ping-pong (forwards, then backwards), Once and hold the last frame, Once and then disappear (the layer shows nothing after the end). |
| Clip speed, Reverse | From -4x to +4x. Negative speeds play backwards, Reverse flips the sign. |
| Clip length in beats | Off, or 0.25 to 128 beats. The range from In to Out then plays in exactly this many beats and follows the tempo of the deck, so the video stays on the beat when you change the BPM, tap or nudge. |
| Reset playback | Back to the defaults. Only shown when something was changed. |

The layer clock still decides when a clip starts (a clip restarts at the In point when it is triggered) and the layer Speed, Tap and Pause still move it. The clip speed is multiplied with the layer speed.

**Reverse playback.** HAP and other formats with a key frame at every picture go backwards one picture at a time. Other codecs (H.264, HEVC, AV1, VP9) only store a full picture at their key frames, so for reverse the decoder seeks to a key frame before the wanted time, decodes forward into a ring of 6 to 16 pictures (sized so that the ring and its picture pool stay near 96 MiB, 4K videos keep the minimum of 6) and hands the pictures out in descending order. The video monitor shows when a clip plays backwards and how many pictures are buffered, and counts the seeks. The cost is real: for a video with a key frame every 10 seconds, up to 10 seconds of pictures have to be decoded again for every segment of 6 to 16 pictures, so it only keeps up when your computer decodes much faster than real time. If it cannot keep up, the nearest picture that is not newer than the wanted time stays on screen, the render loop never waits. For heavy use of backwards playback and scrubbing, use HAP, or encode with a short key frame interval (for example `ffmpeg -i in.mp4 -c:v libx264 -g 12 out.mp4`, a little bigger file, a much cheaper reverse).

**Switching without empty frames.** A video is opened and decoded up to its first picture before it is needed: the next filled column of every layer is prepared in the background while nothing is changing (the first picture at the In point, or at the Out point when the clip plays backwards). When you trigger it, the first picture is already there. Settings, Video, Video playback, Prepare the next clip of every layer turns this on or off (on by default, `--no-prewarm` turns it off for one run). It costs one extra decoder and about 14.5 MB of video memory per prepared 1080p clip, at most one per layer. Measured with eight 1080p H.264 clips and 16 switches (`NyrexVJ --bench-switch 1:big1,big2,...`, software decoding, llvmpipe):

| | Switches with an empty frame | Time to the first picture (average, maximum) | Estimated video memory |
| --- | ---: | ---: | ---: |
| Prepare next clip off | 11 of 16 | 47.9 ms, 111.2 ms | 103.8 MB |
| Prepare next clip on | 0 of 16 | in the first frame | 118.3 MB |

**Limits.**
- A clip that runs in several layers at the same time shares one decoder. Each layer asks it in turn with its own clock and its own playback settings. With the same settings and the same trigger time that is harmless, with different positions or directions the picture of the layers can jump, because there is only one decoder. For two different positions of the same video at once, put two copies of the file (with different names) into the library.
- Ping-pong and backwards loops restart the reverse segment at the turning point. A slow decoder can show a short stutter there.
- Timecode locked playback comes with the show sync milestone.
- Only video clips have these controls. Images, shader clips and 3D scenes have no play head.

## Measured effect

Measured in the test environment: Linux, Xvfb with the software rasteriser (llvmpipe) and two processor cores, FFmpeg 6.1, 1920 x 1080 output, eight seconds per scenario, no graphics card. Because the rasteriser runs on the processor too, the column "without rasteriser" is the one that shows what NyrexVJ's own video work costs: it is the processor time of everything except the software OpenGL driver, in percent of one core.

| Scenario | Processor before | Processor now | Video memory before | Video memory now |
| --- | ---: | ---: | ---: | ---: |
| 1x H.264 1080p | 23.9 % | 16.3 % | 7.9 MB | 13.8 MB |
| 4x H.264 1080p | 76.2 % | 52.0 % | 31.6 MB | 55.4 MB |
| 1x H.264 4K | 56.7 % | 43.4 % | 7.9 MB | 31.6 MB |
| 1x HEVC 1080p | 29.6 % | 24.9 % | 7.9 MB | 13.8 MB |
| 1x AV1 1080p | 25.8 % | 18.8 % | 7.9 MB | 13.8 MB |
| 1x HAP 1080p | 26.3 % | 5.7 % | 7.9 MB | 2.0 MB |
| 1x HAP Alpha 1080p | 24.7 % | 7.0 % | 7.9 MB | 4.0 MB |
| 1x HAP Q 1080p | 52.5 % | 7.1 % | 7.9 MB | 4.0 MB |
| 1x HAP 4K | 104.9 % | 9.9 % | 7.9 MB | 7.9 MB |
| 4x HAP 1080p | 97.5 % | 9.5 % | 31.6 MB | 7.9 MB |
| 2x H.264 1080p + 1x H.264 4K | 93.0 % | 51.4 % | 23.7 MB | 59.3 MB |

What this shows and what it does not:

- HAP got much cheaper on the processor and uses less video memory, because the compressed blocks stay compressed up to the graphics card.
- Software decoded video costs less processor time because the colour conversion and scaling moved to the graphics card, but it needs more video memory, because the colour planes and one upload buffer exist next to the picture. If video memory is tight, turn off Colours converted on the graphics card or use HAP.
- Hardware decoding could not be measured here, there was no graphics card. It moves the decoding itself off the processor, but the copy back and the upload remain.
- Nothing was measured in VR or next to VRChat. The numbers say how much processor time the video part needs, not what it does to your frame rate in VRChat. Measure that on your computer with the monitor on the Performance page.

### DXV against its HAP copy

Measured on the one real DXV file available (`tests/data/test_dxv_dxt1.mov`, Normal Quality, 128 x 72, 12 frames, looped), headless on Linux with software OpenGL, FFmpeg 8.1, ten seconds per scenario, with `python3 scripts/bench_video.py --dxv tests/data/test_dxv_dxt1.mov --only dxv`:

| | DXV original | HAP copy |
| --- | ---: | ---: |
| Decoder path | processor (`dxv`), RGBA | `HAP direct upload` (compressed blocks to the graphics card) |
| Decode time per frame | 0.101 ms | 0.036 ms |
| Upload per frame | 0.689 ms (RGBA) | 0.689 ms (compressed; software OpenGL, so not meaningful) |
| Video memory of the clip | 73,728 bytes | 9,216 bytes |
| NyrexVJ processor time without the rasteriser | 2.9 % of one core | 2.8 % of one core |

Conversion of that file with `NyrexVJ --bench-convert 5:tests/data/test_dxv_dxt1.mov` (five runs, median): 12 frames in 2.1 ms (decode 0.2 ms, encode 0.9 ms, the rest is writing and checking the copy), about 6,000 frames per second, 1.09 times the size of the source for HAP, 1.33 for HAP Alpha and 1.96 for HAP Q.

What this shows and what it does not:

- The video memory ratio (8 to 1 here) follows from the formats: RGBA is 4 bytes per pixel, HAP DXT1 0.5 and HAP Alpha and HAP Q 1. At 1920 x 1080 that is 8.3 MB against 1.0 MB (HAP) or 2.1 MB (HAP Alpha, HAP Q) per picture before the buffers; this is arithmetic, not a measurement.
- The clip is tiny, so the processor figures are only a few percent and the two scenarios are not different within the noise. **The processor effect at 1080p or 4K was not measured**, because no real DXV file of that size was available and FFmpeg cannot make one. Measure your own files with `--bench-convert` and `scripts/bench_video.py --dxv <your file>`, preferably on the computer you play on.
- Nothing was measured on a real graphics card, in VR or next to VRChat. The conversion itself costs processor time once per video, on a worker with a lowered priority, so convert before the show, not during it.

Repeat the measurement with `python3 scripts/bench_video.py --exe <NyrexVJ> --videos <folder with test videos> --seconds 8`, which writes the table above and can write JSON with `--json`. The scenarios look for files named like `h264_1080.mp4`, `h264_4k.mp4`, `hevc_1080.mp4`, `av1_1080.mp4`, `hap_1080.mov`, `hapalpha_1080.mov`, `hapq_1080.mov` and `hap_4k.mov`.

### FFmpeg is not part of NyrexVJ

NyrexVJ does not contain FFmpeg and does not link it. It loads the FFmpeg libraries at run time, so the program starts and works without them and only the video clips are unavailable. This keeps NyrexVJ's MIT licence untouched, because the libraries stay separate files that you control.

You do not have to do the steps below by hand: Settings, Video, FFmpeg has a button that downloads a ready-made LGPL build, checks it and puts it into the NyrexVJ folder, only when you press it and without touching any FFmpeg that is already installed ([FFMPEG.md](FFMPEG.md)). The manual way stays available.

On Windows get a **shared LGPL build of FFmpeg 8.1** (for example the `ffmpeg-n8.1-latest-win64-lgpl-shared-8.1.zip` asset of the BtbN FFmpeg-Builds project on GitHub) and copy these files from its `bin` folder into the `ffmpeg` folder inside the NyrexVJ data folder (the Clip window has an Open FFmpeg folder button that shows the exact folder and the exact file names), or next to `NyrexVJ.exe`:

```
avutil-60.dll  swscale-9.dll  avcodec-62.dll  avformat-62.dll  swresample-6.dll
```

The library version in each name must match the headers NyrexVJ was built with, which is why the FFmpeg release is fixed. The Clip window always shows the exact names this NyrexVJ was built for.

The Clip window of a video clip lists the files and has a Check again button, so no restart is needed. On Linux the files are searched in `NYREXVJ_FFMPEG_DIR` (when set), the `ffmpeg` folder of the user data folder, an `ffmpeg` folder next to the program, the folder of the program and finally the system library path. Either copy the `.so` files of an FFmpeg 8.x LGPL shared build into one of those folders, or install the FFmpeg libraries of your distribution when its version numbers match the list in the Clip window (`libavcodec`, `libavformat`, `libavutil`, `libswscale`, `libswresample`); the program uses the library versions it was built against.

Whoever distributes NyrexVJ together with the FFmpeg libraries has to follow the LGPL for them (notice, source offer, replaceable libraries). The official NyrexVJ downloads do not contain them.

## For developers

- Building with video support needs only the FFmpeg **headers** (`-DNYREXVJ_FFMPEG_ROOT=<folder with include/>`, or the system headers on Linux). Without them the build still works and the Clip window says that video support was left out. `-DNYREXVJ_VIDEO=OFF` leaves it out on purpose. The Windows and Linux build workflows download the 8.1 headers and libraries; if that fails the build continues without video.
- `src/media/ffmpeg_api.hpp` lists the 40 FFmpeg functions that are used (the hardware decoding ones included). `src/media/ffmpeg_dyn.cpp` loads them (`dlopen` / `LoadLibraryExW`) and refuses to run when one is missing.
- `NYREXVJ_NO_FFMPEG=1` makes the libraries count as missing (to try the error path). `NYREXVJ_REQUIRE_VIDEO=1` makes `nvj_media_tests` fail instead of skipping when video decoding is unavailable.
- Pipeline code: `src/media/video_decoder.cpp` (decoder thread, hardware probe and fallback), `src/media/video_hardware.cpp` (probe of the hardware interfaces, the plan of attempts per graphics card), `src/media/gpu_adapters.cpp` and its Windows and Linux files (the list of graphics cards), `src/media/hap.cpp` (HAP container parser), `src/render/video_gpu.cpp` (upload and colour conversion on the graphics card), `src/core/frame_pacer.cpp` (frame rate limit), `src/app/ui_video.cpp` (settings and monitor).
- Playback control: `src/core/playhead.{hpp,cpp}` (pure play head, no FFmpeg or OpenGL), `src/media/playback_driver.{hpp,cpp}` (clock to decoder), the range, direction and exact seek parts of `src/media/video_decoder.cpp`, `src/render/media_player.cpp` (forwarding, scrub, step), `Engine::prewarmMedia` (next clip) and `drawPlaybackControls` in `src/app/ui_browser.cpp`.
- Conversion: `src/media/hap_convert.cpp` (the converter), `src/media/convert_cache.cpp` (the cache), `src/media/convert_manager.cpp` (queue, worker thread, modes), `src/media/video_redirect.cpp` (hooks that let `MediaPlayer` ask for a copy without knowing the manager), `src/media/ffmpeg_setup.cpp` (capability check, package choice, download, verification, install), `src/core/archive.cpp` (zip and tar.xz reader with limits), the download functions in `src/platform/` and `src/app/ui_convert.cpp` (settings page and notice cards). `NyrexVJ --bench-convert RUNS:file1,file2` (with `--convert-format auto|hap|hap_alpha|hap_q` and `--convert-keep DIR`, no window) measures the conversion; `tests/test_convert.cpp` (`nvj_convert_tests`) covers the archive reader, the package choice, the checksum list, the licence decision, the install, the cache, the redirect hooks and the manager.
- The path of a clip and the report: `src/media/video_path.{hpp,cpp}` (the choice function, the match of the cards, the report as text and JSON, no OpenGL and no FFmpeg), the lifetime counters in `src/media/copy_ledger.{hpp,cpp}`, the lines in the tooltip and the button in `src/app/ui_video.cpp`, the clip panel line in `src/app/ui_browser.cpp` and the helper `src/app/ui_video_path.hpp`. `tests/test_media_path.cpp` (target `nvj_media_path_tests`) tests all of it, with `tests/data/test_alpha_ffv1.avi` as the stream with an alpha plane (an `.avi` so that `--video-selftest` does not take it), and `scripts/video_path_protocol.py` with `scripts/test_video_path_protocol.py` is the measurement protocol.
- Command line for tests and measurements: `--bench-switch SECONDS:clip1,clip2,...` (at least two clips, counts empty frames and the time to the first picture over repeated switches in real time, `--bench-out` writes JSON), `--no-prewarm`, `--bench-video SECONDS:clip1,clip2` measures the processor cost of videos in real time, `--video-selftest DIR` uploads every clip of a folder through the graphics card path and compares it with the processor path (exit code 1 on a difference), `--video-mode auto|hardware|software`, `--no-hap-direct`, `--no-gpu-convert` and `--frame-report SECONDS` (frame time and sleep time statistics with the limiter).
- Colour space test clips in `tests/data` (`test_cs_601_limited`, `test_cs_709_full`, `test_cs_2020_limited10`, `test_cs_2020_full10`, `test_cs_2020_444_10`, `test_hdr_pq`, `test_hdr_hlg`, `test_h264_422_10`, `test_h264_444`, each 10 to 13 kB, made with FFmpeg's encoder with the colour tags set) are compared with FFmpeg's own conversion in `nvj_media_tests` (`testGpuLayouts`) and on a real OpenGL context in `--video-selftest`. The `--bench-video` JSON also has `firstPictureMs`, `transfer`, `uploadP95Ms` and `uploadMaxMs` per video.
- `tests/test_playhead.cpp` (target `nvj_playhead_tests`) tests the play head alone: every loop mode in both directions, ranges, speed, beat sync and invalid values. `tests/test_media.cpp` also uses two index videos (`tests/data/test_index_h264.mp4` and `tests/data/test_index_mjpeg.avi`, every picture carries its number in its brightness) to check exactly which picture is shown after forward play, reverse play, exact seeks, ranges, ping-pong, once and hold, once and stop and a prepared clip. A third one, `tests/data/test_index_24.mkv`, has 24 pictures per second with time stamps in whole milliseconds, as MKV and WebM store them. A picture counts as due half a tick of the file earlier than its rounded time stamp, so the picture for 41.667 ms is shown at 41.667 ms although the file says 42 ms.
- `tests/test_media.cpp` covers the file name rules, premultiplication, image loading with alpha, errors, the library scan, the import of dropped files and, when the libraries are present, H.264 and HAP decoding, seeking, looping without lost frames, alpha, opening and closing many decoders, the HAP parser (Snappy, chunks, uncompressed, HAP Q, damaged files), the choice of decoder and the fallback reasons, the codecs that skip the graphics card and the YCoCg conversion (a small test video tagged YCoCg, on the processor path, in the reference conversion and in the real OpenGL shader), and the outage cases: the H.264 test video and a HAP copy of the test video (`tests/data/test_hap_faststart.mov`, the same file with the index moved to the front by `ffmpeg -c copy -movflags +faststart`) cut to a half, to a tenth and to nothing, a file that is replaced while it plays, a damaged middle and a file that is deleted while it plays.

## What was and was not tested

The conversion of DXV videos to HAP and the FFmpeg setup (v0.28.0): see [ADR 0021](adr/0021-dxv-hap-conversion-and-ffmpeg-setup.md) and [FFMPEG.md](FFMPEG.md) for the full list. In short, tested on Linux: the converter on the one real DXV file (Normal Quality) and on stand-in files for High Quality and alpha (the YCoCg path, alpha kept with ProRes), the cache, the manager with its modes, queue, cancel and eviction (`nvj_convert_tests`, also under ThreadSanitizer without a warning), the archive reader, the install with real archives and a real download, and playback of an original and its copy in the benchmark. Not tested: real DXV High Quality or alpha files, DXV files of 1080p or 4K (so no processor figure for them), the switch from original to copy in the interactive program by hand, the notice cards and the settings page in use, a real graphics card, and everything that runs only on Windows (the download with WinHTTP, loading the installed DLLs).

The GPU video pipeline audit (v0.31.0): see [ADR 0024](adr/0024-video-pipeline-audit-and-measurement.md). Tested on Linux with software OpenGL: nine colour space test clips (601, 709, 2020, limited, full, 8 and 10 bit, 4:2:2, 4:4:4, PQ and HLG) against FFmpeg's conversion, the HDR detection, the first picture time and the upload percentiles, and `--video-selftest tests/data` (now also in the CI). Not tested: hardware decoding, zero copy, HDR files from real sources, chroma siting, anything on a real graphics card, on Windows at run time or next to VRChat.

Tested on Linux with FFmpeg 6.1 and software OpenGL (llvmpipe): everything above except hardware decoding, including the thumbnails, the transparency over other layers, the real OpenGL upload of every test clip (HAP, HAP Alpha, HAP Q, chunked and uncompressed HAP, 8 bit and 10 bit H.264 and HEVC, ProRes with alpha) compared with the processor path (`NyrexVJ --video-selftest tests/data`), looping and seeking, and several videos at once in 1080p and 4K. On Windows (MSVC, the build workflow) with the FFmpeg 8.1 headers and DLLs: the build and the decode tests. The Windows-only code was also compiled with MinGW as a check.

The playback control (play head, reverse, exact seek, range, loop modes, beat sync, prepared clips) was tested with the unit tests, the index videos, an end to end run with software OpenGL on a virtual display and the switching benchmark above, all with software decoding. Not tested: backwards playback with hardware decoding, long videos with long key frame intervals in reverse for minutes, and everything on Windows at run time.

The path diagnosis (0.110.0, [ADR 0132](adr/0132-video-path-diagnosis-adapter-match-lifetime-counters-and-a-measurement-protocol.md)) was tested on Linux with software OpenGL and no hardware decoder: the choice function with a table of cases and made up lists of cards, the match of the cards, the report as text and JSON, the reasons of real clips (ProRes, a stream with alpha, H.264 with Prefer hardware on a computer with no hardware decoder, HAP with the option off), the release of pictures, buffers and decoders after switches and resets (`nvj_media_path_tests`), and the protocol script (25 Python tests). Not tested: a real hardware decoder or card, the match of two real cards, Windows at run time, and the new lines and the button on a screen.

Not tested, because it needs hardware that was not available: hardware decoding on a real graphics card (D3D11VA, DXVA2, NVDEC/CUDA, VA-API, QSV), real graphics card frame times, starting NyrexVJ itself on Windows with video clips, and anything in VR or next to VRChat. The code for these paths is written against the FFmpeg interfaces and falls back to the processor when something fails, but expect to need corrections after the first run on real hardware, and please report them.
