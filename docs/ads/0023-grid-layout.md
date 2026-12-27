@page adr_grid_layout Grid layout

**Status:** accepted.

## Context

Forms and panels need a two-dimensional arrangement of widgets without nesting a `HorizontalBox` inside every
`VerticalBox`. The existing `Box` arranges children along one axis and already defines weighted, cumulative-rounded
distribution, spacing, padding, and preferred-size reporting. A widget must still not derive from `Container`, and a
layout helper must not host a Surface or own its children.

## Decision

Add `jwezel::ui::Grid` as an optional `Container` subclass with a `GridLayout` policy. `GridLayout` has a fixed
`columns` count (at least one), per-column and per-row weights (missing entries default to 1), independent
`columnSpacing` and `rowSpacing`, `padding`, and an `order` mode. `GridOrder::rowMajor` (the default) fills rows left
to right and may leave the final row incomplete; `GridOrder::columnMajor` fills columns top to bottom and may leave
the final column incomplete or empty. In both orders the row count is `ceil(childCount / columns)`. Every child fills its
cell; applications can align content inside a cell with widget alignment or a nested `Box`. `Grid::preferredSize()`
reports the sum of per-column maximum child preferred widths and per-row maximum child preferred heights, plus
spacing and padding. Weighted length distribution is shared with `Box` through `weightedLengths()` so both layouts
use the same deterministic cumulative rounding, and both layout and preferred-size calculation use one cell-mapping
helper.

Explicit cell placement, spans, fit-sized tracks, and per-cell alignment are not part of this decision.

## Consequences

- Grid layout stays a non-owning, layout-only helper with the same host/parent constructors and geometry-listener
  lifecycle as `Box`.
- Children remain ordinary host-attached widgets and can be mixed with nested boxes and other containers.
- Root-level grids and grids nested in another layout behave like their `Box` counterparts: a grid added to another
  layout is positioned by that parent and its host geometry listener becomes inert.
- Future spans or explicit placement require extending `GridLayout` and `Grid` placement bookkeeping without changing
  the fixed-columns default or the `GridOrder` default.
- Column-major order changes only child-to-cell mapping; track geometry and preferred-size calculation stay aligned
  because both use the same cell-mapping helper. All configured columns remain tracks in the geometry: a final
  column that ends up empty still takes its weighted width and its column spacing.
