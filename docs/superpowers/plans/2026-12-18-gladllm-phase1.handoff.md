# GladLLM, фаза 1 — передача состояния

> Дата: 2026-12-19. Ветка `feature/gladllm-phase1`. Задача 1 из 17 закрыта; по указанию автора работа остановлена после неё. Этот файл не закоммичен — оставить, закоммитить или удалить, решает автор.

## 1. Где мы

| Что | Состояние |
| --- | --- |
| Спецификация | `docs/superpowers/specs/2026-12-18-shared-runtime-module-design.md` и `.ru.md`, утверждена 2026-12-18 |
| План фазы 1 | `docs/superpowers/plans/2026-12-18-gladllm-phase1.md`, 17 задач |
| Ветка | `feature/gladllm-phase1` от `main` @ `3cfd2e7b`; ничего не запушено, `main` не тронут |
| Задача 1 — скелет модуля | **закрыта**: реализация, рецензия без Critical/Important, один круг правок, повторная проверка чистая |
| Задачи 2–17, финальное ревью ветки | не начаты |
| Журнал выполнения (ledger) | `.superpowers/sdd/2026-12-18-gladllm-phase1/progress.md` — git-ignored, единый источник правды о ходе работ |

## 2. Коммиты на ветке

| SHA | Что |
| --- | --- |
| `a04d6bbe` | `docs: the GladLLM design and the phase-1 plan` — спецификация (EN, RU) и план |
| `fd18d08d` | `refactor: the gladllm module skeleton and the archive cluster` — задача 1 |
| `c227b809` | `fix: the gladllm tests option for every host, the module's own archive knob, why-only comments` — правки по рецензии |

## 3. Задача 1 — что сделано

**Создано.** `scripts/msvcenv.cmd` — среда MSVC 2022 x64 и одна команда в ней. `extern/gladllm/CMakeLists.txt` — статическая библиотека `gladllm` (Qt Core, Gui, Network, Concurrent + zlib; корень включений `extern/gladllm`, префикс `gladllm/`); блок «самостоятельного проекта» под условием `CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`. `extern/gladllm/tests/CMakeLists.txt` — `gladllm_add_test`, таймаут 300 с, платформа offscreen. `extern/gladllm/README.md` — один абзац до задачи 17.

**Перенесено в `extern/gladllm/gladllm/`** (пространство имён `gladllm`, 13 файлов): `ArchiveExtractor`, `ZipWriter`, `FileDigest`, `StagedInstall`, `InstallLockGuard` (`.h`/`.cpp`, из `src/runtime`), `ByteSize` (`.h`/`.cpp`, из `src/core`), `ConnectionMode.h` (из `src/runtime`).

**Перенесено в `extern/gladllm/tests/`:** `test_archive_extractor.cpp`, `test_staged_install.cpp`.

**Подключение.** Корневой `CMakeLists.txt`: `set(GLADLLM_BUILD_TESTS "${GLADOCR_BUILD_TESTS}")`, `add_subdirectory(extern/gladllm)` до `src`, `enable_testing()` перенесён до него (иначе тесты модуля не регистрируются — в плане этого не было). `src/CMakeLists.txt`: `gladocr_core` линкует `gladllm` PUBLIC. `scripts/check.sh` форматирует `extern/`. В 21 файле вне модуля переписаны включения на `gladllm/…`: file-local `using gladllm::Name;` в `.cpp`, `gladllm::Name` в заголовках (в заголовке using-декларация не бывает файловой).

**Проверка.** На `fd18d08d`: полный TEST — 89 тестов, 81 проходит, ровно 8 известных сбоев; MODTEST 2 из 2; clang-format чист на `src/ tests/ extern/`. На `c227b809` (3 файла: CMake, строки, комментарии): CONF `Total Tests: 89`, оба теста модуля по 1/1, MODTEST 2 из 2. Полный TEST после правок не гонялся — его всё равно даёт задача 2.

**Не проверялось:** macOS и Linux, конфигурация с DjVuLibre, `GLADOCR_BUILD_TESTS=OFF` в дереве GladOCR (проверено на временном мини-хосте: ON / OFF / не задано → 2 / 0 / 2 теста).

## 4. Как продолжить

