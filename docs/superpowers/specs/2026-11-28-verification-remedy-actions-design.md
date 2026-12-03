# Verification and remedy: one action per block type

> A design note of 28 November 2026. It covers the «Проверка» page of the
> settings window (`Settings/VerificationBlocksTab.qml`), the store behind it
> (`app/VerificationPromptStore.*`), the «Исправить» action of the header
> (`MainWindow/Header.qml`) and the automatic pipeline. The durable record is
> in the ADR log (`docs/07-glossary.md`, ADR 343–346). Russian mirror:
> `2026-11-28-verification-remedy-actions-design.ru.md`.

## The problem

The models do not behave alike on alike blocks. The fix protocol works well on
text and tables and works badly on formulas: it re-spells a formula instead of
reading it. Today the remedy is a global choice — two buttons in the header,
one protocol each — so the operator cannot say «read the formulas, fix the
text». Both protocols run the same model (`tasks/fix`) and differ only in the
request; the choice of protocol is per run, not per block type.

The settings page has one axis only: «Типы блоков для проверки» — the scope of
the **decision** pass. Nothing there says what should happen to a block the
decision rejected.

## What is decided

### 1. Two axes, one table

The page carries two independent decisions per block type:

- **Проверять** — a checkbox, unchanged. It is the scope of the decision pass
  and keeps its meaning and its storage (`verifyPrompts.json`, the `enabled`
  field).
- **Действие** — the new three-way choice: **Ничего / Исправить /
  Перечитать**. It says what the remedy does with the blocks of this type that
  the decision rejected.

They are independent on purpose: «Ничего» means *check, but do not touch
automatically* — the block stays red and waits for the operator, who still has
the block's own «Исправить» / «Распознать (LLM)» buttons. Unchecking a type
means *do not check at all*. The two were never the same thing, and the page
now says both.

The remedy obeys the second axis only. A type that is unchecked but whose old
blocks are still red is still remedied if its action says so: «Проверять» is
about the check, «Действие» is about the remedy. The count on the button
shows those blocks.

The page is one table (not three cards): a row per type, the group titles
(«Основное содержимое», «Подписи и сноски», «Служебные») as subheaders
between the rows.

    Тип блока                    Проверять    Действие
    ── Основное содержимое ────────────────────────────────────────────
    Текст                        [✓]         [ Ничего │ Исправить │ Перечитать ]
    Заголовки                    [✓]         [ Ничего │ Исправить │ Перечитать ]
    Таблицы                      [✓]         [ Ничего │ Исправить │ Перечитать ]
    Формулы                      [✓]         [ Ничего │ Исправить │ Перечитать ]
    ...
    ── Служебные ───────────────────────────────────────────────────────
    Верхние колонтитулы          [ ]         [ Ничего │ Исправить │ Перечитать ]

The row is a table row, not the three-column card layout of today: the
segmented control with three words needs about 280 px, and the card column of
the settings window is about 250 px wide. The window's minimum width (1000 px)
leaves about 780 px for the page — enough for the name column, the checkbox
and the control.

Above the table:

- **«Выбрать все» / «Снять выбор»** — the check column, as today.
- **«Все → исправить» / «Все → перечитать» / «Все → ничего»** — the action
  column, in one click for the whole table.
- **«Сбросить»** — the built-in defaults.

Under the table:

- the counter of the check column: «Выбрано 14 из 18»;
- the counter of the action column: «Исправить 12 · Перечитать 2 · Ничего 4».

### 2. The three actions

| Action | What the remedy does with a rejected block of this type |
| --- | --- |
| Ничего | nothing — the block keeps its red status and waits for the operator |
| Исправить | the fix protocol (`full_block`): the model corrects the candidate |
| Перечитать | the read protocol (`read_block`): the model writes the block from the image alone |

«Перечитать» is **not** a fresh transcription of the type: the remedy works on
the blocks the decision rejected — the very set the fixer takes
(ADR 311/322). A formula the decision confirmed is not re-read. The point of
the choice is the *remedy*, not the recognition.

### 3. The store

`VerificationBlock` (`src/app/VerificationPromptStore.h:17`) grows an action
field:

```cpp
enum class BlockRemedyAction { Nothing, Fix, Read };

struct VerificationBlock {
    QString type;
    QString name;
    QString group;
    bool enabled = true;                              // the check scope
    BlockRemedyAction action = BlockRemedyAction::Fix; // the remedy
};
```

The built-in default of every type is **Исправить** — the behaviour of today.
The service types stay unchecked, as today. A user file that predates the
action (no `action` field) means «Исправить» for every type, so nothing
changes for an existing installation; the schema version stays `1` and a
missing field is read as the built-in default.

`verifyPrompts.json` writes only the entries that differ from the built-in
defaults, as today:

```json
{ "schemaVersion": 1, "blocks": [ { "type": "formula", "action": "read" } ] }
```

