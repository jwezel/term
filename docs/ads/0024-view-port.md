@page adr_view_port View ports host hidden widget pages

**Status:** accepted.

## Context

A tabbed control has to show one page of widgets at a time without changing the widgets' layout, visibility flags, or
root focus-chain membership. Earlier attempts coupled a visibility flag to widgets and the page host, and tried to
replace page widgets in the root focus order on every tab switch. Both mix concerns: `Widget` should not carry a
visibility state merely because a controller chooses another page, and a page's widget order belongs to its ViewPort,
not to the root chain.

## Decision

Add `jwezel::ui::ViewPort` as an `ElementDevice`, `SurfaceHost`, and `FocusScope`. It has a private content-coordinate
`Text buffer_` updated from its content surface's widget updates; `crop(Rectangle)` returns a background-padded crop
and the owner alone decides which ViewPort to render. ViewPort has no visibility flag, no scroll state, and no
hit-testing or event handling of its own. Widgets constructed with a ViewPort as `SurfaceHost` attach to its content
surface, are removed from the root widget chain (`Root::forget`) by `ViewPort::widgetAttached`, and form the
ViewPort's local weak focus order in attachment order; `Widget` destruction tells the host through
`SurfaceHost::widgetDetached` so the ViewPort forgets the member. `ViewPort` itself is never on a window's surface.

The root focus order keeps widget entries and registers each focus scope as a weak attachment to an owning widget
(`Root::addFocusScope`); the scope is traversed immediately after its owner, and scopes attached to widgets inside
another scope compose recursively, so a TabView or future ScrollArea can live on a page and still act as a
subroutine. `FocusScope` exposes first/last/next/previous/contains/active: `contains` covers all members, while
`active` says whether a member is in the current traversal (a TabView's `active` is the selected page). The root
flattens the active traversal on demand, keeping non-focusable widgets as positional anchors so Tab still leaves a
click-only widget correctly. Root's `tabChain()` remains the widget-only view of the chain for existing callers,
and `FocusGroup` keeps its one-stop semantics unchanged. ViewPort's local order collapses a `FocusGroup` to one stop
as well.

Hosts also expose their visible display rectangle through `SurfaceHost::displayArea`. Root visibility maps a
widget's fragments through its immediate host's `displayPosition`, clips to the host's display area (a ViewPort
clips to its content size), and checks the host window's visible fragments; key routing and `Widget::tabbable()` use
that mapping instead of treating page-local fragments as window coordinates.

## Consequences

- Page switching changes only the owner's selected ViewPort; the root focus chain is stable while tabs change.
- No `Widget::visible()` flag, no ViewPort visibility flag, and no change to `Widget::tabbable()` are needed.
- Widgets on inactive pages still update their offscreen view buffers; the selected page is cropped by the owner.
- A ViewPort must outlive the widgets attached to it; widgets on a page must be destroyed before the owning TabView.
- `ExposeEvent` and `Widget::expose()` let a controller notify a page's widgets when its ViewPort becomes current.
- The root can host future focus scopes (for example a ScrollArea's ViewPort) without spelling their members into the
  root chain; scope membership is a weak, ordered list maintained by the scope.