1. Прочитать `.superpowers/sdd/2026-12-18-gladllm-phase1/progress.md` — правило навыка `subagent-driven-development`: задача со строкой `complete` сделана и повторно не запускается; возобновлять с первой строки без неё (сейчас это задача 2). Рядом — `plan-header.md`: глобальные ограничения плана, правило «зелёного», команды сборки, пятишаговый шаблон переноса, замечания по среде и постоянные решения.
2. Брифы всех задач уже извлечены: `task-N-brief.md`, N = 1…17, в том же каталоге. Задача 2 запускается по `task-2-brief.md`.
3. Формат работы на каждую задачу: исполнитель-подагент (`general-purpose`), затем рецензент по пакету `scripts/review-package` (навык `subagent-driven-development`), круг правок при Critical/Important, строка в журнале, один коммит на задачу, без push.
4. Модель подагента в этом окружении выбрать нельзя — у инструмента Agent нет параметра модели.

## 5. Решения, принятые без автора

Применённые в задаче 1:

- **Без worktree.** Работа в основном checkout на ветке: план требует готового дерева `build/win-msvc2022` (AGENTS.md: не конфигурировать с нуля).
- **Спецификация и план — первый коммит ветки** (`a04d6bbe`), чтобы на них можно было ссылаться в коммитах и документации.
- **`src/runtime/RuntimeState.h` не переносится в задаче 1** (в плане был в списке). Файл — это `#include "runtime/RuntimeController.h"` и два псевдонима вложенных перечислений контроллера; он переезжает вместе с контроллером в задаче 11. Вместе с ним — `LlamaServerProcess.{h,cpp}` (22 использования `RuntimeState::`) и `tests/test_server_process.cpp`, которые план переносил в задаче 4. Счётчики MODTEST плана сдвинулись (таблица в разделе 6).
- **Условие самостоятельной сборки** — `CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR`. В плане было `if(NOT TARGET gladocr_core)` (всегда ложно: модуль добавляется до `src/`), моё первое исправление `PROJECT_IS_TOP_LEVEL` тоже неверно (наследуется от хоста и равно ON в обоих режимах — измерил исполнитель).
- **Шаг копирования zlib DLL в тестах модуля оставлен**, хотя под vcpkg он ничего не находит (DLL кладёт сам vcpkg): это запас для zlib не из vcpkg, зеркально шагу приложения.
- **Три мелких замечания рецензии исправлены сразу** (коммит `c227b809`): опция `GLADLLM_BUILD_TESTS` объявлена в обоих режимах (по плану «по умолчанию ON»), ручка `GLADOCR_REAL_TAR_GZ` → `GLADLLM_REAL_TAR_GZ`, убраны два комментария, пересказывающие код.

Для следующих задач (подробности — в журнале, разделы «Pre-flight scan» и «Lookahead facts and rulings»):

- **Постоянное решение 3.** Если класс, переводимый на интерфейс, читает член, которого нет в `RuntimeSettings` (или поле, которого нет в `ModelDescriptor`), — добавить его в интерфейс, фейк и адаптер (или в дескриптор и мост) в стиле плана и назвать в отчёте. Ничего лишнего не добавлять.
- **Задача 4:** сначала перенос, затем RED/GREEN — тест модуля не может включить класс, ещё лежащий в `src/`.
- **Задача 5:** линковка Metal и платформенные `HardwareInfo_*` уходят сюда, не в задачу 4 (`HardwareInfo_mac.mm` импортирует Metal) — чтобы каждый коммит собирался на macOS.
- **Задача 8:** `src/runtime/RuntimeHost.{h,cpp}` с `secretProvider()` создаётся уже здесь (план относил его к задаче 11), иначе между задачами 8 и 11 внешний эндпоинт с ключом остался бы без ключа. Задача 9 добавит туда `registerTasks`, задача 11 — `taskMessage`.
- **Задача 9:** `InstalledReconcile` знает три задачи по именам (`check/decision/layout`-поля) → один список выбранных путей; `ModelInstaller` заполняет его по управляемым задачам. **Видимое следствие — см. раздел 8, пункт 1.**
- **Задача 9:** app-side классы, ещё не переведённые (`LaunchProfileStore`, `RuntimeController`), строят `KnownModels`/`TaskRegistry` через мост и `registerTasks`; задачи 10 и 11 заменяют это внедрёнными ссылками.
- **Задача 11:** статические `modeFromSettings(const SettingsStore &)` и `modeForRole(…)` (в плане не названы) → `const RuntimeSettings &` + id задачи.
- **Задача 13:** ресурсы через `qt_add_resources` — в самостоятельном блоке нет `CMAKE_AUTORCC`.
- **Задача 14:** в `test_runtime_controller` ожидается 48 слотов (45 + 2 из задачи 11 + 1 новый), в плане сказано 46.
- **Задача 17:** `AGENTS.md` остаётся одноязычным — русского зеркала у него нет и сегодня.

