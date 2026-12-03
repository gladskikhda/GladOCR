# Verification and remedy: one action per block type — Implementation Plan

> **For agentic workers:** REQUIRED SUB-SKILL: Use superpowers:subagent-driven-development (recommended) or superpowers:executing-plans to implement this plan task-by-task. Steps use checkbox (`- [ ]`) syntax for tracking.

**Goal:** The settings page carries a second axis — the action per block type (nothing / fix / read) — and the «Исправить» button of the header follows it: the types marked «Исправить» are corrected, the types marked «Перечитать» are written from the image, the types marked «Ничего» are left alone. The «Распознать (LLM)» button leaves the header; the block's own buttons stay.

**Architecture:** The action lives beside the check scope in the store that already keeps the per-type settings (`VerificationPromptStore`, the file `verifyPrompts.json`): the model gains an `action` role, the store answers `actionFor(type)`. The work list splits the rejected blocks into the two legs (`BlockWorkList::remedyBlocks`), a small plan class holds the order of the legs (`RemedyLegs`), and the queue runs both legs in one run (`RemedyQueue::runRemedy`). The controller drives it, the presenter counts it, the settings page edits it, the header shows it. The protocols themselves (`full_block`, `read_block`) do not change.

**Tech Stack:** Qt 6.10.3 (QtQuick, QtQuick.Controls, QtQuick.Layouts), C++/QtTest, CMake. The tree is the Windows one: `build/win-msvc2022` (Ninja, MSVC 2022 x64, Qt at `C:\Qt\6.10.3\msvc2022_64`).

**Spec:** `docs/superpowers/specs/2026-11-28-verification-remedy-actions-design.md` (Russian mirror: `.ru.md`). The decisions land in the ADR log as ADR 343–346 (`docs/07-glossary.md`).

## Global Constraints

- The stack does not change: Qt 6 + C++ + QML, CMake (ADR 100). No new dependencies.
- Reuse the ready-made tree `build/win-msvc2022` — do not re-configure from scratch. Build with `build\build-win.bat`, test with `build\run-ctest.bat -R <name> --output-on-failure` (both scripts live in `build/`; they set the Qt DLLs on PATH).
- Sizes, fonts and colors come from `Theme.*` (`src/qml/Theme.qml`) — never a literal color or font size in QML.
- Comments only where the code cannot be read from its names; no narration, no section banners, no TODO notes (AGENTS.md rule 7).
- The layer targets stay as they are (`gladocr_core` → `gladocr_config` → … → `gladocr_app` → `gladocr`); the tests link the same targets, never a hand-listed copy of the sources.
- Every document of the project is bilingual: English primary, `*.ru.md` mirror. The ADR log is updated in `docs/07-glossary.md` **and** `docs/07-glossary.ru.md`.
- The Russian catalog `resources/i18n/gladocr_ru.ts` is refreshed with lupdate (`cmake --build build/win-msvc2022 --target update_translations`) and the new words are translated by hand — the shipped app must not fall back to English.
- The role of the check scope keeps its name `checkEnabled`: a required `enabled` would shadow `Item::enabled` and switch the row off exactly when its type is unchecked.
- The whole verification is `scripts/check.sh` (build → ctest → clang-format → qmllint) — on Windows: `build\build-win.bat`, `build\run-ctest.bat`, then clang-format over the changed files and qmllint over the changed QML.

---

## File map

| File | What it owns after this change |
| --- | --- |
| `src/core/BlockRemedyAction.h` | **New** — the three actions and their numbers (the numbers travel to QML as the segment index). |
| `src/app/VerificationPromptStore.h` / `.cpp` | The action per type: the model role, the setters, `actionFor(type)`, the counts; the user file writes the action per field. |
| `src/app/BlockWorkList.h` / `.cpp` | `RemedyWork` and `remedyBlocks(pages, includeAnswered)` — the split of the rejected blocks by the action of their type. |
| `src/app/RemedyLegs.h` / `.cpp` | **New** — the plan of a remedy run: the fix leg first, the read leg second. |
| `src/app/RemedyQueue.h` / `.cpp` | `runRemedy()` — one run over both legs; `remedyFinished()` — the signal that the whole remedy is done. |
| `src/app/BlockQueue.h` / `.cpp` | The `aborted()` hook: a stopped run drops the leg that had not started. |
| `src/app/AppController.h` / `.cpp` | `remedyScopeBlocks(mode)` — the scope entry point; `scopedRemedyCount` replaces `scopedPendingFixCount`; `readScopeBlocks` is gone. |
| `src/app/AvailabilityPresenter.h` / `.cpp` | `scopedRemedyCount()` — the size of the remedy work list. |
| `src/qml/Settings/VerificationBlocksTab.qml` | The table: the type, the check scope, the action. |
| `src/qml/Settings/VerificationSection.qml` | The session snapshot carries the action next to the check. |
| `src/qml/MainWindow/Header.qml` | One button in the «Проверки и AI-коррекция» group: «Исправить (N+M)». |
| `src/app/AutoPipelineStages.h` / `.cpp` | The remedy stage of the auto pipeline follows the same rules. |
| `tests/test_verification_prompts.cpp` | The action in the store: the defaults, the round trip, the per-field file. |
| `tests/test_verification_queue.cpp` | The split of the work list by the action. |
| `tests/test_remedy_legs.cpp` | **New** — the order of the legs and the stop. |
| `tests/test_availability_presenter.cpp` | The count on the button. |
| `tests/test_settings_window_qml.cpp` | The table of the settings page and the session snapshot. |
| `tests/CMakeLists.txt` | The registration of the new test. |
| `resources/i18n/gladocr_ru.ts` | The Russian words of the changed strings. |
| `docs/07-glossary.md` / `.ru.md` | ADR 343–346. |
| `docs/09-tasks-and-verification.md` / `.ru.md` | §5, §9, §10 — the read, the header, the settings. |
| `docs/11-auto-pipeline.md` / `.ru.md` | The remedy stage of the pipeline. |
| `docs/04-components.md` / `.ru.md` | The «Проверка» section; the reasoning levels are corrected there. |

---

### Task 1: The store keeps the action