`VerificationBlocksModel` grows an `action` role (`"action"`, an int) and the
invokables `setAction(row, action)`, `setAllActions(action)`,
`actionAt(row)`. The role is named `action`, not `enabled` — the check role
keeps its name `checkEnabled` because a required `enabled` would shadow
`Item::enabled` and switch the row off exactly when its type is unchecked.

`VerificationPromptStore` grows `actionFor(type)` (with the same canonical
mapping of the math labels as `isTypeEnabled` — `equation` and
`equation_block` are the `formula` item) and `actionCounts()`.

### 4. The «Исправить» button

The header loses «Распознать (LLM)» and keeps «Исправить», which now does
what the settings say:

    the rejected blocks of the scope
        ├─ type's action = Исправить  → the fix protocol
        ├─ type's action = Перечитать → the read protocol
        └─ type's action = Ничего     → not touched

The button's work list is the set `BoxTransitions::needsFix` gives today: the
blocks whose effective status is `Mismatch` or `Review` and whose remedy has
not answered yet. The partition by the type's action happens inside that list.

The two protocols run one after the other over disjoint sets — the fix first,
the read second. Both use the same model (`tasks/fix`), so the managed server
does not reload between them.

The run does not judge what it read. A read replaces the text of the block and
erases its verdict (ADR 164), so a block that was red before the run is grey
after it, and the page says «Распознано» again. The operator presses
«Проверить» once more; the run never judges on its own, exactly as the manual
path never judges today (ADR 178). The automatic pipeline is the exception —
it has the deciding check as its last stage (§8).

### 5. The count on the button

The badge reads «Исправить (N+M)»: the number of requests the run makes —
the rejected blocks whose type's action is either Исправить or Перечитать.
It is the size of the remedy work list, not the sum of two separate counters.

Today the badge is `scopedPendingFixCount` — `PageStatus::pendingFixCount`,
which counts every block that waits for a remedy, of every type. The new
count is the same list minus the blocks whose type's action is «Ничего»; it
lives beside it in `AvailabilityPresenter` as `scopedRemedyCount`.

### 6. Without a check there is nothing to do

A page that has never been checked has no rejected blocks, so the button has
no work. The button is inactive then, and its tooltip says what is missing:
«Сначала проверьте страницы». The count is 0 in that case too.

### 7. The block's own buttons stay

The mini-toolbar of the selected block keeps both «Исправить» and
«Распознать (LLM)»: they are the manual choice, they act on one block, and
they ignore the settings. The operator can always override the rule for a
block they look at.

### 8. The automatic pipeline follows the same rules

