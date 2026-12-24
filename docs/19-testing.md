# 19. Testing: the unit suite and the evaluation stands

> Russian mirror: `docs/19-testing.ru.md`. The stands live in `OCRtest/`
> (see also `OCRtest/README.md`).

## 1. The unit suite

All tests are Qt Test targets split by the per-test-function placement rule
(ADR 373): **72 targets** in `tests/` (GladOCR app, models, parsers, adapters,
shipped profiles, QML) and **32 targets** in `extern/gladllm/tests/` (the
shared `gladllm` module, also runnable standalone via
`cmake -S extern/gladllm -B build/gladllm`). Every target gets a directory-wide
`TIMEOUT 300` and `QT_QPA_PLATFORM=offscreen` (ADR 99); per-test overrides win.
Two helper binaries are built but not registered: `mock_llama_server` (in
`extern/gladllm/tests/`, a local llama-server stand-in) and
`candidate_render_dump` (in `tests/`, renders visual-diff candidates for the
decision stand).

One command runs everything — configure-if-needed → build → ctest →
clang-format → `gladllm` boundary check → qmllint (ADR 100):

```sh
scripts/check.sh                 # reuse the configured build/ tree
scripts/check.sh --configure     # re-configure first
```

Windows: the `dev-win` preset tree (`build/win-msvc2022`, Ninja), built
inside an MSVC x64 prompt; Qt DLLs must be on `PATH` before `ctest`.
`test_export_renderer` runs headless Chromium with
`--disable-gpu --no-sandbox --single-process`; on some machines its GPU
initialization aborts (environmental, not a regression).

### The 72 GladOCR targets (`tests/`), by domain

