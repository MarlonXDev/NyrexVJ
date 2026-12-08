# Third-party licenses

NyrexVJ itself is MIT licensed (see [LICENSE](LICENSE)). The components below are part of the program or are loaded by it. The release archives contain this file.

| Component | Version | License | How it is used |
| --- | --- | --- | --- |
| [GLFW](https://www.glfw.org/) | 3.4 | zlib/libpng | Compiled into the program |
| [Dear ImGui](https://github.com/ocornut/imgui) | 1.93.0 (docking) | MIT | Compiled into the program |
| [nlohmann/json](https://github.com/nlohmann/json) | bundled copy | MIT | Compiled into the program |
| [stb_image, stb_image_write](https://github.com/nothings/stb) | bundled copy | MIT or public domain | Compiled into the program |
| [glad](https://github.com/Dav1dde/glad) | generated loader | (WTFPL or CC0-1.0) and Apache-2.0 | Compiled into the program |
| [Spout2](https://github.com/leadedge/Spout2) | 2.007.017 | BSD 2-Clause | Compiled into the Windows program only |
| [meshoptimizer](https://github.com/zeux/meshoptimizer) | 1.3 | MIT | Decoder sources compiled into the program (CMake option `NYREXVJ_MESHOPT`, on by default) |
| [Draco](https://github.com/google/draco) | 1.5.7 | Apache-2.0 | Decoder compiled into the program only when built with `NYREXVJ_DRACO=ON` (off by default, not in the release files) |
| [U²-Net-P model file](https://github.com/xuebinqin/U-2-Net) (`u2netp.onnx`) | weights as published in the rembg release v0.0.0 | Apache-2.0 (LICENSE of the U-2-Net project) | Not part of the program and not in the release files. Downloaded once into the user data folder, only after the person agreed, when the AI model of person detection is chosen; checked with SHA-256 before every use |
| [Ableton Link](https://github.com/Ableton/link) | 4.1.1 and 5.0 beta 3 tried | GPL-2.0-or-later (or a separate licence from Ableton) | Not in the repository, not downloaded by CMake, not in the release files. Linked only when you build with `NYREXVJ_ABLETON_LINK=ON` and your own copy of the SDK. A program built so is GPL. Also inside the separate Link bridge program, which NyrexVJ downloads only after the person accepted the GPL |
| [asio (standalone)](https://github.com/chriskohlhoff/asio) | the submodule of the Ableton Link SDK | Boost Software License 1.0 | Not in the repository, not in the release files. Part of the Link SDK inside the separate bridge program (its release carries the licence text) or in a build with `NYREXVJ_ABLETON_LINK=ON` |
| [FFmpeg](https://ffmpeg.org/) | 8.x | LGPL 2.1 or later (use the LGPL build) | Headers are used to build the program. The libraries are not included and not linked, they are loaded at run time from files you provide |
| NDI runtime (Vizrt) | any | Proprietary | Not included. Loaded at run time from the runtime you install |
| PulseAudio client library | any | LGPL 2.1 or later | Linux only, not included, loaded at run time |
| ALSA library | any | LGPL 2.1 or later | Linux only, not included, loaded at run time |
| libcurl | any | curl license | Linux only, not included, loaded at run time for the updater |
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

## ResoPort test files

`tests/data/resoport/` holds two Resolume composition files that `nvj_resoport_tests` reads. Both come from public repositories under the MIT licence, and the licence texts are next to the files (`LICENSE-resolume-composition-converter.txt`, copyright 2025 tijnisfijn; `LICENSE-kosmik-vj-pack.txt`, copyright 2026 Lucation321). They are test data: they are not compiled into the program, not installed and not in the release files. The first file has one change, the user name in eight recorded media paths was replaced by `example`. [tests/data/resoport/README.md](tests/data/resoport/README.md) says where each file comes from.

## Ableton Link

The Ableton Link SDK is licensed under the GNU General Public License, version 2 or later, Copyright Ableton AG (<https://github.com/Ableton/link>). Ableton offers a separate licence for proprietary software (link-devs@ableton.com). NyrexVJ does not contain the SDK. A program that you build with `-DNYREXVJ_ABLETON_LINK=ON` contains it and is, as a whole, covered by the GPL; whoever passes such a build on has to follow the GPL. The name "Ableton Link" is used as described in the Ableton Link Integration Guidelines that come with the SDK.

The separate Link bridge program (https://github.com/MarlonXDev/nyrexvj-link-bridge, Copyright MarlonXFurry) contains the SDK and is licensed under the GNU General Public License, version 2 or later; its licence text, its third-party notices and a source archive with the SDK are in every release of that repository. The adapter plugin `plugins/link-bridge-adapter` and the protocol header `nyrexvj_link_ipc.h` are MIT like the rest of NyrexVJ and contain no Link code; the bridge includes a copy of the header. The standalone asio library that comes with the SDK is licensed under the Boost Software License 1.0 (<https://www.boost.org/LICENSE_1_0.txt>). The NyrexVJ download does not contain the bridge. NyrexVJ shows the text of the GPL version 2 and downloads the bridge only after the user has accepted it, then starts it as a separate program. This arrangement is meant to keep the two licences apart. It is a description, **not legal advice and not a statement that the arrangement is compatible with the GPL**; whoever distributes the bridge has to follow the GPL for it.
