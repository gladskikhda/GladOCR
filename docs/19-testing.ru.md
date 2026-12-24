# 19. Тестирование: набор юнит-тестов и оценочные стенды

> Английский оригинал: [docs/19-testing.md](19-testing.md)
>
> Стенды живут в `OCRtest/` (см. также `OCRtest/README.md`).

## 1. Набор юнит-тестов

Все тесты — цели Qt Test, распределённые по правилу на уровне отдельной
тестовой функции (ADR 373): **72 цели** в `tests/` (приложение GladOCR,
модели, парсеры, адаптеры, поставляемые профили, QML) и **32 цели** в
`extern/gladllm/tests/` (общий модуль `gladllm`, также запускаемые автономно
через `cmake -S extern/gladllm -B build/gladllm`). Каждая цель получает
действующие на весь каталог `TIMEOUT 300` и `QT_QPA_PLATFORM=offscreen`
(ADR 99); переопределения на уровне отдельного теста сильнее. Два
вспомогательных бинарника собираются, но не регистрируются:
`mock_llama_server` (в `extern/gladllm/tests/`, локальная подмена
llama-server) и `candidate_render_dump` (в `tests/`, рендерит кандидатов
visual-diff для стенда decision).

Одна команда запускает всё — configure-if-needed → build → ctest →
clang-format → проверка границы `gladllm` → qmllint (ADR 100):

```sh
scripts/check.sh                 # reuse the configured build/ tree
scripts/check.sh --configure     # re-configure first
```

Windows: дерево пресета `dev-win` (`build/win-msvc2022`, Ninja), собирается
в терминале MSVC x64; Qt DLL должны быть на `PATH` перед `ctest`.
`test_export_renderer` запускает headless Chromium с
`--disable-gpu --no-sandbox --single-process`; на некоторых машинах его
GPU-инициализация прерывается (особенность среды, не регрессия).

### 72 цели GladOCR (`tests/`), по доменам

| Домен | Цели |
| --- | --- |
| Парсеры | `test_det_parser` |
| Слой config | `test_secret_store` |
| Хост-адаптеры рантайма и самопроверка | `test_runtime_settings_adapter`, `test_model_descriptors`, `test_runtime_messages`, `test_runtime_selftest`, `test_runtime_log`, `test_log_document_sync` |
| Поставляемые профили и калибровка (выделены от `gladllm`, ADR 373) | `test_launch_config_profiles`, `test_model_memory_estimator_calibration`, `test_model_preset_catalog_shipped`, `test_request_contracts` |
| Слой app (конвейер, очередь, доступность) | `test_runtime_tab_external_qml`, `test_verification_prompts`, `test_remedy_legs`, `test_auto_pipeline`, `test_verification_queue`, `test_availability_presenter`, `test_block_box_map`, `test_editor_bridge`, `test_page_preparer`, `test_layout_controller` |
| Модели (адаптеры, decision, fix/read) | `test_ocr_models`, `test_crop_scaling`, `test_pagemodel`, `test_page_edit_store`, `test_box_model`, `test_decision_model`, `test_fix_protocol`, `test_fix_diff_gate`, `test_external_runtime` |
| Документ, страницы, разметка, ориентация | `test_page_status`, `test_layout`, `test_project_store`, `test_document_model`, `test_page_document`, `test_block_placement`, `test_page_rotation`, `test_page_orientation`, `test_djvu_document`\*, `test_app_import` |
| Редактор (WYSIWYG-страница, pull, обёртка) | `test_editor_page`, `test_editor_pull`, `test_editor_qml` |
| Предпросмотр (страница предпросмотра, набор экспорта) | `test_preview_page`, `test_export_renderer` |
| Настройки и профили запросов | `test_settings_store`, `test_request_profile`, `test_request_budget` |
| QML (вкладка запуска, мастер, переключатель, статус задачи) | `test_launch_tab_qml`, `test_setup_wizard_qml`, `test_segmented_control_qml`, `test_task_status_qml` |
| QML (таблица задач и её попапы) | `test_task_models_table_qml`, `test_task_connection_tab_qml` |
| QML (окно логов рантайма) | `test_server_log_window_qml` |
| QML (окно настроек) | `test_settings_nav_qml`, `test_settings_window_qml` |
| QML (три меню панелей) | `test_panel_menus_qml` |
| QML (баннер диагностики в футере) | `test_footer_banner_qml` |
| QML (шапка панели блока) | `test_block_panel_qml` |
| QML (рамка блока, статус страницы) | `test_block_frame_qml`, `test_page_status_qml` |
| UI (иконки, кнопка с подписью, размещение окна) | `test_ui_icons`, `test_icon_tool_button_qml`, `test_window_placement`, `test_window_settings_qml` |
| Экспорт и рендеринг | `test_exporter`, `test_candidate_renderer` |
| Core (переходы, diff, latex) | `test_box_transitions`, `test_text_diff`, `test_latex_text` |