| Domain | Targets |
| --- | --- |
| Parsers | `test_det_parser` |
| Config layer | `test_secret_store` |
| Host runtime adapters & self-test | `test_runtime_settings_adapter`, `test_model_descriptors`, `test_runtime_messages`, `test_runtime_selftest`, `test_runtime_log`, `test_log_document_sync` |
| Shipped profiles & calibration (split from `gladllm`, ADR 373) | `test_launch_config_profiles`, `test_model_memory_estimator_calibration`, `test_model_preset_catalog_shipped`, `test_request_contracts` |
| App layer (pipeline, queue, availability) | `test_runtime_tab_external_qml`, `test_verification_prompts`, `test_remedy_legs`, `test_auto_pipeline`, `test_verification_queue`, `test_availability_presenter`, `test_block_box_map`, `test_editor_bridge`, `test_page_preparer`, `test_layout_controller` |
| Models (adapters, decision, fix/read) | `test_ocr_models`, `test_crop_scaling`, `test_pagemodel`, `test_page_edit_store`, `test_box_model`, `test_decision_model`, `test_fix_protocol`, `test_fix_diff_gate`, `test_external_runtime` |
| Document, pages, layout, orientation | `test_page_status`, `test_layout`, `test_project_store`, `test_document_model`, `test_page_document`, `test_block_placement`, `test_page_rotation`, `test_page_orientation`, `test_djvu_document`\*, `test_app_import` |
| Editor (the WYSIWYG page, the pull, the wrapper) | `test_editor_page`, `test_editor_pull`, `test_editor_qml` |
| Preview (the preview page, the export bundle) | `test_preview_page`, `test_export_renderer` |
| Settings & request profiles | `test_settings_store`, `test_request_profile`, `test_request_budget` |
| QML (launch tab, wizard, switch, task status) | `test_launch_tab_qml`, `test_setup_wizard_qml`, `test_segmented_control_qml`, `test_task_status_qml` |
| QML (the task table and its popups) | `test_task_models_table_qml`, `test_task_connection_tab_qml` |
| QML (the runtime log window) | `test_server_log_window_qml` |
| QML (the settings window) | `test_settings_nav_qml`, `test_settings_window_qml` |
| QML (the three panel menus) | `test_panel_menus_qml` |
| QML (the footer's diagnostic banner) | `test_footer_banner_qml` |
| QML (the block panel's header) | `test_block_panel_qml` |
| QML (the block's frame, the page's status) | `test_block_frame_qml`, `test_page_status_qml` |
| UI (icons, tool button, window placement) | `test_ui_icons`, `test_icon_tool_button_qml`, `test_window_placement`, `test_window_settings_qml` |
| Export and rendering | `test_exporter`, `test_candidate_renderer` |
| Core (transitions, diff, latex) | `test_box_transitions`, `test_text_diff`, `test_latex_text` |

\* `test_djvu_document` (and the DjVu part of `test_app_import`) is built
only when DjVuLibre was found at configure time.

### The 32 `gladllm` module targets (`extern/gladllm/tests/`), by domain

All 32 run both inside GladOCR's `ctest` (104 total with DjVu) and from a
standalone `gladllm` build (`cmake -S extern/gladllm -B build/gladllm`), using
`FakeRuntimeSettings` and hand-built `ModelDescriptor`s with no GladOCR
headers (ADR 373):

| Domain | Targets |
| --- | --- |
| Transport, storage, identity & resources | `test_llama_client`, `test_http_client`, `test_profile_storage`, `test_host_info`, `test_module_resources` |
| Module seams & state | `test_fake_settings`, `test_known_models`, `test_installed_state`, `test_task_registry` |
| Server, probe, launch & runtime lifecycle | `test_capabilities`, `test_runtime_locator`, `test_server_process`, `test_runtime_controller`, `test_runtime_lifetime`, `test_connection_probe`, `test_launch_profile`, `test_launch_config` |
| Downloads, archives & runtime install | `test_archive_extractor`, `test_staged_install`, `test_download_manager`, `test_release_catalog`, `test_hardware_info`, `test_runtime_installer`, `test_install_lock`, `test_install_transaction` |
| Models, catalogs, registry & memory | `test_model_catalog`, `test_model_registry`, `test_model_install_transaction`, `test_model_installer`, `test_model_installer_tasks`, `test_model_memory_estimator`, `test_model_preset_catalog` |

The preparation of the pages and the markup pass are covered by two new
targets — `test_page_preparer` (the pages of a markup pass: the order, the
verdicts, the stop, the replacement of a run) and `test_layout_controller`
(the markup pass: the page goes out when its picture is there) — and by the
existing ones: `test_page_orientation` (the detector) and `test_app_import`
(the pass end to end).

The per-task runtime (ADR 318) is covered by three new targets —
`test_runtime_log` (the two sources of the log), `test_server_log_window_qml`
(the split window) and `test_task_connection_tab_qml` (the «Подключение» tab
of a task) — and by the existing ones: `test_settings_store` (the key, the
migration, the reset), `test_ensure_connection` (the per-task resolve),
`test_task_models_table_qml` (the «Runtime» column of a row),
`test_setup_wizard_qml` (the wizard's choice for all four tasks),
`test_footer_banner_qml` (the «Mixed» badge), `test_runtime_tab_external_qml`
and `test_launch_tab_qml` (the Runtime section without a switch),
`test_settings_window_qml`, `test_log_document_sync` and
`test_external_runtime`.

The provenance of the shipped artifacts is checked by the new slots of
`test_model_preset_catalog` (ADR 364): `mineruPinsItsOwnArtifact` (the
shipped default installs the project's own GGUF — the repository, the
revision and the sha256 of every file — and carries the provenance of the
vendor's weights), `everyShippedProfilePinsItsArtifact` (every profile that
installs files names a revision and a digest) and
`provenanceLineNamesTheSourceAndTheConverter` (the line names the source,
the license and the converter; a profile that says nothing about its origin
shows no line).

Committed fixtures: `tests/fixtures/djvu/` (synthetic DjVu documents, with
the generator), `tests/fixtures/exporter-preview/` (fake KaTeX bundle),
`tests/fixtures/orientation-corpus/` (the OCR_TEST page renders consumed by
`test_page_orientation` via `GLADOCR_CORPUS_RENDERS`; the test skips when
absent), `tests/fixtures/otsl/` (the reply of PaddleOCR-VL-1.8 to the table
of the handbook, consumed by `test_det_parser` via `GLADOCR_OTSL_FIXTURE`;
ADR 363). A test class that constructs `SettingsStore` must declare
`TestSettingsIsolation` (see `AGENTS.md`) — the guard redirects QSettings
to a temp profile.

## 2. The evaluation stands (`OCRtest/`)

The stands measure what unit tests cannot: model quality. They are plain
Python + configs, run against a real llama-server; none of it is part of
the build. The bulk data (crops, page images, ground-truth dumps, verdict
projects) was removed in the Oct-2026 cleanup — what remains is scripts,
configs and the summary documents. The shared corpus was **OCR_TEST** (a
10-page DjVu scan of technical literature, ~195 blocks); future runs will
use larger corpora in the same layout (see `OCRtest/tools/README.md`).

| Stand | Measures | Summary document |
| --- | --- | --- |
| `ocr_models/` | Block-OCR quality of candidate models (CER, table cells, equations) vs baselines | `ocr_models/REPORT.md` |
| `decision_models/` | P(match) of the visual-diff decision model; thresholds per block type | `decision_models/test 2/iteration8/README.md` (ADR 258) |
| `fix_models/` | The fix protocol: OK/FIX/REVIEW behaviour, candidate/no-candidate experiments, order axis, thinking | `fix_models/README.md`, `FIX_REQUEST_EXPERIMENT.md`, `ORDER_AXIS.md`, `PROBE_SUMMARY.md`, `READ_PROTOCOL.md` |
| `orientation_eval/` | The two-stage orientation detector and the layout-model rotation tokens | `docs/12-orientation-pipeline.md` §7 |
| `tables/` | The table crops of the orientation corpus: which model reads a table with merged cells and formulas better | `tables/README.md`, `tables/report.md` (ADR 361) |
| `tools/` | Reusable eval drivers moved from the out-of-repo model-eval workdir | `tools/README.md` |

### What the stands established (the numbers behind the ADRs)

- **Block OCR** (`ocr_models/REPORT.md`): the shipped default (MinerU2.5-Pro)
  won the comparison on the OCR_TEST corpus; per-block crops of one corpus
  give every model identical input, scored against the same ground truth.
- **Decision thresholds** (ADR 258): text 0.92, equation 0.87, table 0.4,
  base 0.5 — FN 10 (13.7 %) / FP 41 (39.4 %) vs FN 29 / FP 15 at 0.5. The
  model rejects tables wholesale (all p < 0.02 — the markdown-grid render is
  out of distribution) and typed scans carry a threshold-proof FP tail; the
  residual FN are print homoglyphs and integrals.
- **The read protocol** (`fix_models/READ_PROTOCOL.md`, ADR 259/266):
  reading without the recognized text as a sample measures CER 0.015 with
  index hit 1.00 (vs 0.040/0.84 with the sample) — the request carries only
  image + prompts.
- **Candidate framing** (`fix_models/FIX_REQUEST_EXPERIMENT.md`): the
  candidate in the fix request is the culprit of mismatches for some models —
  per-model no-candidate protocols remain an open direction; qwen3.5-9b must
  keep the candidate.
- **Orientation** (ADR 243–246): the axis is read correctly at the measured
  thresholds, 90°/270° direction from layout tokens is right in 14/20 cases
  (so auto-turn is off by default), and 180° stays unread — projections are
  half-turn invariant.
- **Memory calibration** (`docs/18-memory-estimate.md`): the estimator's
  formula was calibrated against measured servers for all nine shipped
  models (`scripts/measure-memory.sh`, `scripts/memory-from-log.py`).
- **Tables** (`OCRtest/tables/report.md`, ADR 361): on the eight Russian
  tables of the orientation corpus Granite Vision 5.0 carried 88 % of the
  expected cell texts against 95 % for PaddleOCR-VL-1.8, 94 % for MinerU
  (the project's own conversion and the community packaging alike) and
  79 % for GLM-OCR — the stand's current numbers, the stand having run over
  the four models (the report's five rows: MinerU in two packagings) in one
  session on the measuring machine, over the cached replies — and it needed
  36 minutes where MinerU needed 6.5 in the earlier session (the stand
  caches the replies, so a run over the cache measures no time): the model
  the app cannot yet route to is also the slowest of the four and not the
  best.

### Running a stand

Each stand is a self-contained directory of scripts; see its README. The
model weights the tools were written against stay outside the repository
(`Documents/fix-eval-models`). To test on a new corpus, build the corpus
layout expected by `OCRtest/tools/ocr_eval.py` (crops + ground truth +
baseline boxes) and point the script constants at it.

### The decision stand on a project of your own

The decision thresholds were measured on OCR_TEST, and a threshold belongs to
the corpus (ADR 348). Three commands measure another one, on a `.gladocr`
project whose blocks have been through the remedy legs:

    build/bin/decision_pair_dump --project corpus.gladocr --out pairs --variants app
    OCRtest/decision_models/score_pairs.py --pairs pairs --out pairs/scores.json --variants app --text state
    OCRtest/decision_models/thresholds.py --pairs pairs --project corpus.gladocr --variant app

`decision_pair_dump` (a test helper, not a test) writes the crop and the
render of every block with their geometry; the `app` variant is the policy the
app itself paints with (the decision role's render data and the crop's width),
so the stand measures what the app measures. `score_pairs.py` asks the running
Jev server for P(consistent) on each pair — `--text state` sends the block's
own text, `--text display` the canonical text the picture paints; a run that
was cut short keeps its results and asks only for the missing pairs.
`thresholds.py` reads the verdicts
the remedy legs left on the project and reports, per block type, the
threshold where the caught errors outweigh the false alarms.

The dump also writes the other render policies as separate variants (`base`,
`upstream`, `cropwidth`, `twin`, the serif and bold-italic ones), so the
stand compares them against each other on the same blocks. That is how the
render policy was chosen (ADR 353): a policy is measured, not agreed upon, and
the comparison runs on the blocks that decide something — the ones whose verdict
sits near the threshold — because the blocks far from it answer the same under
every policy. A candidate that is never cut is checked by a unit test rather
than by the model: `test_candidate_renderer` renders a formula that is wider
than the crop and reads the picture back — the formula's own width, the whole
of it, and not the head of it (ADR 352).

## 3. Related documents

- `docs/09-tasks-and-verification.md` — what the pipeline under test does.
- `docs/07-glossary.md` — ADR 99 (test defaults), ADR 100/121 (check script, CI tiers).
- `docs/06-dev-setup.md` — build and developer helper scripts.