## 6. Задачи 2–17: что знать при запуске

MODTEST — ожидаемое число тестов модуля после задачи (счётчики плана сдвинуты решением по `LlamaServerProcess`).

| Задача | Что знать | MODTEST |
| --- | --- | --- |
| 2 | Сети. Проверка мутацией (шаг 2): строку вернуть до коммита. | 4 |
| 3 | У мока убрать `target_include_directories(… ${CMAKE_SOURCE_DIR}/src)` — в нём нет включений приложения. Ручки мока → `GLADLLM_MOCK_*`: `MARKER`, `ARGV_FILE`, `VERSION_DELAY_MS`, `REQUIRE_BEARER`, `SYSTEMONE_PROB`, `CHAT_REDIRECT`, `CHAT_HUGE_BODY`; установщики — `test_runtime_locator`, `test_server_process`, `test_ensure_connection`, `test_llama_client`. `GLADOCR_MOCK_SERVER` остаётся макросом пути к exe в `tests/`; в тестах модуля — `GLADLLM_MOCK_SERVER`. | 5 |
| 4 | Переносятся `ProcessGuard_*` (3 `.cpp`), `ServerOwner`, `SingleInstanceGuard`, `ServerCapabilities`, `RuntimeLocator`, `LaunchProfile`; тесты `test_capabilities`, `test_runtime_locator`; создаются `HostInfo` и `test_host_info`. `ServerOwner.h:9` — комментарий «the GladOCR process» переформулировать. Русская запись сообщения блокировки — с `%1`. | 8 |
| 5 | Вызовы `RuntimePaths::fromSettings`: `VerificationPromptStore.cpp:272`, `RequestProfileStore.cpp:47`, `InstalledState.cpp:22`, `LaunchProfileStore.cpp:27`, `RuntimeController.cpp:197`. В самостоятельном блоке на APPLE включить OBJCXX. Перегруппировать включения `InstallTransaction.cpp` (одиночное `:15`). | 10 |
| 6 | — | 11 |
| 7 | Тесту моста нужен `gladocr_add_profile_resources`. | 12 |
| 8 | `ModelInstaller` и `ModelInstallTransaction` не конструируют ни один из четырёх классов. Вызывающие: `main.cpp:149,162,168`, `RuntimeInstaller.cpp:96`; тесты `test_connection_probe`, `test_runtime_tab_external_qml:79` и `test_settings_window_qml:682` (эти двух в плане нет), `test_ensure_connection:919`, `test_install_lock`, `test_install_transaction`, `test_model_installer`, `test_model_install_transaction`, `test_runtime_installer`. `ConnectionProbe` читает общий ключ через `SettingsStore::apiKey()` в worker-потоке — провайдер приложения отвечает на `EndpointKey` с пустой задачей из того же источника. | 13 |
| 9 | `ModelEntry::parser` в `src` никто не читает — `appFields` берётся из binding задачи, `index.json` остаётся совместимым. `ModelCatalog::quantizationForFile` первым параметром принимает `const KnownModels &` (вызовы: `InstalledFilesModel.cpp:32`, `ModelQuantModel.cpp:38`, `test_model_catalog.cpp:218–222`, `test_model_preset_catalog.cpp:303`). Слоты `test_model_registry.cpp:661–877` с полями сверки обновить механически. | 15 |
| 10 | `LaunchProfileStore.cpp:178,183` читают `modelRecipeId()` — такого члена в списке интерфейса нет (постоянное решение 3). | 16 |
| 11 | Самая большая. Дополнительно к списку плана переносятся `RuntimeState.h`, `LlamaServerProcess.{h,cpp}`, `tests/test_server_process.cpp`. Двенадцать литералов: `RuntimeController.cpp:428, 432–433, 440, 444–445, 452, 456–457, 466, 470–471, 790–793` («Switching to the block OCR model…» — со строчных). | 19 |
| 12 | — | 20 |
| 13 | Контексты, уходящие из `gladocr_ru.ts`: `LlamaClient` (6), `gladocr::ConnectionProbe` (4), `gladocr::InstallTransaction` (1), `gladocr::InstalledFilesModel` (1), `gladocr::ModelInstallTransaction` (12), `gladocr::ModelInstaller` (11), `gladocr::RuntimeController` (52), `gladocr::RuntimeInstaller` (29), `gladocr::SingleInstanceGuard` (1). lupdate-таргета в проекте нет — только вручную. | 21 |
| 14 | — | 22 |
| 15 | — | 28 |
| 16 | — | 33 |
| 17 | Сверх списка плана: комментарий с цепочкой слоёв в `src/CMakeLists.txt:14–30`; в README — требования к хосту (`Qt6::Test` и `enable_testing()` до добавления модуля). | 33 |

