@page adr_display_update_batching Display update batching

**Status:** superseded by ADR 0020 (`0020-deferred-display-presentation.md`).

## Context

Widgets and layout containers render immediately when they are constructed or moved. Building a composite window
therefore produces many intermediate `Surface`/`Device` updates. `Display` previously wrote every changed cell to the
terminal immediately, making those construction steps visible as flicker.

Terminal output belongs to `Display` (ADR 0002). Suppressing writes in individual widgets or layouts would duplicate
the terminal boundary and would still miss caret and color updates from the cell writer.

## Decision

`Display` provides an RAII `Display::Batch`, created with `Display::batch()`. While a batch is active:

- `Display::update` updates the logical screen (`text_`) but writes nothing to the terminal;
- `Display::caret` records the requested caret but does not move the hardware cursor;
- nested batches only snapshot the screen at the outermost begin and flush at the outermost end;
- `Display::resize` flushes the current batch before changing terminal geometry and starts a fresh snapshot afterward.

At the outermost batch end, `Display` restores the saved pre-batch screen as the comparison base, applies the final
logical screen through the normal cell-diff writer once, and restores the final caret. The demo's `openDialog()` wraps
the complete dialog construction in one batch so the completed dialog is painted as one coherent update.

## Consequences

- Composite construction has one terminal repaint instead of one per widget or layout step.
- `Display::text()` reflects the latest logical screen during a batch; the terminal lags until the batch ends.
- Raw low-level output methods (`write`, block cursor/color helpers, mouse mode) are not coalesced by a batch and
  should not be mixed into batched widget construction.
- A batch keeps one copy of the logical screen as its comparison base; this is small relative to terminal size.