The store already holds the check scope of every type. It gains the action of every type: three values, the built-in default «Исправить» (today's behaviour), and a user file that writes the changed field only. The loader gets a fix on the way: a missing field must mean the built-in default **of that type** — today a missing `enabled` is read as `true`, which would switch the four service types on the first time a file is written.

**Files:**
- Create: `src/core/BlockRemedyAction.h`
- Modify: `src/app/VerificationPromptStore.h`, `src/app/VerificationPromptStore.cpp`
- Test: `tests/test_verification_prompts.cpp`

**Interfaces:**
- Consumes: nothing (the first task of the change).
- Produces:
  - `enum class gladocr::BlockRemedyAction { Nothing = 0, Fix = 1, Read = 2 };` in `src/core/BlockRemedyAction.h`. The number is the index of the segment in the settings page.
  - `VerificationBlock::action` — `BlockRemedyAction`, default `BlockRemedyAction::Fix`.
  - `VerificationBlocksModel::ActionRole` — the role name `"action"`, the value is the int of the enum.
  - `VerificationBlocksModel::setAction(int row, int action)`, `setAllActions(int action)`, `actionAt(int row)`, and the properties `nothingCount`, `fixCount`, `readCount` (all `NOTIFY countsChanged`).
  - `VerificationPromptStore::actionFor(const QString &type) -> BlockRemedyAction` — the canonical mapping (the math labels follow the merged `formula` item, like `isTypeEnabled` does). A type the taxonomy does not know is `Nothing`.
  - `VerificationPromptStore::restoreBuiltIns()` — the live model goes back to the built-in defaults (the check scope as it ships, «Исправить» for every type). The user file is not touched: it is written on save.

- [ ] **Step 1: Write the failing test**

Add the slot declarations to the class in `tests/test_verification_prompts.cpp` (next to `checkEnabledRoleDoesNotShadowItemEnabled`):

```cpp
    void theActionDefaultsToFix();
    void theActionRoundTripsThroughTheUserFile();
    void aMissingFieldKeepsTheBuiltInDefault();
    void theActionCountsFollowTheTypes();
```

and the test bodies (after `checkEnabledRoleDoesNotShadowItemEnabled`):

```cpp
// The remedy of a type is «Исправить» until the operator says otherwise
// (ADR 343).
void TestVerificationPrompts::theActionDefaultsToFix()
{
    auto store = makeStore();
    QVERIFY(store);
    auto *model = dynamic_cast<VerificationBlocksModel *>(store->blockModel());
    QVERIFY(model);

    QCOMPARE(int(model->actionAt(model->rowOfType(QStringLiteral("text")))), int(BlockRemedyAction::Fix));
    QCOMPARE(int(store->actionFor(QStringLiteral("formula"))), int(BlockRemedyAction::Fix));

    model->setAction(model->rowOfType(QStringLiteral("formula")), int(BlockRemedyAction::Read));
    QCOMPARE(int(store->actionFor(QStringLiteral("formula"))), int(BlockRemedyAction::Read));
    // The math labels follow the merged item, like the check scope does.
    QCOMPARE(int(store->actionFor(QStringLiteral("equation"))), int(BlockRemedyAction::Read));
    QCOMPARE(int(store->actionFor(QStringLiteral("equation_block"))), int(BlockRemedyAction::Read));

    // A type the taxonomy does not know is not remedied.
    QCOMPARE(int(store->actionFor(QStringLiteral("no-such-type"))), int(BlockRemedyAction::Nothing));
}

// The action survives the save and the reload; the file keeps only what
// differs from the built-in defaults (ADR 343).
void TestVerificationPrompts::theActionRoundTripsThroughTheUserFile()
{
    auto store = makeStore();
    auto *model = dynamic_cast<VerificationBlocksModel *>(store->blockModel());
    QVERIFY(model);

    model->setAction(model->rowOfType(QStringLiteral("formula")), int(BlockRemedyAction::Read));
    store->save();

    const QString userPath = userPromptsPath(m_dir);
    QVERIFY(QFile::exists(userPath));
    QFile written(userPath);
    QVERIFY(written.open(QIODevice::ReadOnly));
    const QByteArray contents = written.readAll();
    QVERIFY(contents.contains("\"action\""));
    QVERIFY(contents.contains("\"read\""));

    auto settings2 = makeSettings();
    VerificationPromptStore reloaded(*settings2);
    QCOMPARE(int(reloaded.actionFor(QStringLiteral("formula"))), int(BlockRemedyAction::Read));
    QCOMPARE(int(reloaded.actionFor(QStringLiteral("text"))), int(BlockRemedyAction::Fix));
}

// A file that names only the action must not touch the check scope: the
// service types keep their built-in default (off).
void TestVerificationPrompts::aMissingFieldKeepsTheBuiltInDefault()
{
    const QString userPath = userPromptsPath(m_dir);
    QDir().mkpath(QFileInfo(userPath).absolutePath());
    QFile file(userPath);
    QVERIFY(file.open(QIODevice::WriteOnly));
    file.write("{\n"
               "  \"schemaVersion\": 1,\n"
               "  \"blocks\": [\n"
               "    {\"type\": \"formula\", \"action\": \"read\"},\n"
               "    {\"type\": \"page_number\", \"action\": \"read\"}\n"
               "  ]\n"
               "}\n");
    file.close();

    auto store = makeStore();
    QVERIFY(store);
    QVERIFY(!store->isTypeEnabled(QStringLiteral("page_number")));
    QCOMPARE(int(store->actionFor(QStringLiteral("page_number"))), int(BlockRemedyAction::Read));

    // The file is rewritten per field: the check scope is written only when
    // it differs from the built-in default.
    store->save();
    QFile rewritten(userPath);
    QVERIFY(rewritten.open(QIODevice::ReadOnly));
    const QByteArray contents = rewritten.readAll();
    QVERIFY(!contents.contains("\"enabled\""));
}

void TestVerificationPrompts::theActionCountsFollowTheTypes()
{
    auto store = makeStore();
    auto *model = dynamic_cast<VerificationBlocksModel *>(store->blockModel());
    QVERIFY(model);

    QCOMPARE(model->fixCount(), model->totalCount());
    QCOMPARE(model->nothingCount(), 0);
    QCOMPARE(model->readCount(), 0);

    model->setAction(model->rowOfType(QStringLiteral("formula")), int(BlockRemedyAction::Read));
    model->setAction(model->rowOfType(QStringLiteral("title")), int(BlockRemedyAction::Nothing));

    QCOMPARE(model->readCount(), 1);
    QCOMPARE(model->nothingCount(), 1);
    QCOMPARE(model->fixCount(), model->totalCount() - 2);
}
```

The include of the new header goes next to the store's own:

```cpp
#include "core/BlockRemedyAction.h"
```

- [ ] **Step 2: Run the test to verify it fails**

```bat
build\build-win.bat --target test_verification_prompts
build\run-ctest.bat -R test_verification_prompts --output-on-failure
```

Expected: the build fails — `BlockRemedyAction` is an unknown type (the include does not exist yet).

- [ ] **Step 3: The enum**

Create `src/core/BlockRemedyAction.h`:

```cpp
#pragma once

namespace gladocr {

// What the remedy does with a block of a given type (ADR 343): nothing, the
// fix protocol or the read protocol. The number is the index of the segment
// in the settings page, so the value travels to QML unchanged.
enum class BlockRemedyAction {
    Nothing = 0,
    Fix = 1,
    Read = 2,
};

}  // namespace gladocr
```

- [ ] **Step 4: The model and the store**

In `src/app/VerificationPromptStore.h`:

```cpp
#include "core/BlockRemedyAction.h"
```

the struct:

```cpp
struct VerificationBlock {
    QString type;         ///< Canonical block label (text, title, table, ...).
    QString name;         ///< Human-readable name for the UI.
    QString group;        ///< UI grouping: content / captions / service.
    bool enabled = true;  ///< Whether this block type is auto-verified.
    BlockRemedyAction action = BlockRemedyAction::Fix; ///< What the remedy does with it.
};
```

the model — the role, the properties, the invokables:

```cpp
    Q_PROPERTY(int nothingCount READ nothingCount NOTIFY countsChanged)
    Q_PROPERTY(int fixCount READ fixCount NOTIFY countsChanged)
    Q_PROPERTY(int readCount READ readCount NOTIFY countsChanged)

    enum Roles : int {
        TypeRole = Qt::UserRole + 1,
        NameRole,
        GroupRole,
        EnabledRole,
        ActionRole,
    };

    Q_INVOKABLE void setAction(int row, int action);
    Q_INVOKABLE void setAllActions(int action);
    Q_INVOKABLE int actionAt(int row) const;

    int nothingCount() const;
    int fixCount() const;
    int readCount() const;
```

the store — the answer for the work list and the reset of the live model:

```cpp
    // The remedy of a block type (ADR 343): what the remedy does with the
    // blocks of this type that the decision rejected.
    BlockRemedyAction actionFor(const QString &type) const;

    Q_INVOKABLE void restoreBuiltIns();  // the live model goes back to the built-in defaults
```

In `src/app/VerificationPromptStore.cpp`:

```cpp
namespace {

BlockRemedyAction actionFromString(const QString &value, BlockRemedyAction fallback)
{
    if (value == QLatin1String("nothing"))
        return BlockRemedyAction::Nothing;
    if (value == QLatin1String("fix"))
        return BlockRemedyAction::Fix;
    if (value == QLatin1String("read"))
        return BlockRemedyAction::Read;
    return fallback;
}

QString actionToString(BlockRemedyAction action)
{
    switch (action) {
    case BlockRemedyAction::Nothing:
        return QStringLiteral("nothing");
    case BlockRemedyAction::Read:
        return QStringLiteral("read");
    case BlockRemedyAction::Fix:
        break;
    }
    return QStringLiteral("fix");
}

}  // namespace
```

the role and the data:

```cpp
    case ActionRole:
        return int(block.action);
```

```cpp
        {ActionRole, "action"},
```

the setters:

```cpp
void VerificationBlocksModel::setAction(int row, int action)
{
    if (row < 0 || row >= m_blocks.size())
        return;
    const auto value = static_cast<BlockRemedyAction>(action);
    if (m_blocks[row].action == value)
        return;
    m_blocks[row].action = value;
    emit dataChanged(index(row), index(row), {ActionRole});
    ++m_revision;
    emit countsChanged();
}

void VerificationBlocksModel::setAllActions(int action)
{
    bool changed = false;
    const auto value = static_cast<BlockRemedyAction>(action);
    for (int i = 0; i < m_blocks.size(); ++i) {
        if (m_blocks[i].action == value)
            continue;
        m_blocks[i].action = value;
        changed = true;
    }
    if (!changed || m_blocks.isEmpty())
        return;
    emit dataChanged(index(0), index(m_blocks.size() - 1), {ActionRole});
    ++m_revision;
    emit countsChanged();
}
```

the counters:

```cpp
int VerificationBlocksModel::nothingCount() const
{
    int count = 0;
    for (const VerificationBlock &block : m_blocks) {
        if (block.action == BlockRemedyAction::Nothing)
            ++count;
    }
    return count;
}

int VerificationBlocksModel::fixCount() const
{
    int count = 0;
    for (const VerificationBlock &block : m_blocks) {
        if (block.action == BlockRemedyAction::Fix)
            ++count;
    }
    return count;
}

int VerificationBlocksModel::readCount() const
{
    int count = 0;
    for (const VerificationBlock &block : m_blocks) {
        if (block.action == BlockRemedyAction::Read)
            ++count;
    }
    return count;
}
```

the store's answer:

```cpp
BlockRemedyAction VerificationPromptStore::actionFor(const QString &type) const
{
    const QString canonical = canonicalType(type);
    for (const VerificationBlock &block : m_model->blocks()) {
        if (block.type == canonical)
            return block.action;
    }
    return BlockRemedyAction::Nothing;
}

void VerificationPromptStore::restoreBuiltIns()
{
    m_blocks = builtInBlocks();
    rebuildModel();
}
```

the loader — a missing field is the built-in default of that type:

```cpp
        if (obj.contains(QStringLiteral("enabled")))
            block->enabled = obj.value(QStringLiteral("enabled")).toBool(block->enabled);
        if (obj.contains(QStringLiteral("action")))
            block->action = actionFromString(obj.value(QStringLiteral("action")).toString(), block->action);
```

(the old line read `toBool(true)` — that is the bug this task fixes.)

the writer — per field:

```cpp
    QJsonArray changedBlocks;
    for (const VerificationBlock &block : m_model->blocks()) {
        QJsonObject obj{{QStringLiteral("type"), block.type}};
        bool differs = false;
        for (const VerificationBlock &base : builtIn) {
            if (base.type != block.type)
                continue;
            if (base.enabled != block.enabled) {
                obj.insert(QStringLiteral("enabled"), block.enabled);
                differs = true;
            }
            if (base.action != block.action) {
                obj.insert(QStringLiteral("action"), actionToString(block.action));
                differs = true;
            }
            break;
        }
        if (differs)
            changedBlocks.append(obj);
    }
```

(the old code compared only the enablement and wrote the whole entry; the schema version stays `1` — a file without an action means «Исправить», which is the built-in default.)

- [ ] **Step 5: Run the test to verify it passes**

```bat
build\build-win.bat --target test_verification_prompts
build\run-ctest.bat -R test_verification_prompts --output-on-failure
```

Expected: PASS.

- [ ] **Step 6: Commit**

```bat
git add src/core/BlockRemedyAction.h src/app/VerificationPromptStore.h src/app/VerificationPromptStore.cpp tests/test_verification_prompts.cpp
git commit -m "feat: the store keeps the action of every block type"
```

---

### Task 2: The work list splits the blocks by the action

The remedy works on the blocks the decision rejected. Which protocol treats them is now a question of the type: the work list answers it and hands the two lists over — the fix list and the read list. A type marked «Ничего» is in neither.

**Files:**
- Modify: `src/app/BlockWorkList.h`, `src/app/BlockWorkList.cpp`
- Test: `tests/test_verification_queue.cpp`

**Interfaces:**
- Consumes: `VerificationPromptStore::actionFor(const QString &type)` (Task 1), `BlockTransitions::needsFix`, `BoxTransitions::userOwned`.
- Produces:
  - `enum class BlockWorkList::RemedyLeg { Fix, Read };`
  - `struct BlockWorkList::RemedyWork { QList<Task> fix; QList<Task> read; bool isEmpty() const; int size() const; };`
  - `BlockWorkList::RemedyWork remedyBlocks(const QList<int> &pages, bool includeAnswered = false) const;` — the rejected blocks, split by the action of their type. With `includeAnswered` the blocks the remedy has already answered come back too (the shape of the redo).

- [ ] **Step 1: Write the failing test**

Add to the class in `tests/test_verification_queue.cpp`:

```cpp
    void theRemedyIsSplitByTheActionOfTheType();
    void aTypeTheOperatorLeftAloneIsNotRemedied();
    void theRemedyOfAnUncheckedTypeStays();
    void theRedoWidensTheRemedy();
    void theUserOwnedBlocksNeverEnterTheRemedy();
    void aBlockWithoutAVerdictNeverEntersTheRemedy();
```

and the bodies (the fixture is the one of this file; `QueueFixture::verification()` gives the store, `model->setAction(...)` sets the action):

```cpp
// The remedy of a block follows the action of its type: the fix protocol for
// one list, the read protocol for the other (ADR 343).
void TestVerificationQueue::theRemedyIsSplitByTheActionOfTheType()
{
    QueueFixture fixture(m_dir);
    auto *model = qobject_cast<VerificationBlocksModel *>(fixture.verification().blockModel());
    QVERIFY(model);
    model->setAction(model->rowOfType(QStringLiteral("text")), int(BlockRemedyAction::Read));

    BoundingBox mismatch = textBox(QStringLiteral("text"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    BoundingBox other = textBox(QStringLiteral("title"), QStringLiteral("heading"));
    other.checkStatus = BoxCheckStatus::Mismatch;
    makeDocument(fixture.document(), {mismatch, other});

    const auto work = fixture.workList().remedyBlocks({0});
    QCOMPARE(work.read.size(), 1);
    QCOMPARE(work.read.first().box, 0);
    QCOMPARE(work.fix.size(), 1);
    QCOMPARE(work.fix.first().box, 1);
    QCOMPARE(work.size(), 2);
}

// The type the operator left alone is in neither list: the remedy does not
// touch it (ADR 343).
void TestVerificationQueue::aTypeTheOperatorLeftAloneIsNotRemedied()
{
    QueueFixture fixture(m_dir);
    auto *model = qobject_cast<VerificationBlocksModel *>(fixture.verification().blockModel());
    QVERIFY(model);
    model->setAction(model->rowOfType(QStringLiteral("text")), int(BlockRemedyAction::Nothing));

    BoundingBox mismatch = textBox(QStringLiteral("text"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    makeDocument(fixture.document(), {mismatch});

    const auto work = fixture.workList().remedyBlocks({0});
    QVERIFY(work.isEmpty());
    QCOMPARE(work.size(), 0);
}

// The action is the rule of the remedy; the check scope is a rule of the
// check. A type the operator took off the check is still remedied.
void TestVerificationQueue::theRemedyOfAnUncheckedTypeStays()
{
    QueueFixture fixture(m_dir);
    auto *model = qobject_cast<VerificationBlocksModel *>(fixture.verification().blockModel());
    QVERIFY(model);
    model->setEnabled(model->rowOfType(QStringLiteral("text")), false);

    BoundingBox mismatch = textBox(QStringLiteral("text"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    makeDocument(fixture.document(), {mismatch});

    const auto work = fixture.workList().remedyBlocks({0});
    QCOMPARE(work.fix.size(), 1);
}

// The redo takes the blocks the remedy has already answered too.
void TestVerificationQueue::theRedoWidensTheRemedy()
{
    QueueFixture fixture(m_dir);

    BoundingBox mismatch = textBox(QStringLiteral("text"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    BoundingBox answered = textBox(QStringLiteral("title"), QStringLiteral("fixed"));
    answered.checkStatus = BoxCheckStatus::Mismatch;
    answered.fixStatus = BoxFixStatus::Fixed;
    // The fixer left its correction: the judged layer is the correction now,
    // so the block waits for the check and not for another remedy.
    answered.correctedText = QStringLiteral("corrected");
    makeDocument(fixture.document(), {mismatch, answered});

    QCOMPARE(fixture.workList().remedyBlocks({0}).size(), 1);
    QCOMPARE(fixture.workList().remedyBlocks({0}, true).size(), 2);
}

// The blocks the user owns never enter the remedy — on either layer, and
// whatever the layer in view says (ADR 343).
void TestVerificationQueue::theUserOwnedBlocksNeverEnterTheRemedy()
{
    QueueFixture fixture(m_dir);
    BoundingBox mismatch = textBox(QStringLiteral("text"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    BoundingBox edited = textBox(QStringLiteral("text"), QStringLiteral("hand written"));
    edited.checkStatus = BoxCheckStatus::Edited;
    BoundingBox approved = textBox(QStringLiteral("title"), QStringLiteral("rejected text"));
    approved.checkStatus = BoxCheckStatus::Mismatch;
    approved.correctedText = QStringLiteral("confirmed correction");
    approved.correctedCheckStatus = BoxCheckStatus::Approved;
    // The user reads the rejected text layer again, but the confirmation
    // lives on the correction layer: the block is still the user's.
    approved.useCorrectedText = false;

    makeDocument(fixture.document(), {mismatch, edited, approved});

    const auto work = fixture.workList().remedyBlocks({0});
    QCOMPARE(work.fix.size(), 1);
    QCOMPARE(work.fix.first().box, 0);
    QCOMPARE(work.read.size(), 0);
    QCOMPARE(work.size(), 1);
}

// A block the decision model never judged has nothing to remedy: only the
// rejected one is taken.
void TestVerificationQueue::aBlockWithoutAVerdictNeverEntersTheRemedy()
{
    QueueFixture fixture(m_dir);
    BoundingBox unchecked = textBox(QStringLiteral("text"), QStringLiteral("plain"));
    BoundingBox mismatch = textBox(QStringLiteral("title"), QStringLiteral("wrong"));
    mismatch.checkStatus = BoxCheckStatus::Mismatch;

    makeDocument(fixture.document(), {unchecked, mismatch});

    const auto work = fixture.workList().remedyBlocks({0});
    QCOMPARE(work.fix.size(), 1);
    QCOMPARE(work.fix.first().box, 1);
    QCOMPARE(work.read.size(), 0);
    QCOMPARE(work.size(), 1);
}
```

- [ ] **Step 2: Run the test to verify it fails**

```bat
build\build-win.bat --target test_verification_queue
build\run-ctest.bat -R test_verification_queue --output-on-failure
```

Expected: the build fails — `remedyBlocks` is not a member of `BlockWorkList`.

- [ ] **Step 3: The work list**

In `src/app/BlockWorkList.h`, next to `Task`:

```cpp
    // The protocol of a leg of the remedy (ADR 344): the fix corrects the
    // candidate, the read writes the block from the image.
    enum class RemedyLeg {
        Fix,
        Read,
    };

    // The remedy work: the blocks the fix protocol takes and the blocks the
    // read protocol takes (ADR 343).
    struct RemedyWork {
        QList<Task> fix;
        QList<Task> read;
        bool isEmpty() const { return fix.isEmpty() && read.isEmpty(); }
        int size() const { return fix.size() + read.size(); }
    };
```

and the collector, next to `fixableBlocks`:

```cpp
    // The blocks the remedy takes over the scope, split by the action of
    // their type: the fix protocol for one list, the read protocol for the
    // other, nothing for the type the operator left alone (ADR 343). With
    // includeAnswered the blocks the remedy has already answered come back
    // too — the shape of the redo.
    RemedyWork remedyBlocks(const QList<int> &pages, bool includeAnswered = false) const;
```

In `src/app/BlockWorkList.cpp`:

```cpp
BlockWorkList::RemedyWork BlockWorkList::remedyBlocks(const QList<int> &pages, bool includeAnswered) const
{
    RemedyWork work;
    for (const int page : pages) {
        if (!m_deps.document.isValidIndex(page))
            continue;
        const DocumentPage &docPage = m_deps.document.page(page);
        if (!docPage.recognized || docPage.result.pages.isEmpty())
            continue;
        const OcrPage &ocrPage = docPage.result.pages.first();
        for (int i = 0; i < ocrPage.boxes.size(); ++i) {
            const BoundingBox &box = ocrPage.boxes.at(i);
            if (userOwned(box))
                continue;
            // The block waits for a remedy: the decision rejected it and
            // nobody has answered it yet. The redo takes the answered ones
            // too.
            if (!BoxTransitions::needsFix(box) && (!includeAnswered || box.fixStatus == BoxFixStatus::None))
                continue;
            switch (m_deps.verification.actionFor(box.label)) {
            case BlockRemedyAction::Fix:
                work.fix.append({page, i});
                break;
            case BlockRemedyAction::Read:
                work.read.append({page, i});
                break;
            case BlockRemedyAction::Nothing:
                break;
            }
        }
    }
    return work;
}
```

- [ ] **Step 4: Run the test to verify it passes**

```bat
build\build-win.bat --target test_verification_queue
build\run-ctest.bat -R test_verification_queue --output-on-failure
```

Expected: PASS — and the other slots of the file still pass.

- [ ] **Step 5: Commit**

```bat
git add src/app/BlockWorkList.h src/app/BlockWorkList.cpp tests/test_verification_queue.cpp
git commit -m "feat: the work list splits the remedy by the action of the type"
```

---

### Task 3: The plan of the legs

The remedy is two legs: the fix leg and the read leg. The order is a fact of the run, not of the queue — a small plan class holds it, so the order can be tested without a model and without a server.

**Files:**
- Create: `src/app/RemedyLegs.h`, `src/app/RemedyLegs.cpp`
- Create: `tests/test_remedy_legs.cpp`
- Modify: `tests/CMakeLists.txt`
- Modify: `src/CMakeLists.txt` (the new app-layer files must be registered in the `gladocr_app` target for the link)

**Interfaces:**
- Consumes: `BlockWorkList::RemedyWork`, `BlockWorkList::RemedyLeg` (Task 2).
- Produces:
  - `class gladocr::RemedyLegs` — the constructor takes a `BlockWorkList::RemedyWork`; `takeNext(Leg &leg)` hands out the next leg and removes it from the plan; `hasNext()` says whether one is left; `dropPending()` forgets the leg that had not started (the stop).
  - `struct RemedyLegs::Leg { BlockWorkList::RemedyLeg protocol; QList<BlockWorkList::Task> tasks; };`

- [ ] **Step 1: Write the failing test**

Create `tests/test_remedy_legs.cpp`:

```cpp
#include <QtTest>

#include "app/RemedyLegs.h"

using namespace gladocr;

namespace {

BlockWorkList::Task task(int page, int box)
{
    return BlockWorkList::Task{page, box};
}

}  // namespace

// The plan of a remedy run: the fix leg first, the read leg second
// (ADR 344).
class TestRemedyLegs : public QObject
{
    Q_OBJECT

private slots:
    void theFixLegComesFirst();
    void theReadLegRunsAlone();
    void anEmptyWorkHasNoLegs();
    void theStopDropsThePendingLeg();
};

void TestRemedyLegs::theFixLegComesFirst()
{
    BlockWorkList::RemedyWork work;
    work.fix = {task(0, 1)};
    work.read = {task(0, 2), task(1, 0)};

    RemedyLegs legs(work);
    QVERIFY(legs.hasNext());

    RemedyLegs::Leg leg;
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Fix));
    QCOMPARE(leg.tasks.size(), 1);
    QCOMPARE(leg.tasks.first().box, 1);

    QVERIFY(legs.hasNext());
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Read));
    QCOMPARE(leg.tasks.size(), 2);

    QVERIFY(!legs.hasNext());
    QVERIFY(!legs.takeNext(leg));
}

void TestRemedyLegs::theReadLegRunsAlone()
{
    BlockWorkList::RemedyWork work;
    work.read = {task(0, 0)};

    RemedyLegs legs(work);
    RemedyLegs::Leg leg;
    QVERIFY(legs.takeNext(leg));
    QCOMPARE(int(leg.protocol), int(BlockWorkList::RemedyLeg::Read));
    QVERIFY(!legs.hasNext());
}

void TestRemedyLegs::anEmptyWorkHasNoLegs()
{
    RemedyLegs legs(BlockWorkList::RemedyWork{});
    QVERIFY(!legs.hasNext());
    RemedyLegs::Leg leg;
    QVERIFY(!legs.takeNext(leg));
}

void TestRemedyLegs::theStopDropsThePendingLeg()
{
    BlockWorkList::RemedyWork work;
    work.fix = {task(0, 0)};
    work.read = {task(0, 1)};

    RemedyLegs legs(work);
    legs.dropPending();
    QVERIFY(!legs.hasNext());
}

QTEST_MAIN(TestRemedyLegs)

#include "test_remedy_legs.moc"
```

- [ ] **Step 2: Register the test**

In `tests/CMakeLists.txt`, next to the registration of `test_verification_prompts`:

```cmake
# The plan of a remedy run: the order of the legs (ADR 344).
qt_add_executable(test_remedy_legs test_remedy_legs.cpp)

target_link_libraries(test_remedy_legs PRIVATE
    Qt6::Test
    gladocr_app
)
add_test(NAME test_remedy_legs COMMAND test_remedy_legs)
```

- [ ] **Step 3: Run the test to verify it fails**

```bat
build\build-win.bat --target test_remedy_legs
build\run-ctest.bat -R test_remedy_legs --output-on-failure
```

Expected: the build fails — `app/RemedyLegs.h` does not exist.

- [ ] **Step 4: The plan**

Create `src/app/RemedyLegs.h`:

```cpp
#pragma once

#include <QList>

#include "app/BlockWorkList.h"

namespace gladocr {

// The legs of one remedy run and their order (ADR 344): the fix leg first,
// the read leg second. The class is the plan, not the runner: it says what
// comes next and forgets the leg that has run.
class RemedyLegs
{
public:
    // One leg: the protocol and the blocks it takes.
    struct Leg {
        BlockWorkList::RemedyLeg protocol = BlockWorkList::RemedyLeg::Fix;
        QList<BlockWorkList::Task> tasks;
    };

    explicit RemedyLegs(const BlockWorkList::RemedyWork &work);

    // The next leg, taken out of the plan.
    bool takeNext(Leg &leg);
    bool hasNext() const { return !m_legs.isEmpty(); }
    // The stop dropped the leg that had not started yet.
    void dropPending() { m_legs.clear(); }

private:
    QList<Leg> m_legs;
};

}  // namespace gladocr
```

Create `src/app/RemedyLegs.cpp`:

```cpp
#include "app/RemedyLegs.h"

namespace gladocr {

RemedyLegs::RemedyLegs(const BlockWorkList::RemedyWork &work)
{
    if (!work.fix.isEmpty())
        m_legs.append({BlockWorkList::RemedyLeg::Fix, work.fix});
    if (!work.read.isEmpty())
        m_legs.append({BlockWorkList::RemedyLeg::Read, work.read});
}

bool RemedyLegs::takeNext(Leg &leg)
{
    if (m_legs.isEmpty())
        return false;
    leg = m_legs.takeFirst();
    return true;
}

}  // namespace gladocr
```

- [ ] **Step 5: Run the test to verify it passes**

```bat
build\build-win.bat --target test_remedy_legs
build\run-ctest.bat -R test_remedy_legs --output-on-failure
```

Expected: PASS.

- [ ] **Step 6: Commit**

```bat
git add src/app/RemedyLegs.h src/app/RemedyLegs.cpp tests/test_remedy_legs.cpp tests/CMakeLists.txt
git commit -m "feat: the plan of a remedy run keeps the order of the legs"
```

---

### Task 4: The queue runs both legs in one run

The queue owns the protocol and the run. It gains one entry point: `runRemedy()` takes the work, runs the fix leg and, when that leg ends, the read leg — one run, one stop, one «finished». A stop drops the leg that had not started.

**Files:**
- Modify: `src/app/RemedyQueue.h`, `src/app/RemedyQueue.cpp`
- Modify: `src/app/BlockQueue.h`, `src/app/BlockQueue.cpp`
- Test: `tests/test_remedy_legs.cpp` (the plan it runs is covered there); the queue itself has no unit harness — the decision and the fix queues have none either, and the auto pipeline (Task 7) is where the run is exercised.

**Interfaces:**
- Consumes: `RemedyLegs` (Task 3), `BlockWorkList::RemedyWork` (Task 2).
- Produces:
  - `RemedyQueue::runRemedy(const BlockWorkList::RemedyWork &work, const PrepareTask &prepare = {}) -> bool` — the run over both legs.
  - `RemedyQueue::remedyFinished()` — the whole remedy is done (the last leg answered). The auto pipeline stage listens to this signal instead of `BlockQueue::finished`.
  - `BlockQueue::aborted()` — a protected virtual hook, called by `stop()` before the finished signal: a stopped run drops the leg it had lined up.

- [ ] **Step 1: The hook in the queue base**

In `src/app/BlockQueue.h`, next to `finishRun()`:

```cpp
    // The run was stopped: the role drops the work it had lined up for the
    // next leg.
    virtual void aborted() {}
```

In `src/app/BlockQueue.cpp`, in `stop()` — the call goes before the finished signal, so the role has dropped its work when the waiter hears the stop:

```cpp
void BlockQueue::stop()
{
    m_queue.clear();
    if (m_active) {
        m_active = false;
        m_page = -1;
        m_boxIndex = -1;
        aborted();
        emit stateChanged();
        m_deps.gate.release(this);
        // The waiter has to hear it: a stage that waits for the queue would
        // wait for a work list that is gone (ADR 257). The gate is free by
        // then — a stage that starts the next queue inside this signal must
        // not be refused by its own run.
        emit finished();
    }
    if (requestBusy())
        stopRequest();
}
```

- [ ] **Step 2: The remedy queue**

In `src/app/RemedyQueue.h`:

```cpp
#include <memory>

#include "app/RemedyLegs.h"
```

the entry point, next to `runFix` / `runRead`:

```cpp
    // One remedy over the scope: the fix leg and the read leg, one after the
    // other (ADR 344). The work carries the two lists; the plan carries the
    // order.
    bool runRemedy(const BlockWorkList::RemedyWork &work, const PrepareTask &prepare = {});
```

the signal:

```cpp
signals:
    void blockFixed(int pageIndex, int boxIndex, const gladocr::CheckResult &result);
    void blockRead(int pageIndex, int boxIndex, const gladocr::CheckResult &result);
    // The whole remedy is done: both legs, the last one answered.
    void remedyFinished();
```

the protected hook and the members:

```cpp
protected:
    void beginRun() override;
    void startTask(const Task &task, const BoundingBox &box, const QImage &crop, const QString &text) override;
    void stopRequest() override;
    void finishRun() override;
    void aborted() override;

private:
    bool startNextLeg();

    Deps m_deps;
    FixController m_fix;
    Protocol m_protocol = Protocol::Fix;
    // The plan of the run in flight: the legs that are left (ADR 344).
    std::unique_ptr<RemedyLegs> m_legs;
    PrepareTask m_legPrepare;
```

In `src/app/RemedyQueue.cpp`, in the constructor — after the existing connections:

```cpp
    // The legs of a remedy run: when a leg ends, the next one starts. The
    // gate is free by then — the queue releases it before the finished
    // signal — so the next leg is not refused by the run that just ended.
    connect(this, &BlockQueue::finished, this, [this]() {
        if (!m_legs)
            return;
        if (m_legs->hasNext()) {
            startNextLeg();
            return;
        }
        m_legs.reset();
        emit remedyFinished();
    });
```

the run itself:

```cpp
bool RemedyQueue::runRemedy(const BlockWorkList::RemedyWork &work, const PrepareTask &prepare)
{
    m_legs = std::make_unique<RemedyLegs>(work);
    m_legPrepare = prepare;
    if (startNextLeg())
        return true;
    m_legs.reset();
    return false;
}

bool RemedyQueue::startNextLeg()
{
    RemedyLegs::Leg leg;
    if (!m_legs || !m_legs->takeNext(leg))
        return false;
    if (leg.protocol == BlockWorkList::RemedyLeg::Read)
        return runRead(leg.tasks, m_legPrepare);
    return runFix(leg.tasks, m_legPrepare);
}

void RemedyQueue::aborted()
{
    if (m_legs)
        m_legs->dropPending();
}
```

- [ ] **Step 3: Build and run the suites around the change**

```bat
build\build-win.bat --target gladocr_app
build\run-ctest.bat -R "test_remedy_legs|test_verification_queue|test_verification_prompts|test_fix_protocol|test_auto_pipeline" --output-on-failure
```

Expected: PASS — the protocols and the pipeline are untouched.

- [ ] **Step 4: Commit**

```bat
git add src/app/RemedyQueue.h src/app/RemedyQueue.cpp src/app/BlockQueue.h src/app/BlockQueue.cpp
git commit -m "feat: the remedy queue runs the fix leg and the read leg in one run"
```

---

### Task 5: The controller runs the remedy, the button counts it

The scope entry point becomes one action that follows the settings: the work list is split, the queue runs both legs. The count on the button becomes the size of that work list — the number of requests the run makes.

**Files:**
- Modify: `src/app/AppController.h`, `src/app/AppController.cpp`
- Modify: `src/app/AvailabilityPresenter.h`, `src/app/AvailabilityPresenter.cpp`
- Test: `tests/test_availability_presenter.cpp`

**Interfaces:**
- Consumes: `RemedyQueue::runRemedy()` (Task 4), `BlockWorkList::remedyBlocks()` (Task 2).
- Produces:
  - `AppController::remedyScopeBlocks(RerunMode mode = RerunMode::SkipDone)` — the invokable the header calls; it replaces `fixScopeProblemBlocks` and `readScopeBlocks`.
  - `AppController::scopedRemedyCount` — the property the badge reads; it replaces `scopedPendingFixCount`.
  - `AvailabilityPresenter::scopedRemedyCount()` — the size of the remedy work list over the scope.

- [ ] **Step 1: Write the failing test**

Add to the class in `tests/test_availability_presenter.cpp`:

```cpp
    void theRemedyCountIsTheWorkList();
```

and the body (the fixture of this file; `makePage` appends a page of markup blocks — the test needs blocks with a verdict, so it writes them itself):

```cpp
// The number on the button is the number of requests the remedy run makes
// (ADR 345): the rejected blocks whose type the remedy touches.
void TestAvailabilityPresenter::theRemedyCountIsTheWorkList()
{
    AvailabilityFixture fixture(m_dir);
    QVERIFY(fixture.document().appendImage(m_dir.filePath(QStringLiteral("page.png"))));
    const int index = fixture.document().pageCount() - 1;
    fixture.document().page(index).recognized = true;
    OcrPage page;
    BoundingBox mismatch;
    mismatch.label = QStringLiteral("text");
    mismatch.text = QStringLiteral("wrong");
    mismatch.checkStatus = BoxCheckStatus::Mismatch;
    page.boxes.push_back(mismatch);
    fixture.document().page(index).result.pages = {page};

    QCOMPARE(fixture.presenter().scopedRemedyCount(), 1);
}
```

- [ ] **Step 2: Run the test to verify it fails**

```bat
build\build-win.bat --target test_availability_presenter
build\run-ctest.bat -R test_availability_presenter --output-on-failure
```

Expected: the build fails — `scopedRemedyCount` is not a member of the presenter.

- [ ] **Step 3: The presenter**

In `src/app/AvailabilityPresenter.h`, next to `scopedPendingFixCount`:

```cpp
    // The blocks the remedy would take right now (ADR 345): the rejected
    // blocks whose type the remedy touches, both legs together.
    int scopedRemedyCount() const;
```

In `src/app/AvailabilityPresenter.cpp`:

```cpp
int AvailabilityPresenter::scopedRemedyCount() const
{
    return m_deps.workList.remedyBlocks(scopePages()).size();
}
```

- [ ] **Step 4: The controller**

In `src/app/AppController.h`:

```cpp
    Q_PROPERTY(int scopedRemedyCount READ scopedRemedyCount NOTIFY availabilityChanged)
```

replacing the property `scopedPendingFixCount`, and the accessor:

```cpp
    int scopedRemedyCount() const { return m_availability.scopedRemedyCount(); }
```

the invokable:

```cpp
    // The remedy over the scope (ADR 344): the types marked «Исправить» are
    // corrected, the types marked «Перечитать» are written from the image,
    // the types marked «Ничего» are left alone.
    Q_INVOKABLE void remedyScopeBlocks(RerunMode mode = RerunMode::SkipDone);
```

replacing `fixScopeProblemBlocks` and `readScopeBlocks`.

In `src/app/AppController.cpp`:

```cpp
void AppController::remedyScopeBlocks(RerunMode mode)
{
    if (m_layout.busy() || checkBusy())
        return;
    const bool redo = mode == RerunMode::RedoAll;
    const BlockWorkList::RemedyWork work = m_workList.remedyBlocks(scopePages(), redo);
    if (work.isEmpty()) {
        setStatus(StatusMessage::translate("AppController", "Nothing to fix: the blocks in scope do not wait for a remedy"));
        return;
    }
    if (!redo) {
        m_remedyQueue.runRemedy(work);
        return;
    }
    // The redo is a clean slate: the stored correction is erased before the
    // request is built, so the fixer judges the block's own text — the hook
    // runs inside the queue, ahead of the candidate readout.
    m_remedyQueue.runRemedy(work, [this](const BlockWorkList::Task &task) {
        applyBoxTransition(task.page, task.box, [](BoundingBox &box) {
            if (box.fixStatus != BoxFixStatus::None)
                BoxTransitions::correctionReverted(box);
        });
    });
}
```

Then, with `grep -rn "fixScopeProblemBlocks\|readScopeBlocks\|scopedPendingFixCount\|scopedReadBlockCount\|scopeReadHasResults" src/ tests/`:

- every call of `fixScopeProblemBlocks` becomes `remedyScopeBlocks` (the header — Task 6);
- `readScopeBlocks` is removed together with its declaration and the `scopeReadHasResults` property if nothing else reads it (`grep -rn "scopeReadHasResults" src/ tests/` — the block's own read stays, the scope read goes);
- `scopedPendingFixCount` and `scopedReadBlockCount` are removed from the presenter and the controller.

The single-block actions stay as they are — `fixSelectedBlock()` and `readSelectedBlock()` are the manual choice of the block's mini-toolbar and they ignore the settings.

- [ ] **Step 5: Run the test to verify it passes**

```bat
build\build-win.bat --target test_availability_presenter gladocr_app
build\run-ctest.bat -R "test_availability_presenter|test_verification_queue|test_auto_pipeline" --output-on-failure
```

Expected: PASS.

- [ ] **Step 6: Commit**

```bat
git add src/app/AppController.h src/app/AppController.cpp src/app/AvailabilityPresenter.h src/app/AvailabilityPresenter.cpp tests/test_availability_presenter.cpp
git commit -m "feat: the scope remedy follows the action of the type"
```

---

### Task 6: The settings page is a table

The page stops being three cards of checkboxes and becomes one table: the type, the check scope, the action. The action is a segmented control of three words; the check scope keeps its checkbox. Above the table: the bulk actions of both columns. Below it: the counters of both columns.

**Files:**
- Modify: `src/qml/Settings/VerificationBlocksTab.qml`
- Modify: `src/qml/Settings/VerificationSection.qml`
- Modify: `src/app/VerificationPromptStore.h` — the dead `blockGroupCounts` goes
- Modify: `src/app/VerificationPromptStore.cpp` — the dead `blockGroupCounts` goes
- Test: `tests/test_settings_window_qml.cpp`

**Interfaces:**
- Consumes: `Verification.blockModel` with the roles `type`, `name`, `group`, `checkEnabled`, `action`; the invokables `rowOfType(type)`, `setEnabled(row, on)`, `setAction(row, action)`, `setAllEnabled(on)`, `setAllActions(action)`; the properties `enabledCount`, `totalCount`, `nothingCount`, `fixCount`, `readCount` (Task 1).
- Produces: the page reads `Verification.blockModel.actionAt(row)` — the enum number is the index of the segment.

- [ ] **Step 1: Write the failing test**

Add to the class in `tests/test_settings_window_qml.cpp`:

```cpp
    void theCancelRestoresTheAction();
```

and the body (next to `theCancelRestoresTheBlockTypes`):

```cpp
// The action of a type is part of the session: Cancel puts it back where
// the session found it (ADR 343).
void TestSettingsWindowQml::theCancelRestoresTheAction()
{
    const std::unique_ptr<QObject> window = loadWindow();
    QVERIFY2(window, qPrintable(m_warnings.join(QStringLiteral("; "))));
    QCoreApplication::processEvents();
    QVERIFY2(m_warnings.isEmpty(), qPrintable(m_warnings.join(QStringLiteral("; "))));

    QVERIFY(QMetaObject::invokeMethod(window.get(), "show"));
    QCoreApplication::processEvents();

    auto *model = qobject_cast<VerificationBlocksModel *>(m_verification->blockModel());
    QVERIFY(model);
    const int row = model->rowOfType(QStringLiteral("formula"));
    QVERIFY(row >= 0);
    const int before = model->actionAt(row);

    model->setAction(row, before == int(BlockRemedyAction::Read) ? int(BlockRemedyAction::Fix)
                                                                  : int(BlockRemedyAction::Read));
    QCOMPARE(model->actionAt(row), before == int(BlockRemedyAction::Read) ? int(BlockRemedyAction::Fix)
                                                                            : int(BlockRemedyAction::Read));

    QVERIFY(QMetaObject::invokeMethod(window.get(), "cancelAll"));
    QCoreApplication::processEvents();

    QCOMPARE(model->actionAt(row), before);
}
```

- [ ] **Step 2: Run the test to verify it fails**

```bat
build\build-win.bat --target test_settings_window_qml
build\run-ctest.bat -R test_settings_window_qml --output-on-failure
```

Expected: FAIL — the action is not restored (the snapshot carries the check scope only).

- [ ] **Step 3: The session snapshot**

In `src/qml/Settings/VerificationSection.qml`:

```qml
    function captureBlockTypes() {
        const model = Verification.blockModel
        const state = {}
        for (let row = 0; row < model.totalCount; ++row)
            state[model.typeAt(row)] = { enabled: model.enabledAt(row), action: model.actionAt(row) }
        return state
    }

    function restoreBlockTypes() {
        if (!root.blockTypeSnapshot)
            return
        const model = Verification.blockModel
        for (const type in root.blockTypeSnapshot) {
            const row = model.rowOfType(type)
            if (row < 0)
                continue
            model.setEnabled(row, root.blockTypeSnapshot[type].enabled)
            model.setAction(row, root.blockTypeSnapshot[type].action)
        }
    }
```

- [ ] **Step 4: The table**

In `src/qml/Settings/VerificationBlocksTab.qml` — replace the `BlockTypeRow` component and the three-card block with the table.

The options of the action, next to `reasoningOptions`:

```qml
    readonly property var actionOptions: [
        { label: qsTr("Nothing") },
        { label: qsTr("Fix") },
        { label: qsTr("Read") }
    ]
```

the row:

```qml
    component BlockTypeRow: RowLayout {
        id: typeRow

        required property string type
        required property string name
        required property bool checkEnabled
        required property int action

        Layout.fillWidth: true
        Layout.preferredHeight: Theme.rowHeightCompact
        spacing: Theme.spacing

        LLOCheckBox {
            checked: typeRow.checkEnabled
            onClicked: {
                const sourceRow = Verification.blockModel.rowOfType(typeRow.type)
                if (sourceRow >= 0) {
                    Verification.blockModel.setEnabled(sourceRow, checked)
                    root.edited()
                }
            }
        }

        LLOLabel {
            Layout.fillWidth: true
            text: BlockNames.displayName(typeRow.name, typeRow.type)
            font.pixelSize: Theme.bodySize
            color: Theme.textPrimary
            elide: Text.ElideRight
        }

        SegmentedControl {
            currentIndex: typeRow.action
            options: root.actionOptions
            onActivated: (idx) => {
                const sourceRow = Verification.blockModel.rowOfType(typeRow.type)
                if (sourceRow >= 0) {
                    Verification.blockModel.setAction(sourceRow, idx)
                    root.edited()
                }
            }
        }
    }
```

(the row is no longer a toggle: the tap handler that flipped the check is gone, the control in the row takes its own clicks.)

the head of the table — two rows: the title and the bulk actions of the check scope above, the bulk actions of the action column below.

The head must fit the page in the shipped language. The width budget is ~760 px (720 px at the minimum window width), and the Russian strings are longer than the English ones — measure the Russian strings, not the English ones, and report the numbers in the task report.

The first row carries the title, the bulk actions of the check scope and «Сбросить»:

```qml
        RowLayout {
            Layout.fillWidth: true
            Layout.topMargin: Theme.spacingLarge
            spacing: Theme.spacing

            LLOLabel {
                text: qsTr("Block types to check")
                font.pixelSize: Theme.bodySize
                color: Theme.textPrimary
            }
            LLOLabel {
                text: qsTr("Select all")
                font.pixelSize: Theme.footnoteSize
                color: selAllHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllEnabled(true)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: selAllHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            LLOLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            LLOLabel {
                text: qsTr("Deselect all")
                font.pixelSize: Theme.footnoteSize
                color: selNoneHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllEnabled(false)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: selNoneHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            LLOLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            LLOLabel {
                text: qsTr("Reset")
                font.pixelSize: Theme.footnoteSize
                color: resetTypesHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        // Both axes go back to the built-in defaults: the check
                        // scope as it ships and the fix for every type. The user
                        // file is not touched here — it is written on save.
                        Verification.restoreBuiltIns()
                        root.edited()
                    }
                }
                HoverHandler {
                    id: resetTypesHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            Item { Layout.fillWidth: true }
        }
```

The second row carries the bulk actions of the action column:

```qml
        RowLayout {
            Layout.fillWidth: true
            spacing: Theme.spacing

            LLOLabel {
                text: qsTr("All → fix")
                font.pixelSize: Theme.footnoteSize
                color: allFixHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        // The index of the segment is the value of the action
                        // (ADR 343): 1 is the fix, 2 is the read.
                        Verification.blockModel.setAllActions(1)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allFixHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            LLOLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            LLOLabel {
                text: qsTr("All → read")
                font.pixelSize: Theme.footnoteSize
                color: allReadHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllActions(2)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allReadHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
            LLOLabel {
                text: "\u00b7"
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
            }
            LLOLabel {
                text: qsTr("All → nothing")
                font.pixelSize: Theme.footnoteSize
                color: allNothingHover.hovered ? Theme.textPrimary : Theme.linkColor
                TapHandler {
                    onTapped: {
                        Verification.blockModel.setAllActions(0)
                        root.edited()
                    }
                }
                HoverHandler {
                    id: allNothingHover
                    cursorShape: Qt.PointingHandCursor
                }
            }
        }
```

(the numbers `1` and `2` are `BlockRemedyAction::Fix` and `::Read`; the enum travels to QML as the index of the segment.)

the counters under the table — the counters of both columns, side by side:

```qml
            LLOLabel {
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
                text: qsTr("Selected %1 of %2")
                      .arg(Verification.blockModel.enabledCount)
                      .arg(Verification.blockModel.totalCount)
            }
            LLOLabel {
                font.pixelSize: Theme.footnoteSize
                color: Theme.helpColor
                text: qsTr("Fix %1 · Read %2 · Nothing %3")
                      .arg(Verification.blockModel.fixCount)
                      .arg(Verification.blockModel.readCount)
                      .arg(Verification.blockModel.nothingCount)
            }
```

the table itself — the `ScrollView` of today holds a `ColumnLayout` with three group sections instead of three cards side by side:

```qml
    ColumnLayout {
        id: tableColumn
        width: typesScroll.availableWidth
        spacing: Theme.spacing

        Repeater {
            model: [
                { group: "content", source: Verification.blockModelContent },
                { group: "captions", source: Verification.blockModelCaptions },
                { group: "service", source: Verification.blockModelService }
            ]
            delegate: ColumnLayout {
                id: groupSection
                required property var modelData

                Layout.fillWidth: true
                spacing: Theme.spacingTiny

                LLOLabel {
                    Layout.fillWidth: true
                    text: BlockNames.groupTitle(groupSection.modelData.group)
                    font.pixelSize: Theme.bodySize
                    font.bold: true
                    color: Theme.textPrimary
                    elide: Text.ElideRight
                }

                Repeater {
                    model: groupSection.modelData.source
                    delegate: BlockTypeRow {}
                }
            }
        }
    }
```

(the `ScrollView`'s `contentHeight` follows `tableColumn.implicitHeight`; the group proxies stay — the three groups are the three sections of the table.)

- [ ] **Step 5: The dead group counter goes**

The cards became table sections, so the per-group counter lost its only reader: nothing in the QML reads `Verification.blockGroupCounts` any more. Delete it — the property and the getter declaration in `src/app/VerificationPromptStore.h`, and the definition in `src/app/VerificationPromptStore.cpp`. The design carries no group counters: the page shows the counters of the two columns instead.

- [ ] **Step 6: Run the test to verify it passes**

```bat
build\build-win.bat --target test_settings_window_qml
build\run-ctest.bat -R test_settings_window_qml --output-on-failure
```

Expected: PASS.

- [ ] **Step 7: Commit**

```bat
git add src/qml/Settings/VerificationBlocksTab.qml src/qml/Settings/VerificationSection.qml src/app/VerificationPromptStore.h src/app/VerificationPromptStore.cpp tests/test_settings_window_qml.cpp
git commit -m "feat: the settings page is a table of the check scope and the action"
```

---

### Task 7: The header has one button

The «Проверки и AI-коррекция» group keeps «Проверить» and «Исправить»; «Распознать (LLM)» leaves it. «Исправить» shows the size of the remedy work list and stops either leg.

**Files:**
- Modify: `src/qml/MainWindow/Header.qml`
- Modify: `src/app/BlockWorkList.h`, `src/app/BlockWorkList.cpp` (`RemedyWork::pending` — the blocks that wait for a remedy, whatever their action)
- Modify: `src/app/AvailabilityPresenter.h`, `src/app/AvailabilityPresenter.cpp` (`scopedPendingCount`)
- Modify: `src/app/AppController.h` (the property `scopedPendingCount`)
- Test: `tests/test_availability_presenter.cpp`

**Interfaces:**
- Consumes: `Controller.remedyScopeBlocks(mode)`, `Controller.scopedRemedyCount`, `Controller.scopeFixHasResults`, `Controller.scopeCheckHasResults`, `Controller.checkFixPhase`, `Controller.checkReadPhase` (Task 5).
- Produces: `Controller.scopedPendingCount` — the blocks of the scope that wait for a remedy, the types marked «Ничего» included. The badge counts the work (`scopedRemedyCount`); this one counts the waiting blocks, and the tooltip needs both to tell why the button is off.
- Produces: nothing outside the header — the block's own mini-toolbar keeps both actions (`Controller.fixSelectedBlock()`, `Controller.readSelectedBlock()`).

- [ ] **Step 1: The button**

In `src/qml/MainWindow/Header.qml`, the «Исправить» button:

```qml
                Item {
                    id: remedyButtonArea

                    implicitWidth: remedyButton.implicitWidth
                    implicitHeight: remedyButton.implicitHeight
                    Layout.minimumWidth: remedyButton.implicitWidth

                    HoverHandler {
                        id: remedyAreaHover
                    }

                    IconToolButton {
                        id: remedyButton

                        anchors.fill: parent
                        text: Controller.scopedRemedyCount > 0
                              ? qsTr("Fix") + " (" + Controller.scopedRemedyCount + ")"
                              : qsTr("Fix")
                        iconName: "wand-sparkles"
                        highlight: Controller.scopedRemedyCount > 0
                        stopMode: Controller.checkBusy && (Controller.checkFixPhase || Controller.checkReadPhase)
                        enabled: stopMode || (headerRoot.pipelineIdle && Controller.hasImage
                                 && Controller.fixModelAvailable
                                 && (Controller.scopedRemedyCount > 0 || Controller.scopeFixHasResults))
                        ToolTip.visible: hovered || remedyAreaHover.hovered
                        ToolTip.text: {
                            if (stopMode)
                                return qsTr("Stop the remedy")
                            if (Controller.scopedRemedyCount === 0 && Controller.scopeFixHasResults)
                                return qsTr("Redo the remedy on the selected pages")
                            if (Controller.scopedRemedyCount === 0 && Controller.scopedPendingCount > 0)
                                return qsTr("These types are set to «Nothing»")
                            if (Controller.scopedRemedyCount === 0 && !Controller.scopeCheckHasResults)
                                return qsTr("Check the pages first")
                            if (Controller.scopedRemedyCount === 0)
                                return qsTr("Nothing in the scope waits for a remedy")
                            return qsTr("Fix and read the blocks that wait for a remedy, as the settings say")
                        }
                        onClicked: {
                            if (stopMode) {
                                Controller.stopCheck()
                                return
                            }
                            if (!Controller.scopeFixHasResults) {
                                Controller.remedyScopeBlocks(Controller.RerunMode.SkipDone)
                                return
                            }
                            fixRerunDialog.requestFix()
                        }
                    }
                }
```

(the wrapper carries the hover, because a disabled control gets no hover events — the pattern of the «Авто-проход» button.)

- [ ] **Step 2: The button that leaves, and the rerun dialog that must follow**

Delete the «Распознать (LLM)» `IconToolButton` of the same group, and the `readRerunDialog` it used (the declaration and the `RerunConfirmDialog` instance that served it). The block's own «Распознать (LLM)» in `src/qml/MainWindow/BlockMiniToolbar.qml` stays as it is.

The fix rerun dialog survives — it now asks about the remedy — but its handlers call the method Task 5 deleted. `src/qml/MainWindow/Header.qml:569-570` must become:

```qml
        onRedoRequested: Controller.remedyScopeBlocks(Controller.RerunMode.RedoAll)
        onContinueRequested: Controller.remedyScopeBlocks(Controller.RerunMode.SkipDone)
```

and the dialog's own prompt text (the `RerunConfirmDialog` instance that serves the fix) must speak about the remedy, not about the fix alone — the title and the prompt of `requestFix()` today talk about "the fix" and about "the corrections", while the run now also reads. The new wording keeps the shape: the title «Исправить?», the prompt asks whether to redo the remedy (it erases the corrections and repeats the work over the recognized text) or to treat only the blocks that still wait for a remedy.

The wording must not keep the words of the old fix: the blocks the read leg answered are not "fixed" but "remedied" («Some of the blocks on every page are already remedied…»).

- [ ] **Step 3: The count of the blocks that wait**

The tooltip must tell *why* the button is off, and there are three reasons (the design, §10): the scope was never checked, everything is answered already, and every pending block belongs to a type that is not touched. The third needs a number the badge does not have: the badge counts the work (`scopedRemedyCount` — the blocks of the types marked «Исправить» and «Перечитать»), while the tooltip needs the blocks that wait whatever their action.

In `src/app/BlockWorkList.h`, `RemedyWork` gains a counter:

```cpp
    struct RemedyWork {
        QList<Task> fix;
        QList<Task> read;
        // The blocks that wait for a remedy, the types marked «Ничего»
        // included: the badge counts the work, this counts the waiting.
        int pending = 0;
        int size() const { return fix.size() + read.size(); }
    };
```

and `remedyBlocks()` increments it for every block that waits — the blocks the switch drops for «Ничего» count too.

In `src/app/AvailabilityPresenter.h` and `.cpp`: `int scopedPendingCount() const` — `m_deps.workList.remedyBlocks(scopePages()).pending` — and in `src/app/AppController.h` the property `Q_PROPERTY(int scopedPendingCount READ scopedPendingCount NOTIFY availabilityChanged)` with its getter. The presenter refreshes it with the other flags, so the tooltip follows the settings.

In `tests/test_availability_presenter.cpp`: a test that the pending count counts the «Ничего» blocks while `scopedRemedyCount` does not.

- [ ] **Step 4: Build and lint**

```bat
build\build-win.bat
"C:\Qt\6.10.3\msvc2022_64\bin\qmllint.exe" src/qml/MainWindow/Header.qml
```

Expected: the build succeeds and qmllint is silent. If `qmllint` is not on PATH, use the full path above.

- [ ] **Step 5: Run the suites**

```bat
build\run-ctest.bat -R "test_settings_window_qml|test_panel_menus_qml|test_icon_tool_button_qml|test_availability_presenter" --output-on-failure
```

Expected: PASS.

- [ ] **Step 6: Commit**

```bat
git add src/qml/MainWindow/Header.qml src/app/BlockWorkList.h src/app/BlockWorkList.cpp src/app/AvailabilityPresenter.h src/app/AvailabilityPresenter.cpp src/app/AppController.h tests/test_availability_presenter.cpp
git commit -m "feat: the header has one remedy button and it follows the settings"
```

---

### Task 8: The automatic pipeline follows the same rules

The auto pipeline's fix stage runs the remedy: the types marked «Исправить» are corrected, the types marked «Перечитать» are written from the image, the types marked «Ничего» are skipped. The deciding check that follows judges the result — it is what gives a read block its verdict again (ADR 164).

**Files:**
- Modify: `src/app/AutoPipelineStages.h`, `src/app/AutoPipelineStages.cpp`

**Interfaces:**
- Consumes: `RemedyQueue::runRemedy()` and `RemedyQueue::remedyFinished()` (Task 4), `BlockWorkList::remedyBlocks()` (Task 2).
- Produces: `AutoFixStage` collects the remedy work (both legs) and starts the run; it listens to `remedyFinished` instead of `BlockQueue::finished`.

- [ ] **Step 1: The stage**

In `src/app/AutoPipelineStages.h`:

```cpp
// The remedy stage: the blocks that wait for a remedy, split by the action
// of their type (ADR 346).
class AutoFixStage : public AutoPipelineStage
{
    Q_OBJECT

public:
    AutoFixStage(RemedyQueue &queue, BlockWorkList &workList, AutoVerificationStage::ModelAvailable modelAvailable, QObject *parent = nullptr);

    QString skipReason(const AutoPipelineStage::Scope &pages) const override;
    void start(const AutoPipelineStage::Scope &pages) override;
    void stop() override;
    int progressDone() const override;
    int progressTotal() const override;

private:
    RemedyQueue &m_queue;
    BlockWorkList &m_workList;
    AutoVerificationStage::ModelAvailable m_modelAvailable;
    bool m_running = false;
    // The work list collected in skipReason; the run stage asks the reason
    // and starts back to back, so the collection happens once (docs/11 §10).
    mutable BlockWorkList::RemedyWork m_cachedWork;
    mutable bool m_workCached = false;
    // The work list of skipReason, or a fresh collection when the stage was
    // started without its reason being asked first.
    BlockWorkList::RemedyWork collectedWork(const AutoPipelineStage::Scope &pages);
};
```

In `src/app/AutoPipelineStages.cpp`:

```cpp
AutoFixStage::AutoFixStage(RemedyQueue &queue, BlockWorkList &workList, AutoVerificationStage::ModelAvailable modelAvailable, QObject *parent)
    : AutoPipelineStage(QStringLiteral("Fix"), parent), m_queue(queue), m_workList(workList), m_modelAvailable(std::move(modelAvailable))
{
    // The remedy is two legs; the stage waits for the whole of it (ADR 346).
    connect(&m_queue, &RemedyQueue::remedyFinished, this, [this]() {
        if (!m_running)
            return;
        m_running = false;
        emit finished();
    });
}

QString AutoFixStage::skipReason(const AutoPipelineStage::Scope &pages) const
{
    if (m_modelAvailable && !m_modelAvailable())
        return stageText(QStringLiteral("No model for this task"));
    m_cachedWork = m_workList.remedyBlocks(pages);
    m_workCached = true;
    if (m_cachedWork.isEmpty())
        return stageText(QStringLiteral("Nothing to fix"));
    return QString();
}

BlockWorkList::RemedyWork AutoFixStage::collectedWork(const AutoPipelineStage::Scope &pages)
{
    if (m_workCached) {
        m_workCached = false;
        return m_cachedWork;
    }
    return m_workList.remedyBlocks(pages);
}

void AutoFixStage::start(const AutoPipelineStage::Scope &pages)
{
    m_running = true;
    const BlockWorkList::RemedyWork work = collectedWork(pages);
    if (!m_queue.runRemedy(work)) {
        m_running = false;
        emit failed(stageMessage(QStringLiteral("The remedy did not start: the queue refused the work")));
    }
}
```

`stop()` stays as it is: it stops the queue, and the queue drops the leg that had not started (Task 4).

Two details of the stage that the plan does not leave open — decide them, do not leave them half-done:

- **the staleness guard.** The handler of today ignores the signal while the queue is running (`if (m_queue.active()) return;` — the signal belongs to the queue, not to this stage: the stage before this one ends its run while this one has already started its own). Keep an equivalent guard for `remedyFinished`, or say in the report why it is no longer needed.
- **the progress of the stage must span both legs.** The queue's `progressDone()` / `progressTotal()` belong to the run in flight, and the remedy is two runs — the bar of the pipeline must not restart at the leg boundary. The stage knows both lists (the work it collected); the honest total is the size of both legs, and the done is the finished leg plus the progress of the one in flight. If the queue is the better place for it (it owns the plan of the legs, ADR 344), put it there and say so in the report.

- [ ] **Step 2: Build and run the pipeline suite**

```bat
build\build-win.bat --target gladocr_app
build\run-ctest.bat -R test_auto_pipeline --output-on-failure
```

Expected: PASS — the pipeline's own contract is unchanged.

- [ ] **Step 3: Commit**

```bat
git add src/app/AutoPipelineStages.h src/app/AutoPipelineStages.cpp
git commit -m "feat: the automatic pipeline follows the action of the type"
```

---

### Task 9: The scope read leaves no dead code

The scope read is gone from the header: the toolbar no longer offers «Распознать (LLM)», and the remedy's read leg takes the blocks of the types marked «Перечитать» out of the same work list as the fixer. The machinery of the old scope read — the work list that fed it and the predicate that collected it — now has no production caller: only its own tests keep it alive.

**Files:**
- Modify: `src/app/BlockWorkList.h`, `src/app/BlockWorkList.cpp` (`readBlocks()`, `hasReadResults()`, and `pageCheckStarted()` — the last one died with `readBlocks()`, its only caller)
- Modify: `src/app/DocumentModel.h`, `src/app/DocumentModel.cpp` (`PageStatus::readableBoxes()`)
- Modify: the test files that cover them (`tests/test_verification_queue.cpp`, `tests/test_app_import.cpp`, `tests/test_page_status.cpp` — whichever of them actually call them)

**Interfaces:**
- Consumes: nothing.
- Produces: nothing — this task removes code. The remedy's read leg (`BlockWorkList::remedyBlocks`, ADR 343) stays and is not touched.

- [ ] **Step 1: Confirm each candidate has no production caller**

```bat
cd C:\Users\gladskih\Documents\GitHub\GladOCR
git grep -n "readBlocks\|hasReadResults\|readableBoxes\|pageCheckStarted" -- src tests
```

Expected: every hit is either the definition itself or a call from a test. If a hit in `src/` is a real production caller (not the definition), **stop** and report NEEDS_CONTEXT with the file:line — do not remove a function that is still used.

- [ ] **Step 2: Remove the dead code**

Delete `BlockWorkList::readBlocks()` and `BlockWorkList::hasReadResults()` (the declarations in the header and the definitions in the .cpp), and `PageStatus::readableBoxes()` if step 1 confirmed it has no production caller. `BlockWorkList::pageCheckStarted()` goes with them: its only caller was `readBlocks()`, so after the removal it has no caller at all — it belongs to the same dead machinery, and the ADR 322 that names it is corrected in Task 10. Remove the tests that only covered them — the slots of `tests/test_verification_queue.cpp` that describe the read work list of an unchecked page ("the read takes every text box of an unchecked page" and its neighbours) — and adjust the slots in `tests/test_app_import.cpp` that called them. Keep every test that exercises the *remedy's* read leg: those go through `remedyScopeBlocks()` and the settings, not through the removed work list.

- [ ] **Step 3: Let the compiler point at what you missed**

```bat
build\build-win.bat
```

Expected: the build succeeds. The compiler is the test here: a remaining caller of a removed function fails the build and names itself. If the build fails on a call you did not expect, look at the call — it may be a real dependency the plan did not know about; report it instead of forcing it.

- [ ] **Step 4: Run the suites**

```bat
build\run-ctest.bat -R "test_verification_queue|test_verification_prompts|test_app_import|test_page_status|test_availability_presenter"
```

Expected: PASS. The eight failures of the machine's baseline (the editor/preview/export crashes, the two DjVu timing assertions and the three QML layout/icon suites) are pre-existing and stay as they are.

- [ ] **Step 5: Clean the leftover artifact**

```bat
rm -- "C:\Users\gladskih\Documents\GitHub\GladOCR\build\task5-deps.txt"
```

Expected: the file is gone (it is a dependency dump in the ignored build directory; if the launcher refuses it, leave it and say so in the report).

- [ ] **Step 6: Commit**

```bat
git add src/app/BlockWorkList.h src/app/BlockWorkList.cpp src/app/DocumentModel.h src/app/DocumentModel.cpp tests/
git commit -m "refactor: the scope read leaves no dead code"
```

---

### Task 10: The documents and the Russian words

**Files:**
- Modify: `docs/07-glossary.md`, `docs/07-glossary.ru.md` (ADR 343–346)
- Modify: `docs/09-tasks-and-verification.md`, `docs/09-tasks-and-verification.ru.md` (§5, §9, §10)
- Modify: `docs/11-auto-pipeline.md`, `docs/11-auto-pipeline.ru.md` (the remedy stage)
- Modify: `docs/04-components.md`, `docs/04-components.ru.md` (the «Проверка» section; the reasoning levels are corrected there)
- Modify: `resources/i18n/gladocr_ru.ts`

- [ ] **Step 1: The ADR log**

In `docs/07-glossary.md` (and the Russian mirror), four new entries after ADR 342:

```markdown
- **343.** The verification settings carry two axes: the scope of the check
  (the checkbox) and the action of the remedy (nothing / fix / read). The
  page is one table: the type, the check scope, the action. The action is
  stored beside the check scope in `verifyPrompts.json`; its built-in default
  is «Исправить», the behaviour of the day before. The remedy obeys the
  action alone: a type that is off the check is still remedied if its action
  says so. The head of the table carries the title, the bulk actions of the
  check column and «Сбросить», the second row the bulk actions of the action
  column, and both counters stand under the table — the head must fit the
  window in the shipped language. The page-level «Сбросить» returns the live
  model to the built-in defaults and does not re-arm the session snapshot, so a
  Cancel undoes it; the window-level «Сбросить все настройки» re-arms the
  snapshot and survives a Cancel.
- **344.** The «Исправить» button of the header does the action of the type:
  the types marked «Исправить» are corrected, the types marked «Перечитать»
  are written from the image, the types marked «Ничего» are left alone. Its
  work list is the blocks the decision rejected, split into the two legs.
  «Распознать (LLM)» leaves the header; the block's own buttons stay — they
  are the manual choice. A page that was never checked has no rejected
  blocks, so the button is inactive.
- **345.** The number on the button is the size of the remedy work list: the
  requests the run makes. A redo widens the blocks, not the rules: a type
  marked «Ничего» is not touched by the redo either.
- **346.** The automatic pipeline follows the same rules: the remedy stage
  runs the fix leg and the read leg, and the deciding check that follows
  judges the result.
```

ADR 322 names `BlockWorkList::pageCheckStarted` as the predicate of the checked rule; Task 9 removed that function with the rest of the scope read, so the sentence must be corrected — the rule it describes now lives in the remedy's work list (the blocks the decision rejected).

ADR 281 describes the verification settings window of the day: the types of blocks were cards with the C++-counted counters (`VerificationPromptStore::blockGroupCounts` — Task 6 removed that property) and the reasoning steps are written as 0/512/1024/1536, while the code says 0/128/256/512 (`src/qml/Settings/VerificationBlocksTab.qml:22`). Correct it in the English text and in the Russian mirror: the types of blocks are one table now, the counters are the two columns under it, and the steps are 0/128/256/512.

- [ ] **Step 2: The task document**

In `docs/09-tasks-and-verification.md`:

- §5 — the read is now the second leg of the remedy, not a scope action of its own: it takes the blocks of the types marked «Перечитать» out of the remedy's work list. The paragraph «Which blocks the read takes» (ADR 311/322) described the scope read that the header no longer offers — rewrite it to the new rule, and drop the rule about an unchecked page (Task 9 removed that code).
- §9 — the header: «Проверки и AI-коррекция» is now «Проверить» and «Исправить (N+M)»; the read left the header, the block's own buttons stay.
- §10 — the settings: the table of the two axes, the file `verifyPrompts.json` and its fields (`enabled`, `action`). The name column shows the display name of the type; the internal type name (`key_value`, `formula`) is no longer in the UI — the old row's tooltip is gone with the card.

The Russian mirror gets the same three edits.

- [ ] **Step 3: The pipeline document**

In `docs/11-auto-pipeline.md` (and the mirror): the fix stage is the remedy stage — it runs both legs and follows the action of the type.

- [ ] **Step 4: The components document**

In `docs/04-components.md` §4.x (the «Проверка» section, and the mirror): the section is a table of the check scope and the action. The reasoning levels there are corrected: the code says `0/128/256/512` (`src/qml/Settings/VerificationBlocksTab.qml:22`), the document says `0/512/1024/1536` — the document is wrong.

- [ ] **Step 5: The Russian words**

```bat
cmake --build build/win-msvc2022 --target update_translations
```

Expected: `resources/i18n/gladocr_ru.ts` is rewritten — the new strings appear with an empty translation, the removed ones are gone.

Translate the new words by hand (the shipped app must not fall back to English):

| Source | Russian |
| --- | --- |
| «Nothing» | «Ничего» |
| «Fix» | «Исправить» |
| «Read» | «Перечитать» |
| «All → fix» | «Все → исправить» |
| «All → read» | «Все → перечитать» |
| «All → nothing» | «Все → ничего» |
| «Reset» | «Сбросить» |
| «Fix %1 · Read %2 · Nothing %3» | «Исправить %1 · Перечитать %2 · Ничего %3» |
| «Stop the remedy» | «Остановить лечение» |
| «Redo the remedy on the selected pages» | «Переделать лечение на выбранных страницах» |
| «These types are set to «Nothing»» | «Для этих типов задано «Ничего»» |
| «Check the pages first» | «Сначала проверьте страницы» |
| «Nothing in the scope waits for a remedy» | «В области ничто не ждёт лечения» |
| «Fix and read the blocks that wait for a remedy, as the settings say» | «Исправить и перечитать блоки, ожидающие лечения, — как сказано в настройках» |
| «Nothing to fix: the blocks in scope do not wait for a remedy» | «Нечего исправлять: блоки в области не ожидают лечения» |
| «The remedy did not start: the queue refused the work» | «Лечение не началось: очередь отклонила работу» |
| «The remedy did not finish: a leg did not run to the end» | «Лечение не завершилось: одна из ног не дошла до конца» |
| the two prompts of the rerun dialog (the wording is in `src/qml/MainWindow/Header.qml` — copy it there, exactly) | see below |

The two prompts of the rerun dialog:

| Source | Russian |
| --- | --- |
| «Some of the blocks on every page are already remedied. Redo the remedy (it erases the corrections and repeats the work over the recognized text) or take only the blocks that still wait for a remedy?» | «Некоторые блоки на каждой странице уже вылечены. Переделать лечение (оно стирает исправления и повторяет работу над распознанным текстом) или взять только те блоки, которые ещё ждут лечения?» |
| «Some of the blocks on the selected pages are already remedied. Redo the remedy (it erases the corrections and repeats the work over the recognized text) or take only the blocks that still wait for a remedy?» | «Некоторые блоки на выбранных страницах уже вылечены. Переделать лечение (оно стирает исправления и повторяет работу над распознанным текстом) или взять только те блоки, которые ещё ждут лечения?» |

The strings of the removed button stay in the catalog only where they are still used: the block's mini-toolbar keeps «Recognize (LLM)», the four other strings of the removed header button («Recognize the text with a large AI model», «Stop the exact recognition», «Recognize exactly?» and the two read prompts) are used nowhere and `update_translations` drops them — do not look for them in the catalog afterwards.

- [ ] **Step 6: Commit**

```bat
git add docs/07-glossary.md docs/07-glossary.ru.md docs/09-tasks-and-verification.md docs/09-tasks-and-verification.ru.md docs/11-auto-pipeline.md docs/11-auto-pipeline.ru.md docs/04-components.md docs/04-components.ru.md resources/i18n/gladocr_ru.ts
git commit -m "docs: the remedy takes its action per block type"
```

---

### Task 11: The whole verification

**Files:** none — the tree as it is.

- [ ] **Step 1: Build and run every test**

```bat
build\build-win.bat
build\run-ctest.bat
```

Expected: every test passes — 84 targets plus the new `test_remedy_legs`.

- [ ] **Step 2: Format and lint**

```bat
clang-format -i src/core/BlockRemedyAction.h src/app/VerificationPromptStore.h src/app/VerificationPromptStore.cpp src/app/BlockWorkList.h src/app/BlockWorkList.cpp src/app/RemedyLegs.h src/app/RemedyLegs.cpp src/app/RemedyQueue.h src/app/RemedyQueue.cpp src/app/BlockQueue.h src/app/BlockQueue.cpp src/app/AppController.h src/app/AppController.cpp src/app/AvailabilityPresenter.h src/app/AvailabilityPresenter.cpp src/app/AutoPipelineStages.h src/app/AutoPipelineStages.cpp tests/test_verification_prompts.cpp tests/test_verification_queue.cpp tests/test_remedy_legs.cpp tests/test_availability_presenter.cpp tests/test_settings_window_qml.cpp
"C:\Qt\6.10.3\msvc2022_64\bin\qmllint.exe" src/qml/Settings/VerificationBlocksTab.qml src/qml/Settings/VerificationSection.qml src/qml/MainWindow/Header.qml
```

Expected: no complaint. `clang-format` is **not installed** on this machine — neither on PATH nor under `C:\Qt\Tools\LLVM\bin` — and it must not be installed without the user's permission. The format gate runs on CI with the same command, so keep the style of the surrounding code by hand (the project's `.clang-format` sits at the repo root: four-space indent, 120-column limit, the brace on its own line).

- [ ] **Step 3: The build after the formatting**

```bat
build\build-win.bat
build\run-ctest.bat
```

Expected: PASS — the formatting changed nothing that broke.

- [ ] **Step 4: A last look at the diff**

```bat
git diff HEAD~9 --stat
```

Expected: the files of the file map, and nothing else.

- [ ] **Step 5: Commit the formatting**

```bat
git add -A
git commit -m "style: the formatter's word on the remedy"
```