\* `test_djvu_document` (и DjVu-часть `test_app_import`) собирается только
тогда, когда DjVuLibre найден на этапе конфигурации.

### 32 цели модуля `gladllm` (`extern/gladllm/tests/`), по доменам

Все 32 цели запускаются и внутри `ctest` GladOCR (всего 104 с DjVu), и из
автономной сборки `gladllm` (`cmake -S extern/gladllm -B build/gladllm`)
против `FakeRuntimeSettings` и собранных вручную `ModelDescriptor` без единого
заголовка GladOCR (ADR 373):

| Домен | Цели |
| --- | --- |
| Транспорт, хранение, идентичность и ресурсы | `test_llama_client`, `test_http_client`, `test_profile_storage`, `test_host_info`, `test_module_resources` |
| Швы и состояние модуля | `test_fake_settings`, `test_known_models`, `test_installed_state`, `test_task_registry` |
| Сервер, проба, запуск и жизненный цикл рантайма | `test_capabilities`, `test_runtime_locator`, `test_server_process`, `test_runtime_controller`, `test_runtime_lifetime`, `test_connection_probe`, `test_launch_profile`, `test_launch_config` |
| Загрузки, архивы и установка рантайма | `test_archive_extractor`, `test_staged_install`, `test_download_manager`, `test_release_catalog`, `test_hardware_info`, `test_runtime_installer`, `test_install_lock`, `test_install_transaction` |
| Модели, каталоги, реестр и память | `test_model_catalog`, `test_model_registry`, `test_model_install_transaction`, `test_model_installer`, `test_model_installer_tasks`, `test_model_memory_estimator`, `test_model_preset_catalog` |

Подготовка страниц и проход разметки покрыты двумя новыми целями —
`test_page_preparer` (страницы прохода разметки: порядок, вердикты,
остановка, замена прогона) и `test_layout_controller` (проход разметки:
страница уходит, как только её картинка на руках) — и существующими:
`test_page_orientation` (детектор) и `test_app_import` (проход от начала до
конца).

Per-task рантайм (ADR 318) покрыт тремя новыми целями —
`test_runtime_log` (два источника лога), `test_server_log_window_qml`
(окно со сплитом) и `test_task_connection_tab_qml` (вкладка «Подключение»
задачи) — и существующими: `test_settings_store` (ключ, перенос, сброс),
`test_ensure_connection` (per-task разрешение), `test_task_models_table_qml`
(колонка «Рантайм» строки), `test_setup_wizard_qml` (выбор мастера для всех
четырёх задач), `test_footer_banner_qml` (бейдж «Смешанный»),
`test_runtime_tab_external_qml` и `test_launch_tab_qml` (раздел «Рантайм» без
переключателя), `test_settings_window_qml`, `test_log_document_sync` и
`test_external_runtime`.

Происхождение поставляемых артефактов проверяют новые случаи
`test_model_preset_catalog` (ADR 364): `mineruPinsItsOwnArtifact`
(поставляемая по умолчанию модель ставит собственный GGUF проекта —
репозиторий, ревизию и sha256 каждого файла — и несёт происхождение
весов вендора), `everyShippedProfilePinsItsArtifact` (каждый профиль,
который ставит файлы, называет ревизию и дайджест) и
`provenanceLineNamesTheSourceAndTheConverter` (строка называет источник,
лицензию и конвертер; профиль, который ничего не говорит о своём
происхождении, не показывает строку).

