@page adr_root_container_detachment Root is a Surface host; Container is layout-only

**Status:** accepted.

## Context

`Root` inherited `Container`, so widget hosting, root lookup, lifetime, layout, event routing, and geometry all went
through a container parent chain. Widgets had to be created with a `Container` parent, and `Root` stored its widgets in
a `Container` child set. That coupled UI composition to layout: a visual host and a layout algorithm were the same
mechanism, and helper features such as host lookup would have to be added to `Container`.

Widgets are already elements on a Surface: every widget is a `TextElement` attached to the host window's content
Surface (or, later, a ViewPort surface). Coordinates are host-relative and 0-based. A layout only computes final areas
in that same coordinate space; it does not provide a Surface, root context, or lifetime.

## Decision

`Root` is a `SurfaceHost`, not a `Container` and not an `Element`. A `SurfaceHost` (`src/ui/surface_host.hh`) exposes the
host Surface, the owning `Root`, the host origin, display mapping, `ensure()`, widget-attached notification, and optional
geometry listeners. `Root` implements it for the host window's content Surface.

Every widget is constructed with a `SurfaceHost &host` and attaches directly to `host.surface()`:

- `Widget` still derives from `TextElement`, `ui::Element`, and `ActionHost`; it never derives from `Container`.
- `Widget` stores weak `SurfaceHost *host_`; `root()` comes directly from the host, not from parent containers.
- `Widget::bounds()` and constructor/move areas are host-relative.
- Widget destructor calls `Root::forget` and lets `TextElement` detach from the Surface.
- Ownership is manual: the owner destroys widgets before their host/root/Surface.

`Container` is an optional layout-only helper. `Element` keeps only a weak optional `layoutParent_` for layout
propagation and unregistration; it has no root lookup and no visual/top-level role. `Box` has two roles as a layout:

- a root-level box is constructed with a `SurfaceHost &host`, subscribes to host geometry while it has no layout
  parent, and fills the host content when created with `RectangleDefault`;
- a host-created box that is added to another layout container is positioned by that parent; its host geometry
  listener is inert while it has a layout parent;
- a nested box is constructed with a `Container &parent` only for layout nesting.

A `Box` never hosts widgets, never implements `SurfaceHost`, and never supplies a Surface or root context. Widgets are
constructed with their host and registered with `box.add(widget)`.

## Consequences

- A widget knows its host Surface and root directly; no parent-container crawl is needed for root lookup, event
  routing, caret mapping, or geometry.
- Layout containers are optional and carry no surface, root, event, or lifetime responsibility.
- Coordinate translation is a host boundary concern (`SurfaceHost::surfaceOrigin()` and `displayPosition()`), which a
  future ViewPort/ScrollArea host can implement without changing widgets.
- `Root` no longer provides `children()`, `add(Element&)`, or `Container` APIs; applications add widgets directly to the
  host Surface and optionally register them with a layout box.
- `Widget` must not derive from `Container`; this is an architectural rule, not a runtime/compile-time assertion.
- A host-created `Box` added to another layout (for example a `ListEditor` nested in a dialog row) keeps its
  parent-assigned area during root layout passes, including when a pop-up list opens.
- Layout assignments are in the host-relative coordinate space: a widget and the layout box that positions it must
  be attached to the same `SurfaceHost`; layouts do not translate between hosts.
