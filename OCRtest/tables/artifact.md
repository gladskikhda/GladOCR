## The artifact that was measured

The row "MinerU2.5-Pro, Q8_0 (the project's own conversion)" of the table
stand's result is the project's own conversion of the vendor's weights,
published under the project's control (ADR 364). The other artifact is the
community's own packaging of the same weights.

**the project's own conversion** — the repository `gladskikh/MinerU2.5-Pro-2605-1.2B-GGUF`,
converted from `opendatalab/MinerU2.5-Pro-2605-1.2B` (Apache-2.0) with
llama.cpp b8100.
The source revision: `08aaea840498d49ce16247b6263196cf02814885`.

| file | size (bytes) | sha256 |
| --- | --- | --- |
| `MinerU2.5-Pro-2605-1.2B.Q8_0.gguf` | 531066400 | `7839bb20f324cae760969badfc493f9384751aa62aa664877556f6da1b095b3a` |
| `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` | 709409504 | `2b339d1483bc6ca8f097e7a2b1f9042aeeb2ceea7db01a94c10e77316e538e8e` |

**the community packaging** — the repository `mradermacher/MinerU2.5-Pro-2605-1.2B-GGUF`,
converted from `opendatalab/MinerU2.5-Pro-2605-1.2B` (Apache-2.0) with
llama.cpp, the community's own conversion and quantization.

| file | size (bytes) | sha256 |
| --- | --- | --- |
| `MinerU2.5-Pro-2605-1.2B.Q8_0.gguf` | 531066976 | `f4718f8db27028b2d45ae14c46c56adf180b5df5a675fa1af7ac759ebfe4b09a` |
| `MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf` | 709409600 | `b6c08ab50352677f7396af45ee60682f353f55488e26911d8154bfc37514d3f8` |

### The comparison with the community packaging

The two artifacts hold **the same weights**: every one of the tensors of
the model and of the projector is byte-identical to the community
packaging's. The answers follow the weights — the table replies are
byte-identical on every crop, and the layout pass gives the same block
count on every corpus page (and the same bytes).

The comparison is reproducible from the repository:

    python3 OCRtest/tables/compare-gguf.py \
        /Users/gladskikh/Documents/GitHub/GladOCR/tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.Q8_0.gguf \
        /Users/gladskikh/Library/Application Support/GladOCR/GladOCR/models/mradermacher__MinerU2.5-Pro-2605-1.2B-GGUF/MinerU2.5-Pro-2605-1.2B.Q8_0.gguf

    python3 OCRtest/tables/compare-gguf.py \
        /Users/gladskikh/Documents/GitHub/GladOCR/tmp/convert-mineru/out/MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf \
        /Users/gladskikh/Library/Application Support/GladOCR/GladOCR/models/mradermacher__MinerU2.5-Pro-2605-1.2B-GGUF/MinerU2.5-Pro-2605-1.2B.mmproj-Q8_0.gguf

    tensors: 290 vs 290; common: 290
    identical tensors: 290 of 290
    bytes compared: 525120000
    SAME WEIGHTS

    tensors: 520 vs 520; common: 520
    identical tensors: 520 of 520
    bytes compared: 709379584
    SAME WEIGHTS

The table replies of the two artifacts are byte-identical on 8 of
the 8 crops.

### The layout pass over the orientation corpus

The block counts of the ten pages: the app's markup pass — the page squashed
to 1036×1036 (`src/app/LayoutController.cpp`), the layout role's system
message and request parameters (`docs/13-model-mineru.md` §4), the server
started with `--special`, the blocks counted the way `MinerULayoutParser`
counts them. The stand is `layout-blocks.py`.

| page | the project's own conversion | the community packaging |
| --- | --- | --- |
| `0_0_eq_easy.png` | 6 | 6 |
| `1_1_text_2_columns.png` | 21 | 21 |
| `2_2_eq_hard.png` | 18 | 18 |
| `3_3_eq_medium.png` | 16 | 16 |
| `4_4_eq_hard2.png` | 51 | 51 |
| `5_5_eq_insane.png` | 40 | 40 |
| `6_6_eq_table_easy.png` | 8 | 8 |
| `7_7_eq_table_hard.png` | 3 | 3 |
| `8_8_eq_table_insane.png` | 17 | 17 |
| `9_9_tables.png` | 15 | 15 |

The stand's page is Pillow's LANCZOS resize to the same 1036×1036 square;
the app's is Qt's smooth resize (`src/app/LayoutController.cpp:103`). The two
resamplings give different pixels, so the numbers above are the stand's
approximation of the app's markup. The comparison of the two artifacts is
unaffected: their replies are byte-identical, so any counting rule gives the
same numbers for both.

### The table's numbers and ADR 360

The table's scores are one session's numbers: the stand ran over the four
models (the report's five rows: MinerU in two packagings) in one session on
this machine, over the replies cached in `work/cache/`. ADR 360 and ADR 361
record them — 95 % for PaddleOCR-VL-1.8, 94 % for MinerU, 88 % for Granite
Vision 5.0 and 79 % for GLM-OCR. The earlier session's figures (91 % / 90 % /
85 % / 78 %) and Granite Vision's timing comparison belong to that earlier
session — ADR 361 attributes the timings to it.