Зафиксированные в репозитории фикстуры: `tests/fixtures/djvu/`
(синтетические DjVu-документы, вместе с генератором),
`tests/fixtures/exporter-preview/` (фальшивый бандл KaTeX),
`tests/fixtures/orientation-corpus/` (рендеры страниц OCR_TEST, которые
потребляет `test_page_orientation` через `GLADOCR_CORPUS_RENDERS`; при их
отсутствии тест пропускается), `tests/fixtures/otsl/` (ответ PaddleOCR-VL-1.8
на таблицу справочника, который потребляет `test_det_parser` через
`GLADOCR_OTSL_FIXTURE`; ADR 363). Тестовый класс, который конструирует
`SettingsStore`, должен объявить `TestSettingsIsolation` (см. `AGENTS.md`)
— защитник перенаправляет QSettings во временный профиль.

## 2. Оценочные стенды (`OCRtest/`)

Стенды измеряют то, чего не могут юнит-тесты: качество моделей. Это обычный
Python + конфиги, запускаемые против настоящего llama-server; ничто из
этого не входит в сборку. Основные данные (кропы, изображения страниц,
дампы эталонных текстов, проекты с вердиктами) удалены в очистке
октября 2026 — остались скрипты, конфиги и сводные документы. Общим
корпусом был **OCR_TEST** (10-страничный DjVu-скан технической литературы,
~195 блоков); будущие прогоны будут использовать более крупные корпуса той
же раскладки (см. `OCRtest/tools/README.md`).

| Стенд | Измеряет | Сводный документ |
| --- | --- | --- |
| `ocr_models/` | Качество block-OCR моделей-кандидатов (CER, ячейки таблиц, формулы) против базовых моделей | `ocr_models/REPORT.md` |
| `decision_models/` | P(match) decision-модели visual-diff; пороги по типам блоков | `decision_models/test 2/iteration8/README.md` (ADR 258) |
| `fix_models/` | Протокол исправления: поведение OK/FIX/REVIEW, эксперименты с кандидатом и без кандидата, ось порядка, размышление | `fix_models/README.md`, `FIX_REQUEST_EXPERIMENT.md`, `ORDER_AXIS.md`, `PROBE_SUMMARY.md`, `READ_PROTOCOL.md` |
| `orientation_eval/` | Двухэтапный детектор ориентации и токены поворота модели разметки | `docs/12-orientation-pipeline.md` §7 |
| `tables/` | Кропы таблиц корпуса ориентации: какая модель лучше читает таблицу с объединёнными ячейками и формулами | `tables/README.md`, `tables/report.md` (ADR 361) |
| `tools/` | Переиспользуемые драйверы оценки, перенесённые из находившегося вне репозитория рабочего каталога model-eval | `tools/README.md` |

### Что установили стенды (числа, стоящие за ADR)

- **Block OCR** (`ocr_models/REPORT.md`): поставляемая модель по умолчанию
  (MinerU2.5-Pro) выиграла сравнение на корпусе OCR_TEST; кропы отдельных
  блоков одного корпуса дают каждой модели идентичный вход, а оценка идёт
  против одного и того же эталонного текста.
- **Пороги decision** (ADR 258): текст 0.92, формула 0.87, таблица 0.4,
  база 0.5 — FN 10 (13.7 %) / FP 41 (39.4 %) против FN 29 / FP 15 при 0.5.
  Модель отвергает таблицы целиком (везде p < 0.02 — рендер markdown-сетки
  вне распределения), а сканы печатного текста несут хвост FP, который не
  убирается порогом; остаточные FN — печатные омоглифы и интегралы.
- **Протокол чтения (read)** (`fix_models/READ_PROTOCOL.md`, ADR 259/266):
  чтение без распознанного текста в качестве образца даёт CER 0.015 с
  попаданием в индекс 1.00 (против 0.040/0.84 с образцом) — запрос несёт
  только изображение + промпты.
- **Подача кандидата** (`fix_models/FIX_REQUEST_EXPERIMENT.md`): кандидат
  в запросе исправления — виновник несовпадений у части моделей; протоколы
  без кандидата для отдельных моделей остаются открытым направлением,
  а qwen3.5-9b кандидата сохранять обязан.
