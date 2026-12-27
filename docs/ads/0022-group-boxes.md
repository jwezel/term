@page adr_group_box Group boxes

**Status:** accepted.

## Context

A group box surrounds related widgets with a titled border while keeping the host-Surface attachment and ownership
rules: a widget is constructed with a `SurfaceHost`, and widgets may never derive from `Container`. Layout must stay
an optional helper, not a visual host or lifetime owner.

## Decision

`GroupBox` derives from `Frame` (and is therefore a focus-less `Widget`) and reuses Frame's decoration/title
rendering. `Frame` gains a `BorderStyle` constructor that owns a `BoxDecoration` with that style in both states, a
`titlePadding` value that pads the title with spaces in the top border, its `title()` setter notifies layout, and it
falls back to the root's color style when no explicit style is given. `GroupBox` passes the caller's `BorderStyle`
(default light solid) to Frame, so all line styles supported by the current border engine—light/heavy strength,
solid or the single dashed form, and light rounded corners—are selectable. Double-line glyphs and additional dash
densities are not supported by `Text::box`/`BorderStyle` and therefore are not exposed here.

The widget owns a private `Box` layout helper and a small private `Container` bridge that forwards a child's
`layoutChanged()` to the group box's parent layout. The helper reserves one cell for the border plus the caller's
`BoxLayout` padding. Children remain ordinary host-attached widgets created by the application and added with
`GroupBox::add()`; they are weakly referenced and declare the group box before its children so they are destroyed first.
`GroupBox::move()` moves the frame and
passes the area to the content layout; `contentArea()` reports the inset content rectangle; `preferredSize()` includes
the border and title width.

## Consequences

- Applications can group and arrange controls without a widget deriving from `Container` or hosting a Surface.
- `GroupBox` reuses `Frame` for decoration rendering; `Frame` now supports an owned `BorderStyle` decoration, padded
  titles, layout notification on title changes, and root color fallback for all framed widgets.
- The internal `Box` remains layout-only: it provides no root, Surface, event routing, or ownership, and applications
  can still place children manually using `contentArea()`.
- A child's preferred-size change propagates through the private bridge to the parent layout.
- The group box uses the supplied `BorderStyle` and existing frame/title color roles and glyph styling; no new
  `UiStyle` fields or color roles are needed.
- Update `BorderStyle` documentation in `src/ui/decoration.hh`: `strength` is `1` for light and `2` for heavy; `dash`
  is `0` for solid and `1` or `2` for the single dashed form; `rounded` applies only to light corners. Do not promise
  double-line or multiple dash densities that `Text::box`/`drawLineChar` do not select.
