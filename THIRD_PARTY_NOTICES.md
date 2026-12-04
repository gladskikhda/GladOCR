# Third-Party Notices

GladOCR is licensed under the **GNU General Public License v3.0**. This document
lists the third-party software that GladOCR uses, bundles, or links against, and
the licenses that govern it. Each component's full license text is kept in the
[`licenses/`](licenses/) directory. The last section names the tooling behind
the artifacts the release publishes — tools the application does not link
against.

| Component      | Used for                                | License     | License text                   |
| -------------- | --------------------------------------- | ----------- | ------------------------------ |
| Qt             | Core / GUI app framework (incl. Qt PDF) | LGPL-3.0    | [`licenses/Qt-LGPLv3`](licenses/Qt-LGPLv3) |
| Qt WebEngine   | Markdown/LaTeX preview                    | LGPL-3.0    | [`licenses/Qt-LGPLv3`](licenses/Qt-LGPLv3) |
| Chromium       | Bundled inside Qt WebEngine             | BSD-3-Clause| [`licenses/Chromium-LICENSE.txt`](licenses/Chromium-LICENSE.txt) |
| marked         | Markdown → HTML in the preview          | MIT         | [`licenses/marked-LICENSE.txt`](licenses/marked-LICENSE.txt) |
| KaTeX          | LaTeX rendering in the preview          | MIT         | [`licenses/KaTeX-LICENSE.txt`](licenses/KaTeX-LICENSE.txt) |
| DOMPurify      | HTML sanitization in the preview        | Apache-2.0 OR MPL-2.0 | [`licenses/DOMPurify-LICENSE.txt`](licenses/DOMPurify-LICENSE.txt) |
| Vditor (incl. Lute) | WYSIWYG Markdown editor of the work panel (`resources/editor/vditor/`, vendored 4.0.1 by `scripts/fetch-vditor-dist.sh`) | MIT | [`licenses/Vditor-LICENSE.txt`](licenses/Vditor-LICENSE.txt) |
| zlib           | ZIP/gzip decompression + CRC-32 in the runtime installer (`ArchiveExtractor`) | zlib License | [`licenses/zlib-LICENSE.txt`](licenses/zlib-LICENSE.txt) |
| DjVuLibre      | DjVu document decoding through `ddjvuapi` | GPL-2.0-or-later | [`licenses/DjVuLibre-COPYING`](licenses/DjVuLibre-COPYING) |
| Lucide icons   | Toolbar/block UI icons (`resources/icons/ui/`) | ISC (with MIT portions) | [`licenses/Lucide-LICENSE.txt`](licenses/Lucide-LICENSE.txt) |

---

## Qt