- **Ориентация** (ADR 243–246): ось читается правильно на измеренных
  порогах, направление 90°/270° из токенов разметки верно в 14/20 случаев
  (поэтому авто-поворот по умолчанию выключен), а 180° остаётся нечитаемой
  — проекции инвариантны к повороту на пол-оборота.
- **Калибровка памяти** (`docs/18-memory-estimate.md`): формула оценщика
  откалибрована по измеренным серверам для всех девяти поставляемых моделей
  (`scripts/measure-memory.sh`, `scripts/memory-from-log.py`).
- **Таблицы** (`OCRtest/tables/report.md`, ADR 361): на восьми русских
  таблицах корпуса ориентации Granite Vision 5.0 забрала 88 % ожидаемых
  текстов ячеек против 95 % у PaddleOCR-VL-1.8, 94 % у MinerU (собственная
  конверсия проекта и упаковка сообщества одинаково) и 79 % у GLM-OCR —
  это нынешние числа стенда: стенд прогнал в одной сессии на измерявшей
  машине четыре модели (пять строк отчёта: MinerU в двух упаковках) по
  кэшированным ответам, — а потратила 36 минут там, где MinerU хватило 6,5,
  в прошлой сессии (стенд кэширует ответы, поэтому прогон по кэшу времени
  не измеряет): модель, которую приложение пока не умеет маршрутизировать,
  вдобавок самая медленная из четырёх и не лучшая.

### Запуск стенда

Каждый стенд — самодостаточный каталог скриптов; см. его README. Веса
моделей, под которые писались инструменты, остаются вне репозитория
(`Documents/fix-eval-models`). Чтобы проверить работу на новом корпусе,
соберите раскладку корпуса, которую ожидает `OCRtest/tools/ocr_eval.py`
(кропы + эталонный текст + опорные боксы), и направьте константы скрипта
на неё.

### Стенд проверки на своём проекте

Пороги проверки измерены на OCR_TEST, а порог принадлежит корпусу
(ADR 348). Другая корпусная выборка измеряется тремя командами — на
`.gladocr`-проекте, чьи блоки прошли ноги исправления:

    build/bin/decision_pair_dump --project corpus.gladocr --out pairs --variants app
    OCRtest/decision_models/score_pairs.py --pairs pairs --out pairs/scores.json --variants app --text state
    OCRtest/decision_models/thresholds.py --pairs pairs --project corpus.gladocr --variant app

`decision_pair_dump` (вспомогательная программа, не тест) выгружает кроп и
рендер каждого блока вместе с геометрией; вариант `app` — это та политика,
которой рисует само приложение (данные рендера роли проверки и ширина кропа),
так что стенд меряет то же, что и приложение. `score_pairs.py` спрашивает у
работающего сервера Jev P(согласуется) по каждой паре — `--text state`
отправляет собственный текст блока, `--text display` канонический текст,
который рисует картинка; прерванный прогон сохраняет результаты и спрашивает
заново только недостающие пары. `thresholds.py`
читает вердикты, оставленные на проекте ногами исправления, и выводит по
видам блоков порог, на котором пойманные ошибки перевешивают ложные тревоги.

Выгрузка пишет и другие политики рендера отдельными вариантами (`base`,
`upstream`, `cropwidth`, `twin`, с засечками и с полужирным курсивом), так что
стенд сравнивает их между собой на одних и тех же блоках. Так и выбиралась
политика рендера (ADR 353): политику меряют, а не соглашают, и сравнение идёт
по блокам, которые что-то решают, — тем, чей вердикт стоит у порога, — потому
что блоки вдали от него отвечают одинаково при любой политике. То, что
кандидат не обрезается, проверяется юнит-тестом, а не моделью:
`test_candidate_renderer` рисует формулу шире кропа и читает картинку обратно
— вся формула целиком, а не её начало (ADR 352).

## 3. Связанные документы

- `docs/09-tasks-and-verification.md` — что делает тестируемый конвейер.
- `docs/07-glossary.md` — ADR 99 (умолчания для тестов), ADR 100/121
  (скрипт проверки, уровни CI).
- `docs/06-dev-setup.md` — сборка и вспомогательные скрипты разработчика.