The auto pipeline's fix stage (`AutoFixStage`) goes through the same partition:
the types marked «Исправить» are fixed, the types marked «Перечитать» are
read, the types marked «Ничего» are skipped. The deciding check that follows
the remedy (the pipeline's last stage) judges the result — it is what gives a
read block its verdict again, since a read erases the verdict of the block it
replaces (ADR 164).

### 9. The rerun question

A scope that already carries a remedy result is asked once, before the run:
«Отмена» / «Переделать всё» / «Только где не сделано» (ADR 291). The
question now covers both protocols of the run.

- **«Только где не сделано»** — the blocks whose remedy has not answered yet,
  of every type. A block answered by the other protocol counts as answered:
  the answer stands, whatever the rule says now.
- **«Переделать всё»** — the same list widened with the blocks the remedy has
  already answered, as `refixableBlocks` widens the fix today.

The redo widens the *blocks*, not the *rules*: a type marked «Ничего» is not
touched by the redo either. The operator asked for that type to be left alone,
and «Переделать всё» is about the blocks, not about the rule.

### 10. The header

    «Проверки и AI-коррекция»:  [Проверить]  [Исправить (N+M)]

«Распознать (LLM)» leaves the header, together with its count
(`scopedReadBlockCount`) and its rerun dialog. The read stays reachable from
the block's mini-toolbar and from the auto pipeline.

## The calls the builder makes

The questions the design left open, settled here:

- **The two legs are chained by the controller.** `AppController` keeps a
  «the remedy is running» flag across both calls: the read leg starts from the
  fix leg's finished handler while the flag still stands, so `actionsIdle` does
  not flicker and a click in the gap cannot start a run that would refuse the
  second leg. The «Исправить» button is the stop control of both phases
  (`checkFixPhase` and `checkReadPhase`, ADR 171).
- **The button is alive when there is work or a result to redo.** The enable
  expression is `scopedRemedyCount > 0 || scopeRemedyHasResults`. The tooltip
  names the reason: «Сначала проверьте страницы» (the scope was never
  checked), «Переделать лечение на выбранных страницах» (everything is
  answered already), «Для этих типов задано «Ничего»» (every pending block
  belongs to a type that is not touched).
- **The page-level «Сбросить» resets the two axes of the block types** — the
  built-in defaults: the check scope as it ships and «Исправить» for every
  type. The window's own «Сбросить всё» keeps its meaning and stays as it is.
- **A missing field in the user file is that type's built-in default.** The
  loader today reads a missing `enabled` as `true`
  (`src/app/VerificationPromptStore.cpp:310`); that would switch the four
  service types on the first time the file is written. The loader takes the
  built-in list at hand, and the writer diffs per field: `enabled` is written
  only when it differs from the default, `action` only when it differs.
- **The action reaches the button without a restart.** `setAction` and
  `setAllActions` emit the model's change signal, so the availability
  presenter refreshes the count.
- **The table works over the whole model.** The group proxies
  (`blockModelContent` / `Captions` / `Service`) exist for the three-card
  layout; the table groups the rows itself. The proxies may stay in the
  singleton — they are its public API — but the page does not need them.
- **The row is no longer a toggle.** The row's tap handler no longer flips the
  checkbox: the segmented control in the row consumes its own clicks, and the
  checkbox keeps its own.
- **The snapshot of the session carries the action.** `VerificationSection`
  captures the action next to the check, so Cancel restores both axes.

## The data behind it

- `VerificationPromptStore` — the action per type and the counts
  (`src/app/VerificationPromptStore.{h,cpp}`).
- `VerificationBlocksModel` — the `action` role and the setters.
- `BlockWorkList` — the work list of the remedy, partitioned by the action
  (`src/app/BlockWorkList.{h,cpp}`). `fixableBlocks` and `refixableBlocks`
  stay for the fix; the partition is added. (Amended: the old fix path left
  the header with the remedy, so both collectors went with it — the remedy's
  own work list replaced them.)
- `RemedyQueue` — the run of one protocol; the two runs of the remedy are two
  calls of it (`src/app/RemedyQueue.{h,cpp}`).
- `AppController` — the remedy entry point: one action that takes the scope
  and the rerun mode, splits the list and runs both protocols
  (`src/app/AppController.{h,cpp}`).
- `AvailabilityPresenter` — `scopedRemedyCount` (N+M) and the availability of
  the fix model (`src/app/AvailabilityPresenter.{h,cpp}`).
- The protocols themselves do not change: `full_block` and `read_block` stay
  what they are (`src/models/FixModel.cpp`, `docs/09-tasks-and-verification.md`
  §4–§5).

## What is checked

- `tests/test_verification_prompts.cpp` — the action role, the built-in
  defaults, the save/load round trip with an action, a user file without an
  action, the bulk setter, the counts.
- `tests/test_verification_queue.cpp` — the partition of the work list: a
  rejected block of a «Исправить» type goes into the fix list, of a
  «Перечитать» type into the read list, of a «Ничего» type into neither; the
  user-owned blocks never enter; a block without a verdict never enters.
- `tests/test_settings_window_qml.cpp` — the table: the row renders the
  control, the action survives a save, Cancel restores it (the session
  snapshot carries the action next to the check), Reset restores the defaults.
- `tests/test_panel_menus_qml.cpp` — the header has no «Распознать (LLM)»
  button; «Исправить» shows the combined count; the mini-toolbar keeps both
  block actions.
- `tests/test_auto_pipeline.cpp` — the auto stage partitions by the action and
  skips the types marked «Ничего».
- `tests/test_fix_protocol.cpp` — unchanged: the protocols do not move.
- The Russian catalog (`resources/i18n/gladocr_ru.ts`) grows the strings of the
  new controls.

## The documents that follow

- `docs/07-glossary.md` (+ `.ru.md`) — ADR 343–346.
- `docs/09-tasks-and-verification.md` (+ `.ru.md`) — §5 (the read and the new
  rule of the remedy), §9 (the header without «Распознать (LLM)»), §10 (the
  settings page and its keys).
- `docs/11-auto-pipeline.md` (+ `.ru.md`) — the remedy stage that follows the
  settings.
- `docs/04-components.md` (+ `.ru.md`) — the description of the «Проверка»
  section; the reasoning levels are corrected there (the code says
  `0/128/256/512`, the document says `0/512/1024/1536` — the document is
  wrong).

## The decisions in the ADR log

- **ADR 343** — two axes on one page: the scope of the check and the action
  of the remedy, the three actions, the table.
- **ADR 344** — the «Исправить» button does the per-type action; its work
  list is the rejected blocks, partitioned; «Распознать (LLM)» leaves the
  header; the block's own buttons stay.
- **ADR 345** — the count on the button is the size of the remedy work list.
- **ADR 346** — the automatic pipeline follows the same rules.

## Not in this change

- **A model per action.** The fix and the read use the same model
  (`tasks/fix`); the choice of the action chooses the protocol, not the model.
  Two models for the two roles is a separate question.
- **A fresh transcription of a type.** «Перечитать» works on the rejected
  blocks, like the fixer does.
- **The decision pass.** The thresholds, the prompts and the scope of the
  check stay as they are.
- **The taxonomy.** The list of the types is duplicated — 18 rows in
  `VerificationPromptStore::builtInBlocks()` and 20 entries in
  `src/qml/BlockNames.qml:9` — and the duplication has already drifted. This
  change touches both lists and may close the gap; it does not require it.
- **The project file.** The action is a setting of the installation, not data
  of a document; the schema of `.gladocr` does not change.
