@page adr_tab_view Tabs and pluggable focus scopes

**Status:** accepted.

## Context

`TabView` needs a focusable tab strip followed by the focusable widgets of the selected page, with the page's order
behaving like a subroutine inserted at the tab control's position. The older draft plan made TabView forget and
re-enroll page widgets in the root focus chain on every selection; that spreads tab-order bookkeeping across the
root and the control. Spikes validated a scope that the root traverses as a unit and a ViewPort that owns a local
weak focus order.

## Decision

Add `jwezel::ui::TabView` as a `Widget` and `FocusScope`. Its constructor attaches its own scope to itself in the
root, so the root order for a window containing `A`, a TabView `B`, and `C` is effectively
`A, B (tab bar), B (selected page ViewPort scope), C`; backward traversal reverses that order. The attachment
position follows its owner through `Root::tabOrder`, and the same mechanism nests: a TabView on a page attaches its
scope inside the hosting page scope and is traversed in place. TabView owns a no-op staging device/backdrop/surface
and a deque of pages, each with a title and a `ViewPort`. `add(title)` returns the page ViewPort; page widgets are
constructed with that host and must be destroyed before the TabView. `contains()` reports widgets on any page while
`active()` reports only the selected page, so direct focus requests for inactive page widgets are ignored.

Only the selected page is cropped below the one-row tab strip. The tab strip uses `UiStyle::tab` glyphs and
`tabRoles` (`tab`, `tab.focus`, `tab.active`); the default tab glyphs use single-column bracket slots, with the normal
state replacing the brackets with spaces, and every tab reserves the widest left/right glyph widths across all states
so changing the decoration (focus/selection) never moves a tab header or its title. Left/Right wrap selection while
the tab bar is focused; mouse clicks on
tabs and page widgets are translated once into page coordinates and forwarded to the selected page. `select()` is
programmatic and silent; user changes emit `SelectEvent` with the previous and new index and title. Selecting a page
exposes its widgets through `ExposeEvent` (reselecting the current page exposes it again without changing selection);
the initially selected page is current from the start and its widgets are not exposed automatically. If the old page
had focus, focus returns to the tab bar rather than remaining on a widget of the hidden page. `TabView::restyle()`
propagates style changes to page widgets. `TabView::preferredSize()` covers the tab strip width and the page content
preferred extents (including explicit widget bounds) plus the tab row, so a fit/alignment layout does not collapse
the page area; page `ViewPort` buffer updates ignore negative offscreen coordinates.

## Consequences

- `Root`'s owner-attached focus scopes replace per-page root-chain mutation and compose recursively; a future
  scrolling control can plug its ViewPort scope the same way, also inside a tab page or inside another scope.
- Keyboard Tab traversal visits page widgets in attachment order (with FocusGroups collapsed to one stop) without
  any visibility or `tabbable()` coupling; inactive pages are skipped.
- Page widgets are not root chain entries; `Root::tabChain()` keeps its widget-only compatibility view.
- `TabView` renders only the selected ViewPort; page buffers and mouse/caret coordinate mapping stay inside the
  ViewPort/TabView boundary, with no changes in `src/term`.
- `PopupChoice` translates its control bounds from its own host content coordinates to root content coordinates
  before placing an inside popup or transient popup window, so drop-downs and menus on TabView pages open at the
  control's display position.
- Tab overflow is clipped to the tab strip; multi-row or scrolling tab headers remain future work.