- **Project:** Qt (https://www.qt.io/)
- **License:** GNU Lesser General Public License v3.0 (LGPL-3.0)
- **Module of Qt:** GladOCR links against `Qt6::Core`, `Qt6::Gui`, `Qt6::Network`,
  `Qt6::Concurrent`, `Qt6::Qml`, `Qt6::Quick`, `Qt6::QuickControls2`,
  `Qt6::Pdf`, and `Qt6::WebEngineQuick`.
- **Usage:** Qt libraries are linked **dynamically**, as required by the LGPL v3.
- **License text:** [`licenses/Qt-LGPLv3`](licenses/Qt-LGPLv3)

> Note: the `Qt-LGPLv3` file contains the LGPL v3 terms that apply to the Qt
> libraries. Qt is also available under alternative commercial and open-source
> (GPLv3) licenses; see the text for details.

---

## Qt WebEngine

- **Project:** Qt WebEngine (part of the Qt framework)
- **License:** LGPL-3.0
- **Usage:** Renders the in-app Markdown/LaTeX preview. It is an optional Qt
  module and pulls in the Chromium browser engine.
- **License text:** [`licenses/Qt-LGPLv3`](licenses/Qt-LGPLv3)

---

## Chromium

- **Project:** Chromium (https://www.chromium.org/)
- **License:** BSD 3-Clause
- **Usage:** Chromium is bundled inside Qt WebEngine, which GladOCR uses for the
  Markdown/LaTeX preview. GladOCR does not install Chromium separately.
- **Copyright:** Copyright 2015 The Chromium Authors / Google LLC and contributors.
- **License text:** [`licenses/Chromium-LICENSE.txt`](licenses/Chromium-LICENSE.txt)

---

## marked

- **Project:** marked (https://github.com/markedjs/marked)
- **License:** MIT
- **Usage:** Converts Markdown to HTML in the preview. Distributed as
  `resources/preview/marked.min.js`.
- **Copyright:**
  - Copyright (c) 2018+ MarkedJS (https://github.com/markedjs/)
  - Copyright (c) 2011-2018 Christopher Jeffrey
- **License text:** [`licenses/marked-LICENSE.txt`](licenses/marked-LICENSE.txt)

---

## KaTeX

- **Project:** KaTeX (https://katex.org/)
- **License:** MIT
- **Usage:** Renders LaTeX math in the preview. Distributed under
  `resources/preview/` (`katex.min.js`, `katex.min.css`, fonts, and the
  `auto-render` contrib plugin), with a copy of its license at
  `resources/preview/KaTeX-LICENSE.txt`.
- **Copyright:** Copyright (c) 2013-2020 Khan Academy and other contributors.
- **License text:** [`licenses/KaTeX-LICENSE.txt`](licenses/KaTeX-LICENSE.txt)

---

## DOMPurify

- **Project:** DOMPurify (https://github.com/cure53/DOMPurify)
- **License:** Apache License 2.0 OR Mozilla Public License 2.0
- **Usage:** Sanitizes the HTML produced by marked (and the math-restored
  markup) before it is inserted into the preview DOM, so untrusted text from
  OCR/LLM output cannot execute scripts. Distributed under
  `resources/preview/purify.min.js`, version 3.2.4.
- **Copyright:** Copyright (c) Cure53 and other contributors.
- **License text:** [`licenses/DOMPurify-LICENSE.txt`](licenses/DOMPurify-LICENSE.txt)

---

## zlib

- **Project:** zlib (https://zlib.net/)
- **License:** zlib License
- **Usage:** The runtime installer's `ArchiveExtractor` uses zlib for ZIP
  deflate/inflate (`method 8`) with CRC-32 verification and for `.tar.gz` /
  gzip decompression of downloaded llama.cpp release archives (ADR 34).
- **Source of the library:** resolved by `find_package(ZLIB)`. On **Windows** it
  comes from **vcpkg** (triplet `x64-windows`); the dependency and the version
  it is taken from are pinned in `vcpkg.json` (the vcpkg manifest with its
  `builtin-baseline`), and `scripts/bootstrap-windows.ps1` installs it; on
  macOS/Linux the system zlib is used. It is **not** bundled into the GladOCR
  source tree.
- **Copyright:** Copyright (C) 1995-2026 Jean-loup Gailly and Mark Adler.
- **License text:** [`licenses/zlib-LICENSE.txt`](licenses/zlib-LICENSE.txt)

---

## DjVuLibre

- **Project:** DjVuLibre (https://djvu.sourceforge.net/),
  [upstream source](https://github.com/DjVuLibre/djvulibre).
- **License:** GNU General Public License **version 2 or any later version**
  (`GPL-2.0-or-later`), not GPL-2.0-only. The public
  [`libdjvu/ddjvuapi.h`](https://github.com/DjVuLibre/djvulibre/blob/master/libdjvu/ddjvuapi.h)
  explicitly grants the later-version option. This permits use under GPLv3
  in the combined GladOCR application; GladOCR remains GPLv3.
- **Usage:** Required native decoding dependency of `DjVuDocument`, used by
  `DocumentModel` for DjVu input. Linked through `DjVuLibre::DjVuLibre`;
  library source/binaries are not bundled in this repository — the Windows
  build compiles them from the pinned upstream sources into
  `build/deps/djvulibre-msvc-x64` (ADR 357).
- **Acquisition:** Unix development packages expose `ddjvuapi.pc`. On Windows
  `scripts/bootstrap-djvu-windows.ps1` builds the pinned upstream release
  (`release.3.5.30` of the canonical SourceForge repository) with MSVC x64
  through the CMake wrapper `scripts/djvulibre/CMakeLists.txt`, and
  `scripts/bootstrap-windows.ps1` calls that step. No vcpkg port is assumed:
  the checked `djvulibre` and `libdjvu` port paths returned 404. See
  [build instructions](docs/06-dev-setup.md#djvulibre-optional-enables-djvu-input).
- **Copyright notices in the public API header:** Copyright (c) 2002 Leon
  Bottou and Yann Le Cun; Copyright (c) 2001 AT&T; derived from the DjVu
  Reference Library, Copyright (c) 1999–2001 LizardTech, Inc. Other source
  files carry additional contributor notices; retain the notices from the
  exact version distributed.
- **License text:** [`licenses/DjVuLibre-COPYING`](licenses/DjVuLibre-COPYING),
  from upstream `COPYING` (GPLv2 text; the later-version grant is in the
  source headers). GladOCR's GPLv3 text is in [`LICENSE`](LICENSE).
- **Distribution:** Shipping a DLL does not avoid GPL obligations. Include
  the applicable license/copyright notices and fulfill the corresponding
  source obligations for the exact distributed library, including patches
  and build scripts. Also inventory and comply with licenses for any bundled
  transitive libraries (e.g. JPEG); Qt deployment tools alone do not complete
  native-library deployment or license compliance.

---

## Lucide icons

- **Project:** Lucide (https://lucide.dev/), via the `lucide-static` package
  v0.553.0.
- **License:** ISC, with portions derived from Feather under the MIT license.
- **Usage:** 39 monochrome 24×24 stroke SVG icons (`box`, `check`,
  `chevron-down`, `chevron-up`, `circle-check`, `clipboard-copy`, `code`,
  `file-search`, `file-text`, `folder`, `hash`, `image`, `info`, `layout-grid`,
  `layout-template`, `loader-circle`, `minus`, `monitor`, `moon`, `move`,
  `newspaper`, `play`, `plus`, `rotate-ccw`, `rotate-cw`, `scan-text`,
  `server`, `settings`, `sigma`, `square`, `sun`, `table`, `trash-2`, `type`,
  `upload`, `wand-sparkles`, `wrench`, `x`, `zap`) shipped in
  `resources/icons/ui/` and embedded through the `ui_icons` qrc resource; they
  are colorized at runtime by `src/qml/Common/Icon.qml` (ADR 151).
- **Modification:** the upstream `stroke="currentColor"` is replaced with
  `stroke="#ffffff"` in every shipped file, because the runtime colorization
  mixes the glyph by its luminance — a black glyph would keep its own color in
  every theme (ADR 298). The glyph shapes are unchanged.
- **License text:** [`licenses/Lucide-LICENSE.txt`](licenses/Lucide-LICENSE.txt),
  from upstream `LICENSE`. The upstream `<!-- @license lucide-static ... -->`
  notice at the top of each SVG file is preserved.

---

## The conversion tooling

The GGUF that the release installs for MinerU is the project's own conversion
of the vendor's weights. This section names the tools that conversion used:
the application neither links against them nor bundles them — the conversion
ran once, outside the build, and its result is the published artifact. (The
llama.cpp server the application runs is a different thing: the managed
runtime is downloaded at install time.)

- **Project:** llama.cpp (https://github.com/ggml-org/llama.cpp)
- **License:** MIT
- **Usage:** `convert_hf_to_gguf.py` converted the vendor's weights into GGUF
  and `llama-quantize` produced the quants; the tag of the commit the
  conversion ran at is recorded in the profile's `provenance` (ADR 364).
- **License text:** the MIT license of llama.cpp ships with the upstream
  repository (https://github.com/ggml-org/llama.cpp/blob/master/LICENSE).

- **Project:** PyTorch (https://github.com/pytorch/pytorch), Transformers
  (https://github.com/huggingface/transformers) and huggingface_hub
  (https://github.com/huggingface/huggingface_hub)
- **License:** BSD-3-Clause (PyTorch), Apache-2.0 (Transformers and
  huggingface_hub)
- **Usage:** the environment the conversion ran in — `huggingface_hub` fetches
  the vendor's weights, `transformers` reads the model's configuration and
  `torch` loads the weights.
- **License text:** the Apache License 2.0 text is in
  [`licenses/DOMPurify-LICENSE.txt`](licenses/DOMPurify-LICENSE.txt) (its
  Apache part); the upstream texts are at
  https://github.com/pytorch/pytorch/blob/main/LICENSE,
  https://github.com/huggingface/transformers/blob/main/LICENSE and
  https://github.com/huggingface/huggingface_hub/main/LICENSE.

- **The weights:** `opendatalab/MinerU2.5-Pro-2605-1.2B` (Apache-2.0), the
  source the project's GGUF was converted from — the revision and the sha256
  of the weights are in
  [`licenses/MinerU-LICENSE.txt`](licenses/MinerU-LICENSE.txt).
