@page adr_deferred_display_presentation Deferred display presentation

**Status:** accepted.

## Context

Every widget render and layout move called `Display::update`, which wrote changed cells to the terminal immediately.
Building a composite dialog therefore exposed intermediate states as flicker. The temporary `Display::Batch` API fixed
the immediate symptom but added application-visible nesting, lifecycle, and async/thread edge cases. Other UI toolkits
do not expose a batching API: they compose into an off-screen buffer and present one frame at the end of an event or
paint turn.

`Display` is already the single terminal-output boundary and already maintains a logical screen. The event loop already
has clear turn boundaries in `Terminal::runEvent()` and each posted work item in `Ui::run()`.

## Decision

`Display` is double-buffered: `update()` modifies only the logical screen (`text_`), and `caret()` only records the
requested caret. `Display::flush()` writes the difference between the last presented screen (`presented_`) and the
logical screen once, with the cursor hidden while painting and the caret restored afterward.

The `Display::Batch` API is removed. `Terminal::start()` presents the initial UI; `Terminal::runEvent()` presents after
each event dispatch; `Ui::run()` presents after each posted work item. Applications render widgets as they normally do
and do not manage batches.

## Consequences

- Dialog and form construction produces one terminal repaint per event-loop turn instead of one per widget/layout
  step; the demo's `openDialog()` no longer needs a batch scope.
- `Display::text()` reflects the logical screen immediately; the terminal catches up at the next `flush()`.
- Event-loop presentation bounds updates to each event or posted work item on the UI thread; there is no batch
  lifetime or stale-token state to manage. External async threads are not supported and there is no batch wakeup
  channel: they must marshal work to the UI thread through its posted-work mechanism instead of mutating UI or
  `Display` objects directly.
- Direct users of `Display::update` outside an event loop must call `display.flush()` to present pending changes at the
  desired time. The `Display` destructor flushes any remaining changes before restoring terminal state. A manual loop
  using `Terminal::event()` instead of `runEvent()`/`run()` must call `display().flush()` after handling each turn.
- `Display` remains single-threaded like the rest of the UI; deferred presentation does not add concurrency support.
