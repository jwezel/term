@page adr_tree_table Collapsible hierarchy tables derive from Table

**Status:** accepted.

## Context

The table stack (`TableSource`, `Table`, `TableDelegate`) renders flat rows with headers, columns, scrolling, and
selection, but a hierarchy also needs nodes that can be folded, an outline that shows sibling relationships, and
navigation that skips hidden descendants. Reimplementing table geometry and painting for a tree would duplicate the
table renderer and its delegate seams.

## Decision

Add `TreeTable<Index>` in `src/ui/tree_table.hh`, derived from `Table<Index>`, plus:

- `TreeTableSource<Index>` and `TreeTableNode<Index>` in `src/ui/tree_table_source.hh`. A source exposes the
  total node count, rows by node id, ordered root ids, and ordered direct child ids. Adapters cover duck-typed
  sources, a virtual `TreeTableSourceInterface`, vector-backed nodes (non-owning lvalue, owning rvalue,
  `owned()`), and four-function sources. Node ids are stable source indices; visible row indices are separate.
- `TreeTableEvent` in `src/ui/tree_table_event.hh`, reporting a user expansion change with the node id, the new
  expanded state, and the raw first-cell text.

`TreeTable` keeps the collapsed-node set and flattens currently reachable nodes in depth-first order into a
`TableSource<Index>` installed on the base table. Base `Table` continues to own headers, column widths, row
height, row-format widgets, current/scroll state, scrollbar painting, and default keyboard/mouse navigation;
`TreeTable` overrides the input handlers only to claim tree keys and outline clicks before delegating the rest to
the base table, and overrides `eventItem()` so selection events keep the raw first cell. `Table` adds protected
virtual input hooks, a protected `moveCurrent()`, and that protected virtual `eventItem()`. Programmatic changes
preserve a cleared selection (`select(-1)`), and `refresh()` prunes collapsed ids that are gone or no longer
branching while requiring stable node ids for surviving state.

The first text cell of each visible row is prefixed with an outline built from `UiStyle::tree`: ancestor
continuation segments (`│ ` or two spaces), a `├─`/`└─` sibling connector, and a `▾ `/`▸ ` branch marker or leaf
slot. For example:

```
├─▾ Documents
│ ├─▾ Work
│ │ └─  Report.txt
│ └─  Pictures
└─▾ Shared
  └─  Team
```

The prefix is included in the row cells the base table measures and paints, so automatic first-column width grows
to fit the outline and a first-column `Label`/`TextInput` format receives the decorated text. Decorating a cell
copies its characters and attributes instead of round-tripping through a string, so styled cell text keeps its
colors and attributes; the outline takes the first character's attributes, and an unspecified background still
lets the table background show through across the column. A boolean first cell keeps its widget
behavior (for example a default `Checkbox`): it is not given a text outline, and because no prefix is painted, its
outline is not a click hotspot either; clicking that cell selects the row through the base table. A boolean column
in another position is unaffected. More generally, the outline exists only when column 0 renders cell text: default
text columns and `Label`/`TextInput` formats render it, while a format widget that replaces text rendering (such as
a `Checkbox`) suppresses both the visible outline and its click hotspot. A `TextInput` format receives the decorated
text as its document contents; like other table format widgets it is non-focusable. Because automatic first-column
width follows the visible rows, collapsing a branch can change the first-column width unless explicit widths are
supplied. Because visible-row indices shift when branches
fold, `TreeTable` maps through stable node ids: `visibleNode()`, `visibleIndex()`, and `currentNode()`. Collapsing
an ancestor of the current row moves the current row to the collapsed ancestor; expanding preserves the current
node. Programmatic `collapse()`, `expand()`, and `toggle()` are silent; user changes in `handleKey()`/
`handleMouseButton()` emit `TreeTableEvent`. Left collapses or moves to the parent, Right expands or moves to the
first child, Space toggles a branch, and a click on a branch row's displayed outline (a text first cell) selects
and toggles it. The base table's `SelectEvent`/`ActivateEvent` indices are visible-row indices and their item text
is the raw first cell.

All rendering remains inside `src/ui`; no `src/term` changes are needed. `TreeTable` does not derive from
`Container`; the hierarchy source is a value with documented weak references.

## Consequences

- Tree rows reuse the table's delegate, column sizing, fixed header, scrolling, row-format map, and selection
  behavior instead of maintaining a parallel renderer.
- Visible-row and node-id APIs are separate; applications use `visibleNode()` when handling base table events and
  node ids for programmatic expansion.
- An outline depends on column 0 rendering cell text (the default text column or a `Label`/`TextInput` format).
  A boolean first cell or a format widget replacing text rendering remains a widget without an outline or outline
  click hotspot; tests cover a boolean first cell, a boolean second column, and a checkbox format column.
- The visible-row source is rebuilt from the tree source when expansion or topology changes; bounded preferred-size
  scans still apply to the flattened visible rows. A reachable cycle, repeated node id, or out-of-range child id
  throws instead of looping; nodes not reachable from the declared roots are not displayed, and a vector-backed
  source with no roots and non-empty nodes throws.
- Automatic first-column width tracks the decorated visible rows; collapsing changes it unless explicit widths are
  supplied. Decorating preserves the first cell's character attributes and copies the first character's attributes
  to the outline.
- Style changes regenerate prefixes and re-run base table measurement through `restyle()`.
