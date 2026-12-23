# Third-party licenses

NyrexVJ itself is MIT licensed (see [LICENSE](LICENSE)). The components below are part of the program or are loaded by it. The release archives contain this file.

| Component | Version | License | How it is used |
| --- | --- | --- | --- |
| [GLFW](https://www.glfw.org/) | 3.4 | zlib/libpng | Compiled into the program |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.0 (docking) | MIT | Compiled into the program |
| [nlohmann/json](https://github.com/nlohmann/json) | bundled copy | MIT | Compiled into the program |
| [stb_image, stb_image_write](https://github.com/nothings/stb) | bundled copy | MIT or public domain | Compiled into the program |
| [NanoSVG](https://github.com/memononen/nanosvg) | commit 239e102 | zlib | Headers in `third_party/nanosvg/`, compiled into the program to load SVG files as masks |
| [QR Code generator](https://github.com/nayuki/QR-Code-generator) (C++) | commit 9a217d4 | MIT | Sources in `third_party/qrcodegen/`, compiled into the program for the QR Code clip |
| [GL Transitions](https://github.com/gl-transitions/gl-transitions) | 215 shader files, commit e3b8076 | MIT, two files BSD 2-Clause and BSD 3-Clause | Shader files in `third_party/gl-transitions/`, packed into the program as transitions |
| [glad](https://github.com/Dav1dde/glad) | generated loader | (WTFPL or CC0-1.0) and Apache-2.0 | Compiled into the program |
| [Spout2](https://github.com/leadedge/Spout2) | 2.007.017 | BSD 2-Clause | Compiled into the Windows program only |
| [Syphon-Framework](https://github.com/Syphon/Syphon-Framework) | commit f476167 (OpenGL part) | BSD 3-Clause | Compiled into the macOS program only |
| [miniaudio](https://github.com/mackron/miniaudio) | 0.11.26 | Public domain (Unlicense) or MIT-0 | Compiled into the macOS program only, for audio input and clip sound through Core Audio |
| [Snappy](https://github.com/google/snappy) | 1.2.2 | BSD 3-Clause | Linked into the FFmpeg libraries of the macOS app only (HAP encoder) |
| [meshoptimizer](https://github.com/zeux/meshoptimizer) | 1.3 | MIT | Decoder sources compiled into the program (CMake option `NYREXVJ_MESHOPT`, on by default) |
| [Draco](https://github.com/google/draco) | 1.5.7 | Apache-2.0 | Decoder compiled into the program only when built with `NYREXVJ_DRACO=ON` (off by default, not in the release files) |
| [U²-Net-P model file](https://github.com/xuebinqin/U-2-Net) (`u2netp.onnx`) | weights as published in the rembg release v0.0.0 | Apache-2.0 (LICENSE of the U-2-Net project) | Not part of the program and not in the release files. Downloaded once into the user data folder, only after the person agreed, when the AI model of person detection is chosen; checked with SHA-256 before every use |
| [CLAP](https://github.com/free-audio/clap) headers | 1.2.11 | MIT | Headers in `third_party/clap/`, compiled into the program for loading CLAP audio plug-ins; the licence text is in `third_party/clap/LICENSE` |
| [VST3 pluginterfaces](https://github.com/steinbergmedia/vst3_pluginterfaces) | 3.8 (commit 4f547e8) | MIT | Interface headers and two source files in `third_party/vst3/pluginterfaces/`, compiled into the program for loading VST3 audio plug-ins; the licence text is in `third_party/vst3/pluginterfaces/LICENSE.txt` |
| [FFGL](https://github.com/resolume/ffgl) interface values | FFGL 2 | BSD-3-Clause (the SDK) | No file of the SDK is in the repository. `src/render/ffgl_host.cpp` uses the function codes, structure layouts and constants of the FFGL 2 interface, which a host needs to talk to a plug-in |
| [MiDaS v2.1 small model file](https://github.com/isl-org/MiDaS) (`midas_v21_small.onnx`) | release v2_1, `model-small.onnx` | MIT (LICENSE of the MiDaS project) | Not part of the program and not in the release files. Downloaded once into the user data folder, only after the person agreed, when depth for the depth effects is switched on; checked with SHA-256 before it is used |
| [Ableton Link](https://github.com/Ableton/link) | 4.1.1 and 5.0 beta 3 tried | GPL-2.0-or-later (or a separate licence from Ableton) | Not in the repository, not downloaded by CMake, not in the release files. Linked only when you build with `NYREXVJ_ABLETON_LINK=ON` and your own copy of the SDK. A program built so is GPL. Also inside the separate Link bridge program, which NyrexVJ downloads only after the person accepted the GPL |
| [asio (standalone)](https://github.com/chriskohlhoff/asio) | the submodule of the Ableton Link SDK | Boost Software License 1.0 | Not in the repository, not in the release files. Part of the Link SDK inside the separate bridge program (its release carries the licence text) or in a build with `NYREXVJ_ABLETON_LINK=ON` |
| [FFmpeg](https://ffmpeg.org/) | 8.x | LGPL 2.1 or later (use the LGPL build) | Headers are used to build the program. On Windows and Linux the libraries are not included and not linked, they are loaded at run time from files you provide. The macOS app contains LGPL shared libraries of FFmpeg n8.1.4 in `Contents/Frameworks`, built without changes from the [FFmpeg sources](https://github.com/FFmpeg/FFmpeg/tree/n8.1.4) by `scripts/build_ffmpeg_macos.sh`, with the licence text as `FFmpeg-LICENSE.txt` next to them. They are loaded at run time like on the other systems and can be replaced |
| NDI runtime (Vizrt) | any | Proprietary | Not included. Loaded at run time from the runtime you install |
| PulseAudio client library | any | LGPL 2.1 or later | Linux only, not included, loaded at run time |
| ALSA library | any | LGPL 2.1 or later | Linux only, not included, loaded at run time |
| libcurl | any | curl license | Linux and macOS (the copy that comes with macOS), not included, loaded at run time for the updater |
| OpenSSL 3 | any | Apache-2.0 | Not included. Loaded at run time for encrypted collaboration; on macOS from Homebrew or MacPorts |
| Two Resolume composition files ([tijnisfijn/resolume-composition-converter](https://github.com/tijnisfijn/resolume-composition-converter), [Lucation321/kosmik-vj-pack](https://github.com/Lucation321/kosmik-vj-pack)) | commits `c5a29ef`, `8525ad0` | MIT | Test data only, in `tests/data/resoport/`. Not compiled into the program, not in the release files |

Libraries that are not included are opened with `dlopen` or `LoadLibrary` after the program started. NyrexVJ declares the few types and functions it needs for PulseAudio, ALSA, libcurl and NDI itself. For FFmpeg only the headers are used while building. None of these libraries is linked into or shipped with the program, so they stay separate works under their own licenses.

## GLFW

```text
Copyright (c) 2002-2006 Marcus Geelnard

Copyright (c) 2006-2019 Camilla Löwy

This software is provided 'as-is', without any express or implied
warranty. In no event will the authors be held liable for any damages
arising from the use of this software.

Permission is granted to anyone to use this software for any purpose,
including commercial applications, and to alter it and redistribute it
freely, subject to the following restrictions:

1. The origin of this software must not be misrepresented; you must not
   claim that you wrote the original software. If you use this software
   in a product, an acknowledgment in the product documentation would
   be appreciated but is not required.

2. Altered source versions must be plainly marked as such, and must not
   be misrepresented as being the original software.

3. This notice may not be removed or altered from any source
   distribution.
```

## Dear ImGui

```text
The MIT License (MIT)

Copyright (c) 2014-2026 Omar Cornut

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## nlohmann/json

```text
MIT License 

Copyright (c) 2013-2022 Niels Lohmann

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## stb_image and stb_image_write

Sean Barrett and contributors. Either license applies:

```text
ALTERNATIVE A - MIT License
Copyright (c) 2017 Sean Barrett
Permission is hereby granted, free of charge, to any person obtaining a copy of
this software and associated documentation files (the "Software"), to deal in
the Software without restriction, including without limitation the rights to
use, copy, modify, merge, publish, distribute, sublicense, and/or sell copies
of the Software, and to permit persons to whom the Software is furnished to do
so, subject to the following conditions:
The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
------------------------------------------------------------------------------
ALTERNATIVE B - Public Domain (www.unlicense.org)
This is free and unencumbered software released into the public domain.
Anyone is free to copy, modify, publish, use, compile, sell, or distribute this
software, either in source code form or as a compiled binary, for any purpose,
commercial or non-commercial, and by any means.
In jurisdictions that recognize copyright laws, the author or authors of this
software dedicate any and all copyright interest in the software to the public
domain. We make this dedication for the benefit of the public at large and to
the detriment of our heirs and successors. We intend this dedication to be an
overt act of relinquishment in perpetuity of all present and future rights to
this software under copyright law.
THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER LIABILITY, WHETHER IN AN
ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM, OUT OF OR IN CONNECTION
WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE SOFTWARE.
```

## glad

The OpenGL loader in `third_party/glad` was generated with glad 2. Its source header names the licenses: `(WTFPL OR CC0-1.0) AND Apache-2.0`. The Apache-2.0 part covers text taken from the Khronos API registry, its license text is at https://www.apache.org/licenses/LICENSE-2.0 .

## Spout2

Spout2 by Lynn Jarvis and contributors is used in the Windows program only. License: BSD 2-Clause. The full text is in the Spout2 repository: https://github.com/leadedge/Spout2/blob/master/LICENSE

## Syphon

The OpenGL server, client and directory of Syphon-Framework are compiled into the macOS program.

```text
Syphon Framework License:

Copyright 2010 bangnoise (Tom Butterworth) & vade (Anton Marini).
All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are met:

* Redistributions of source code must retain the above copyright
notice, this list of conditions and the following disclaimer.

* Redistributions in binary form must reproduce the above copyright
notice, this list of conditions and the following disclaimer in the
documentation and/or other materials provided with the distribution.

* Neither the name of the Syphon Project nor the names of its contributors
may be used to endorse or promote products derived from this software
without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND
ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED
WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE
DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDERS BE LIABLE FOR ANY
DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
(INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS
SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## miniaudio

miniaudio by David Reid is compiled into the macOS program. It is available under the Unlicense (public domain) or MIT No Attribution, NyrexVJ uses it under the Unlicense: https://github.com/mackron/miniaudio/blob/master/LICENSE

## Snappy

Snappy by Google is linked into the FFmpeg libraries of the macOS app for the HAP encoder. License: BSD 3-Clause, the full text is at https://github.com/google/snappy/blob/main/COPYING

## meshoptimizer

```text
MIT License

Copyright (c) 2016-2026 Arseny Kapoulkine

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

## Draco

Draco is licensed under the Apache License, Version 2.0 (<https://www.apache.org/licenses/LICENSE-2.0>), Copyright The Draco Authors. It is only part of builds made with `-DNYREXVJ_DRACO=ON`; the full license text is in the source of Draco (`LICENSE`).

## U²-Net-P model file

The segmentation network U²-Net (<https://github.com/xuebinqin/U-2-Net>) is published under the Apache License, Version 2.0 (<https://www.apache.org/licenses/LICENSE-2.0>); the LICENSE file of the project says so. NyrexVJ does not contain the file `u2netp.onnx` and does not ship it: the person downloads it once, after agreeing on the settings page, from the release files of the rembg project (<https://github.com/danielgatis/rembg/releases/tag/v0.0.0>). The code that reads and runs the file is NyrexVJ's own (`src/core/onnx_lite.cpp`) and contains no code of U²-Net, rembg or ONNX Runtime. The weights file has no licence text of its own that was found; this is an open point in [ADR 0086](docs/adr/0086-optional-local-ai-model-for-person-segmentation.md).

## CLAP headers

The CLAP headers (<https://github.com/free-audio/clap>, version 1.2.11) are in `third_party/clap/clap/` with their licence in `third_party/clap/LICENSE`: MIT License, Copyright (c) 2021 Alexandre BIQUE. They are compiled into the program.

## VST3 pluginterfaces

The interface files of the Steinberg VST3 SDK (<https://github.com/steinbergmedia/vst3_pluginterfaces>, version 3.8, commit 4f547e8) are in `third_party/vst3/pluginterfaces/` (folders `base`, `vst` and `gui`) with their licence in `third_party/vst3/pluginterfaces/LICENSE.txt`: MIT License, Copyright (c) 2026, Steinberg Media Technologies GmbH. The headers and the two files `base/funknown.cpp` and `base/coreiids.cpp` are compiled into the program. VST is a trademark of Steinberg Media Technologies GmbH; NyrexVJ does not use the VST logo.

## NanoSVG

NanoSVG (<https://github.com/memononen/nanosvg>, commit 239e102) is in `third_party/nanosvg/` with its licence in `third_party/nanosvg/LICENSE.txt`: zlib licence, Copyright (c) 2013-14 Mikko Mononen. The two headers are compiled into the program without changes.

## QR Code generator

The C++ version of the QR Code generator library by Project Nayuki (<https://github.com/nayuki/QR-Code-generator>, commit 9a217d4) is in `third_party/qrcodegen/` with its licence in `third_party/qrcodegen/LICENSE.txt`: MIT License, Copyright (c) Project Nayuki. The files are compiled into the program without changes.

## GL Transitions

Shader files of the [gl-transitions](https://github.com/gl-transitions/gl-transitions) project in `third_party/gl-transitions/`, packed into the program. 215 files of the repository, each with a licence line of its own. Three are changed, the others are as in the repository: `AccretionDisk.glsl`, `Blossom.glsl` and `CylinderRoll.glsl` compute small angles with formulas of their own, so they start with the old and end with the new picture on every graphics driver. 213 are under the MIT licence of the project:

```text
Copyright (c) 2017-present gl-transitions contributors

Permission is hereby granted, free of charge, to any person obtaining a copy
of this software and associated documentation files (the "Software"), to deal
in the Software without restriction, including without limitation the rights
to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
copies of the Software, and to permit persons to whom the Software is
furnished to do so, subject to the following conditions:

The above copyright notice and this permission notice shall be included in all
copies or substantial portions of the Software.

THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
SOFTWARE.
```

Authors and their files:

| Author | Files |
| --- | --- |
| 0gust1 | SimpleZoom |
| Adrian Purser | Bounce |
| Anastasia Dunbar | FilmBurn |
| Ben Lucas | StarWipe, StaticFade, StaticWipe |
| Ben Zhang | Overexposure |
| bobylito | PolkaDotsCurtain |
| Boundless | PowerKaleido |
| Brandon Anzaldi | TvStatic |
| bread | GlitchFlicker, Revolve, StripDatamoshGlitch |
| dycm8009 | ZoomInCircles |
| Eke Péter | CrossWarp |
| Fabien Benetou | WindowBlinds |
| Fernando Kuteken | CircleIris, ClockWipe, Hexagonalize, MultiplyBlend, RotateScaleFade |
| Gaëtan Renaudeau | Directional |
| gre | AccretionDisk, Anaglyph, ApertureWipe, Arcing, ArrowWipe, Ascii, BadBytes, BandWipe, BloomDissolve, Blossom, BokehDissolve, BrushWipe, CameraShake, Capsules, CellDissolve, CheckerWave, Chrysanthemum, CircleBurst, CircleOpen, CodeRain, ColorPanelWipe, ColorPhase, ColorPowder, Comb, ComicPanels, Crumple, CryoJets, Cube, Curtains, CurvedWipe, CylinderRoll, Denoise, DiamondWipe, DirectionalWipe, DiscCascade, Disintegrate, DitherDissolve, Doorway, DotMatrix, EchoSlide, EqualizerWipe, EuclidSquares, FacetedGlass, FadeColor, FadeGrayscale, FallOver, Filament, FilmDissolve, FilmLeader, Fisheye, FlameJets, FlameWipe, FlashFade, ForceField, FrostWipe, Girih, Globe, GoldenSpiral, GooeyWipe, GravityLens, Halftone, HeartWipe, HeatHaze, HilbertWipe, Hologram, Honeycomb, HoneycombFill, HoneyDrip, HorizontalHold, HyperbolicMosaic, ImpactFrames, InkBleed, InsideCube, InterlaceWipe, Jackhammer, KickSnare, KineticStripes, LavaLamp, LedWall, LensFlare, LightningFlash, LightningRift, LightRays, LightStreaks, LightWipe, LiquidFill, MoireWipe, MotionDrift, Multitude, NeonTrails, Oscilloscope, PaperTear, ParallaxSlices, PenroseWipe, Pixelize, PixelStretch, PlasmaDissolve, PlasmaGlobe, PlusWipe, PopIn, PrimaryLights, Prisms, PuzzleCube, QuadtreeBlocks, Quicksilver, RadarSweep, RainbowLanes, RainPuddle, RandomSquares, Reassemble, ReededGlass, Refraction, RibbonTwist, RingSpin, RingsWipe, Ripple, SawtoothWipe, Shred, SlashSplit, SlidingGrid, SlitScan, SlotReels, SmokeDissolve, SnakeBlockWipe, SoapFilm, SparkCurtain, Sparkler, SpectralTrails, Spectrum, SpeedLines, SpiralBlockWipe, SpiralWipe, SplatterWipe, SplitFlap, SquaresWipe, Squeeze, StarTrails, StretchSlide, StrobeToss, Swap, TileBlast, TileRings, Torsion, TriangleFlip, TruchetWipe, Tunnel, TvRoll, TvTurnOff, VhsTracking, Vortex, WarpSpeed, WaveWipe, WhipPan, WhipSpin, WhipTilt, Wind, WindowSlices, Wormhole, XorSquares, XorWipe |
| Gunnar Roth | GlitchMemories |
| Hewlett-Packard | InvertedPageCurl (BSD 3 Clause) |
| hjm1fb | GlowDissolve |
| hong | BookFlip |
| lbl | Shatter |
| lql | Chessboard |
| Matt DesLauriers | GlitchDisplace |
| mernking (gitlab.com/Godswork) | TvLostSignal |
| mikolalysenko | Dreamy |
| numb3r23 | TilesWave |
| nwoeanhinnogaehr | Fold, HsvFade, Kaleidoscope, SimpleFlip |
| OllyOllyOlly | SplitSlideInHorizontal, SplitSlideInVertical, SplitSlideOutHorizontal, SplitSlideOutVertical |
| paniq | Morph |
| Paweł Płóciennik | WaterDrop |
| pschroen | DirectionalWarp |
| pthrasher | Crosshatch |
| rectalogic | CrossZoom |
| Sergey Kosarevsky | Swirl |
| Ted Schundler | StereoViewer (BSD 2 Clause) |
| TimDonselaar | GridFlip |
| towrabbit | NoiseDissolve |
| Woohyun Kim | EdgeGlow |
| Xaychru | Mosaic, RadialWipe |
| Yoni Maltsman @friendlyspinach | GlitchBands |
| Zeh Fernando | DoomMelt, DreamyZoom |

InvertedPageCurl (BSD 3-Clause):

```text
Copyright (c) 2010 Hewlett-Packard Development Company, L.P. All rights reserved.

Redistribution and use in source and binary forms, with or without
modification, are permitted provided that the following conditions are
met:

   * Redistributions of source code must retain the above copyright
     notice, this list of conditions and the following disclaimer.
   * Redistributions in binary form must reproduce the above
     copyright notice, this list of conditions and the following disclaimer
     in the documentation and/or other materials provided with the
     distribution.
   * Neither the name of Hewlett-Packard nor the names of its
     contributors may be used to endorse or promote products derived from
     this software without specific prior written permission.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
"AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
(INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

StereoViewer (BSD 2-Clause):

```text
Copyright (c) 2016, Theodore K Schundler
All rights reserved.

Redistribution and use in source and binary forms, with or without modification, are permitted provided that the following conditions are met:

1. Redistributions of source code must retain the above copyright notice, this list of conditions and the following disclaimer.

2. Redistributions in binary form must reproduce the above copyright notice, this list of conditions and the following disclaimer in the documentation and/or other materials provided with the distribution.

THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT HOLDER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
```

## FFGL interface

FFGL (<https://github.com/resolume/ffgl>) is published by Resolume under the BSD-3-Clause licence, as its repository page says. NyrexVJ contains no file of the FFGL SDK. To load an FFGL 2 plug-in, `src/render/ffgl_host.cpp` uses the numbers of the interface (function codes, parameter types, return values) and the layout of the structures that are passed to the plug-in, written for NyrexVJ.

## MiDaS model file

The depth network MiDaS (<https://github.com/isl-org/MiDaS>) is published under the MIT License (<https://github.com/isl-org/MiDaS/blob/master/LICENSE>), Copyright (c) 2019 Intel ISL (Intel Intelligent Systems Lab). NyrexVJ does not contain the file and does not ship it: the person downloads `model-small.onnx` of the release v2_1 once, after agreeing on the settings page, and NyrexVJ saves it as `models/depth/midas_v21_small.onnx` after checking its size (66,764,249 bytes) and SHA-256. The code that reads and runs it is NyrexVJ's own (`src/core/onnx_lite.cpp`).

## ResoPort test files

`tests/data/resoport/` holds two Resolume composition files that `nvj_resoport_tests` reads. Both come from public repositories under the MIT licence, and the licence texts are next to the files (`LICENSE-resolume-composition-converter.txt`, copyright 2025 tijnisfijn; `LICENSE-kosmik-vj-pack.txt`, copyright 2026 Lucation321). They are test data: they are not compiled into the program, not installed and not in the release files. The first file has one change, the user name in eight recorded media paths was replaced by `example`. [tests/data/resoport/README.md](tests/data/resoport/README.md) says where each file comes from.

## Ableton Link

The Ableton Link SDK is licensed under the GNU General Public License, version 2 or later, Copyright Ableton AG (<https://github.com/Ableton/link>). Ableton offers a separate licence for proprietary software (link-devs@ableton.com). NyrexVJ does not contain the SDK. A program that you build with `-DNYREXVJ_ABLETON_LINK=ON` contains it and is, as a whole, covered by the GPL; whoever passes such a build on has to follow the GPL. The name "Ableton Link" is used as described in the Ableton Link Integration Guidelines that come with the SDK.

The separate Link bridge program (https://github.com/MarlonXDev/nyrexvj-link-bridge, Copyright MarlonXFurry) contains the SDK and is licensed under the GNU General Public License, version 2 or later; its licence text, its third-party notices and a source archive with the SDK are in every release of that repository. The adapter plugin `plugins/link-bridge-adapter` and the protocol header `nyrexvj_link_ipc.h` are MIT like the rest of NyrexVJ and contain no Link code; the bridge includes a copy of the header. The standalone asio library that comes with the SDK is licensed under the Boost Software License 1.0 (<https://www.boost.org/LICENSE_1_0.txt>). The NyrexVJ download does not contain the bridge. NyrexVJ shows the text of the GPL version 2 and downloads the bridge only after the user has accepted it, then starts it as a separate program. This arrangement is meant to keep the two licences apart. It is a description, **not legal advice and not a statement that the arrangement is compatible with the GPL**; whoever distributes the bridge has to follow the GPL for it.
