@page adr_scrollbars Scrollbars are a widget with shared helpers

**Status:** accepted.

## Context

List boxes, drop-down and menu popups, and text areas scroll their content silently: nothing on screen says how much
there is or where the viewport is. Applications also need a scrollbar they can place next to their own scrolling
content. A widget cannot contain other widgets as children—at the time of this decision a child registered with its
parent `Container`, so a `Box`
would lay it out as a sibling—but the scrolling hosts still need the same thumb geometry, hit-testing, drag behavior,
and glyphs.

## Decision

A `ScrollBar` widget (`src/ui/scroll_bar.hh`) shows a track and a thumb for a content size, viewport size, and offset.
It does not scroll anything itself: the application updates it with `set()` and applies the offset of a `ScrollEvent`
that the bar emits for the user's drags, track clicks, and wheel moves. The bar is mouse-driven and never takes the
keyboard focus (`FocusPolicy::none`). It may be vertical or horizontal.

The geometry and interaction rules are free functions on the same header, so the bar and the widgets that scroll their
own content look and behave alike:

- `scrollBarGeometry()` computes the thumb's start and length. The thumb has at least one cell and reaches the end of
  the track exactly at the last offset; when the content fits, the thumb has zero length and only the track is drawn.
- `scrollBarHit()`, `scrollBarDragOffset()`, and `scrollBarPageOffset()` classify a press, follow a drag, and move one
  page for a track click.
- `paintScrollBar()` draws the track and thumb into an existing canvas. Its glyphs come from `UiStyle` (one column
  wide each, vertical and horizontal pairs), its colors from the roles `scrollbar`, `scrollbar.thumb`, and
  `scrollbar.thumb.active`.

Widgets that scroll themselves use the helpers directly:

- Every `ListView`—`ListBox` (and therefore `ListEditor`), `ListPopup`, `DropDown`, `Menu`, and the submenu popups of
  `MenuBar`—shows a vertical bar in its last column when it has more items than visible rows. The column is excluded
  from item hit-testing, and pointer input on it scrolls the view without changing the current item or selection.
  `PopupChoice` makes the popup one column wider when its items do not all fit, including when an inside popup is
  clipped by the window so that fewer rows are shown than `maxRows`. `ListView::preferredSize()` includes the bar
  column when the list has more items than its maximum rows.
- `TextArea` shows a vertical bar when it has more lines than rows and a horizontal bar when a line is wider than the
  viewport. The horizontal scroll range includes the cell behind the last character so the caret can be shown there,
  but the bar itself appears only when a line is longer than the viewport. Both bars can appear together and reduce
  each other's viewport by one cell. `LineEdit` keeps its single-row, cursor-follow scrolling without a bar because it
  is one row high by design.
- Bars appear only when content overflows, so a widget that fits keeps its full area.

Scrolling the viewport with a bar or the wheel in a `TextArea` leaves the cursor where it is; the hardware caret is
hidden while it is scrolled out of view. A key press brings the caret back into view before it acts. In list boxes
the wheel keeps scrolling the viewport, and in popups it keeps moving the highlight, as before.

## Consequences

- Applications can place a standalone `ScrollBar` anywhere a widget fits, and its behavior matches the built-in bars.
- There is no per-host bar arithmetic to keep in sync; all scrollbars share one rounding rule and one hit-test.
- Content widths of overflowing popups and widgets lose one column (or row), which is visible in the rendering tests.
- A bar is drawn by its host on the host's own canvas, so it has no separate widget identity for focus or layering.
- A generic scrolling container for arbitrary widgets is still to be designed (`ScrollView`/`ScrollArea`); it will
  reuse these helpers.
- ADR 0018 later detached `Root` from `Container`; widgets now attach to a `SurfaceHost` and optional layouts register
  widgets explicitly.