## 7. Отложенные мелкие замечания (для финального ревью ветки)

Из рецензии задачи 1; в журнал они записаны со строкой `minor (deferred)`.

1. Шаг копирования zlib DLL в `extern/gladllm/tests/CMakeLists.txt` под vcpkg инертен (оставлен намеренно).
2. Лишние прямые линковки `ZLIB::ZLIB` в `src/CMakeLists.txt:250, 363, 397` — ни один источник в `src/` больше не включает `<zlib.h>`.
3. Одиночное включение в `src/runtime/InstallTransaction.cpp:15` — перегруппировать при переносе в задаче 5.
4. `extern/gladllm/README.md:3` даёт команду самостоятельной сборки без toolchain zlib — задача 17 переписывает README.
5. Неиспользуемое включение в `tests/test_model_install_transaction.cpp:6` — задача 16 переписывает файл.
6. Комментарий в корневом `CMakeLists.txt:120` пересказывает `set()` под ним (правило 7 AGENTS.md).

## 8. Требует внимания автора

1. **Сверка установленных моделей (задача 9) — видимое изменение поведения.** Сегодня при сверке `index.json` с диском проверяются пути моделей трёх задач: blockRecognition, decision и layout (blockRecognition — дважды). После перевода на общий список проверяются все управляемые задачи, включая `fix`: если файл модели fix исчез, во вкладке «Модели» появится строка «The selected model is no longer on disk: …». Похоже, что пропуск `fix` — случайность истории, но план обещает то же поведение для пользователя. Если нежелательно — прежний набор возвращается тремя строками в `ModelInstaller::refreshInstalled`. Решение принято контроллером и будет применено в задаче 9, если автор не отменит.
2. **Побочный эффект при проверке в задаче 1.** Исполнитель ради одной проверки запустил конфигурирование GladOCR во временную папку сборки; это запустило vcpkg manifest install и скачивание PowerShell 7.5.3 с GitHub. Он остановил процесс, удалил временную папку и 25 МБ недокачанного. Кеш реестров vcpkg в `%LOCALAPPDATA%\vcpkg\registries` (существовал и раньше) обновился — теперь 166 МБ, оставлен на месте. Ничего под `C:\vcpkg` и в установке VS не изменено. Подагентам добавлено правило: не конфигурировать свежее дерево GladOCR, вопросы «под хостом» проверять временным мини-хостом.
3. **Существовавшее до этой работы:** шаг копирования zlib DLL в `src/CMakeLists.txt:427–440` под vcpkg ничего не находит — DLL кладёт сам vcpkg. Не трогали.
4. **8 падающих тестов на этой машине** — до работы; `test_editor_qml` среди них нестабилен (один раз из трёх прошёл).
5. **Расхождение документации** (сообщалось раньше): `docs/19-testing.md` — 88 целей тестов (фактически 89 и одна условная), `docs/02-tech-stack.md` — 14 целей runtime (фактически 28). Задача 17 обновляет `19-testing.md` по перенесённым целям; полную сверку чисел стоит попросить отдельно.
6. **macOS не проверялась** — по спецификации это условие начала фазы 2.

## 9. Среда

- Команды — через обёртку: `scripts\msvcenv.cmd cmake --preset dev-win` (CONF), `… cmake --build --preset dev-win` (BUILD), `… ctest --test-dir build/win-msvc2022 -j 8 --output-on-failure` (TEST); из Git Bash — `cmd.exe //c 'scripts\msvcenv.cmd …'`, без `|` и `>` внутри кавычек. Самостоятельно: `cmake -S extern/gladllm -B build/gladllm -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_PREFIX_PATH=C:/Qt/6.10.3/msvc2022_64 -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake`, затем сборка и ctest в `build/gladllm`.
- Деревья: `build/win-msvc2022` (GladOCR) и `build/gladllm` (модуль) — только повторно использовать. Полный TEST занимает около двух минут; полная сборка после переноса заголовков — дольше 10 минут (запускать в фоне).
- «Зелёное» = все тесты, кроме восьми известных, проходят.
