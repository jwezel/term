@page adr_table_widget Table widgets paint rows through a delegate ViewPort

**Status:** accepted.

## Context

The list stack (`ListSource`, `ListView`, `ListBox`) renders each row as a single `Text` line. A table needs multiple
columns, lazy rows, and flexible cell rendering. Rendering columns directly from the table would duplicate clipping,
model access, and column layout logic and make it hard to compose richer column layouts.

## Decision

Add `TableSource<Index>` / `TableRow` in `src/ui/table_source.hh`, analogous to `ListSource`: the source reports a
signed `size()` and returns rows through `row(index)`. `TableCell` stores either text or a boolean; rows may be
indexed or tuple-like, and values convertible to `Text` are used directly while other `std::formattable` values such
as `int` are formatted with `{}`. A `TableRowFormat` map keyed by column number to non-owning `Widget *` references
specifies the row format; widgets must be hosted by the delegate `ViewPort`. Columns without a map entry render
boolean cells with an owned default `Checkbox` widget and other cells with the default `TextElement`, so a boolean
column is a `Checkbox` by default and remains overridable (for example with a captioned `Checkbox` or a `Label`).
`TableDelegate::cellSize()` measures cells using the format widgets' preferred sizes; the table scans the header
and a bounded number of rows to compute each column width and the maximum row/header height, while explicit widths,
`rowHeight()`, and `headerHeight()` override automatic sizing. Adapters cover duck-typed sources, virtual
`TableSourceInterface`, non-owning and owned vectors, and size/row function pairs. A table scans at most a bounded
`preferredScanLimit()` (256 by default) of rows to compute preferred column widths/row heights and caps preferred
height with `maxRows()`.

`Table` (`src/ui/table.hh`) is a focusable, scrolling widget analogous to a list widget. It owns a `TableDelegate`
value plus lazy row state (current row, first visible row, single-row selection), keeps the header fixed above the
body, and paints the vertical scrollbar only on body overflow.

`TableDelegate` (`src/ui/table_delegate.hh/.cc`) is the row-painting seam and owns:

- a private staging `jwezel::Surface` with a backdrop element,
- its delegate `ViewPort` attached to that staging surface,
- the column `jwezel::Surface::Element`s attached to the delegate ViewPort's content `Surface`.

For each header or body row, the table positions the delegate ViewPort at the row's upper-left corner (through the
ViewPort area and display origin) and asks the delegate to paint the header or row. The delegate updates/moves column
`Surface::Element`s on its content Surface; the ViewPort produces the row `Text` crop, which the table composites into
its own canvas. Header and body rows use the same delegate ViewPort, surface, column scheme, and column geometry.
Defaults are `TextElement` columns with widths from headers/scanned cells plus one column spacing; boolean cells in a
column without a format widget use an owned `Checkbox` widget, while a `TableRowFormat` map of column number to
`Widget *` overrides individual column formats (including boolean columns). Row-format widgets apply only to body
rows: header cells are column labels painted as text. Column widths and row/header heights auto-size to the maximum
cell size across the header and bounded row scan (including format widgets' preferred sizes); explicit `widths`,
`rowHeight()`, and `headerHeight()` override the automatic sizes. Header rows are styled after the delegate overlay
with the `table.header` color role; the default style makes them bold, and a custom style can set the header band's
foreground, background, and attributes (an explicit background replaces the table background on the header band).
The `list`/`list.focus` roles do not replace the table background. Because the delegate ViewPort is a `SurfaceHost`,
custom delegates can use widget columns (`Label`, etc.) and nested vertical/horizontal `Box` layouts; those widgets
are still `Surface::Element`s on the delegate Surface and remain offscreen/non-focusable.

The table never derives from `Container`; `Container` remains optional layout only. `TableDelegate` owns no terminal
I/O and no `src/term/` changes are needed.

## Consequences

- Table rows can be rendered with arbitrary `Surface::Element` columns, while the default stays simple and compact.
- Header and body column geometry cannot drift because both are painted by the same delegate over the same column
  elements; scrolling body rows leaves the header fixed.
- Column elements are owned by the delegate/table and must be destroyed before their ViewPort/Surface; weak
  references in `columns()` are documented. Widget columns hosted on the delegate ViewPort are removed from the root
  focus chain by `ViewPort::widgetAttached` and should use `FocusPolicy::none`.
- The bounded width scan and `maxRows()` cap keep lazy sources cheap to lay out; the table requests only visible rows
  plus the bounded width scan.
- Delegate ViewPort positioning uses host-content row coordinates mapped through the table's `SurfaceHost`; changing
  this contract must update both the table renderer and the delegate tests.
- The table paints its own background (explicit or inherited) across the whole widget, including empty space; the
  `list`/`list.focus` color roles contribute foreground and attributes without replacing that background, so row
  cells and empty space share one background.
- Header rows use the `table.header` role (bold in the default style) and ignore row-format widgets, so column labels
  stay recognizable and distinct from body rows.
