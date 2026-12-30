@page concepts Core concepts

## Elements, containers, and lifetime

`jwezel::ui::Element` is the common base for UI objects that participate in layout or events. A `SurfaceHost` (a
`Root` for a window or desktop) provides the host Surface, root context, and geometry; widgets are created with that
host and attach directly to its Surface. `Container` is an optional layout-only helper (for example `Box`); it has no
Surface, root, event, or lifetime role. Parent/layout relationships are non-owning. Declare parents before children so
children are destroyed first, or otherwise ensure every parent outlives its children.

Widgets are ordinary, non-copyable C++ values. They know their host Surface and root directly; their constructors
attach their `TextElement` to the host Surface and enroll them with the root, and their destructors detach them and
forget them. An optional layout (a `Box`) registers a widget with `box.add(widget)` after construction; a widget never
needs a `Container` parent. Do not put an owning `unique_ptr` or raw owning pointer into a layout container.

## Geometry and preferred size

`jwezel::Vector` represents a position or size; `jwezel::Rectangle` uses half-open bounds `[x1, x2) × [y1, y2)`. UI
widget coordinates are relative to their host content area. A window's terminal area is relative to the display.
`Element::bounds()` reports host-content-relative area, while `TextElement::area()` is the window-surface area
(offset by the host content origin or other host origin). A `SurfaceHost` maps host coordinates to display
coordinates (`displayPosition()`); layout containers do not transform coordinates.

Widgets are elements on the window's own content surface. The window draws its frame into its own text; widgets sit
above it, offset by the content origin that the decoration insets define. The window clips them to its area, so a
widget cannot paint beyond the window. `UiStyle::popupPlacement` controls where the popup of a choice control opens:
`inside` (the default) places it in the same window, clipped to the content and flipped above the control when there
is not enough room below; `window` opens it in a transient window that can extend past the frame.

An element may provide a `preferredSize()`. A box uses this when a child opts into `LayoutSize::fit`; otherwise it
divides the available main-axis space between stretching children according to their weights. A child can be aligned
at the beginning, center, or end of the cross axis instead of stretching. `layoutChanged()` notifies the nearest box
when content changes the preferred size.

A `Grid` is another optional layout helper that arranges children in a fixed number of columns with weighted columns
and rows, independent column/row spacing, and padding. `GridLayout::order` selects row-major default filling
(left-to-right across rows) or column-major filling (top-to-bottom down columns, possibly leaving the final column
empty); the row count is always
`ceil(childCount / columns)`. Every child fills its cell; use widget alignment or a nested box inside a cell when
content should be smaller. `Grid::preferredSize()` takes the maximum child preferred size per column and row, plus
spacing and padding. Like `Box`, a grid never hosts widgets or owns children; children are created with the host,
added with `grid.add(child)`, and must be destroyed before the grid.

A `GroupBox` is a focus-less widget derived from `Frame` that paints a titled border and arranges related child widgets
inside it. Its border style comes from a `BorderStyle` (light/heavy, solid/single-dashed, light rounded corners).
Like any widget, it is constructed with a `SurfaceHost`, does not derive from `Container`, and does not host a Surface;
its private layout helper only computes child areas inside the border and optional padding. Children are created
with the host, added with `groupBox.add(child)`, and must be destroyed before the group box (declare the group box
first). The title is embedded in the top
border; `GroupBox::contentArea()` reports the available inner area, and `GroupBox::move()` moves both the frame and
its children. Frame uses the existing `frame.inactive` and `title.inactive` color roles.

## Content alignment and label buddies

`Widget::horizontalAlignment()` and `Widget::verticalAlignment()` position content within the area assigned by a
layout. `ContentAlignment::begin`, `center`, and `end` mean left/center/right horizontally and top/center/bottom
vertically. The same anchor governs both extra room and clipping: centered content shares the difference across both
sides. Scrollable editors and lists retain their viewport/caret behavior when their documents exceed the available
area.

A label can be linked with `label.buddy(widget)`. The link is non-owning, so the buddy must outlive the label. When a
label and buddy are in separate boxes with the same orientation, the label's preferred size follows the buddy along
the boxes' main axis. Two vertical boxes can therefore form parallel label and editor columns with matching row
heights; each field still belongs to the column layout that places it. `UiStyle::labelSuffix` adds the same suffix to
buddy labels only, so applications can set punctuation once without changing standalone labels. The Input page of the
widget showcase in `examples/demo/demo.cc` uses buddy labels for its form rows.

## Text, cells, and documents

`jwezel::Char` represents a terminal cell: a Unicode code point plus foreground, background, and attributes.
`jwezel::Text` is a collection of lines of cells, and its geometry is measured in terminal columns and rows. The
`jwezel::TextBuffer` used by text-input widgets is a separate editable document; the widget manages cursor, scrolling,
selection, and rendering around that document.

## Colors and backgrounds

Text cells carry their own color and attribute information. Color styles add named UI roles such as `label`, `button`,
and `button.focus`; unspecified parts show through from the underlying cell. A widget's default `InheritBackground`
uses its host window's background. Passing `jwezel::Space` explicitly instead uses the terminal's default background.

### Style sheets and JSON

`UiStyle` and `ColorStyle` stay constexpr, non-owning views; `StyleData` in `src/ui/style_data.hh` is their owned,
reflect-cpp-serializable data. `styleData(uiStyle, colorRoles)` converts a constexpr UI style and `ColorRoles` table
to `StyleData`, and `target = styleSheetFromJson(json)` (`src/ui/style_json.hh`) loads a `StyleSheet` from JSON with
`rfl::DefaultIfMissing`, `rfl::NoExtraFields`, and `rfl::EnumNamesOnly`. A loaded sheet owns its strings, color role
map, any built-in decoration, and the `UiStyle`/`ColorStyle` views; pass `&sheet.uiStyle()` and
`&sheet.colorStyle()` to widgets and keep the sheet alive. `styleSheetToJson`, `loadStyleSheet`, and `saveStyleSheet`
complete the round-trip.

```json
{
  "ui": {
    "labelSuffix": ":",
    "tree": {"branch": "├─", "last": "└─"},
    "decoration": {"kind": "box", "box": {
      "active": {"strength": 2, "dash": 0, "rounded": false},
      "inactive": {"strength": 1, "dash": 1, "rounded": false},
      "titleAlignment": "center", "titlePadding": 1
    }}
  },
  "colors": {
    "title": {"fg": "#ffff00", "attr": ["bold"]},
    "list.current": {"fg": "#ffffff", "bg": "#0000b2", "attr": ["bold"], "mix": "merge"}
  }
}
```

Colors use `none`, `transparent`, or `#rrggbb` (8-bit terminal precision); attributes are `bold`, `underline`,
`reverse`, and `blink`; mix modes are `default`, `merge`, `mix`, `replace`, and `ignore`. Missing fields default from
`UiStyle`/`ColorStyle`; supplied color roles overlay the default roles. `frozen` `ColorRoles` tables are converted to
owned data for serialization, while loaded styles use the runtime `ColorRoleMap` behind `ColorStyle`; JSON is never
deserialized directly into non-owning frozen types. See \ref adr_style_serialization and the API headers
`style_data.hh`, `style_sheet.hh`, and `style_json.hh`.

## Input, events, and actions

The terminal decodes keys and mouse input into typed events. The focused window routes input to the focused widget.
Input handlers return whether they handled the event; handled input does not continue to other handlers. Widget events
such as `PressEvent`, `SelectEvent`, `ToggleEvent`, and `AcceptEvent` are notifications: every registered handler for
that typed event is called.

`Checkbox` is a focusable field with a glyph and caption. Space, Enter, or a left click toggles it; user toggles
emit `ToggleEvent` with the new `checked()` state and trigger the widget's actions. `checked(bool)` and `caption()`
change the field programmatically without emitting an event. Its glyphs come from `UiStyle::checkbox` and its state
colors from `checkboxRoles`.

`RadioButton` shares the caption and input contract of `Checkbox`, with its own `( )`/`(•)` glyphs, but selecting it
never unselects it. A `ButtonGroup` is a non-owning, non-visual coordinator that makes a set of radio buttons mutually
exclusive and one Tab stop: Tab enters the group and leaves it as a whole, arrow keys move focus and selection with
wrapping while skipping members that cannot take focus, and Space/Enter/click selects the focused button. Programmatic
`select()`/`checked()` remain silent; user selection emits `ToggleEvent{false}` on the previous button and
`ToggleEvent{true}` on the new one, and only the new button triggers its actions.

An `Action` is an operation with optional keyboard shortcuts. It may be hosted by a window or widget and may also be
triggered by a visible control, so keyboard and mouse operation can share one behavior. Its lifetime remains the
application's responsibility.

## Lazy list sources and list widgets

A list source reports its count from `size()` and provides each row with either `item(index)` or `operator[](index)`.
`ListSourceLike` accepts either spelling; if both are present, `item()` is used. The signed return type of `size()` is
the source's index type, so `ListBox<i1>` can use an `i1` source and a larger list can choose `i2` or the default
`ListIndex` (`i8`). Both source and widget APIs support `item(index)` and `operator[](index)`.

`ListSource{source}` adapts a concept-based source or a `ListSourceInterface` by reference; the original object must
outlive its widget. `ListSource{items}` is a non-owning vector view; a vector rvalue is owned. `ListSource<Index>::owned(items)`
keeps a copy of the vector alive with the source. A pair of size/item functions can be wrapped directly with
`ListSource{size, item}`. The widgets
store this small `ListSource<Index>` value and request only the rows they need. Preferred width scans at most 256 rows
by default, and preferred height is capped at eight rows; both limits can be changed.

`ListView<Index>` provides the shared scrolling and selection state. `ListPopup<Index>` uses it for transient choices;
`DropDown` stays non-templated. `ListBox<Index>` is a focusable persistent list and can use single or multiple
selection. In multiple mode, `Selection<Index>` gives the sorted selected indices, while the current row is tracked
separately. `Menu` also stays non-templated: its items refer weakly to application-owned `Action`s and submenus,
and choosing an enabled item closes the popup before triggering that action.

A menu item can carry a right-aligned hint such as a shortcut, a check mark, or be a separator. An item whose action
has shortcuts registers them as accelerators of its window, so they work while the menu is closed; the first shortcut
is its hint unless the item gives one explicitly. A separator and a disabled item are skipped by navigation. An item that names a submenu opens it next to the item instead of doing
anything itself; Right opens it, Left or Escape returns to the parent item, and choosing a leaf action closes the whole
path of menus.

A `MenuBar` arranges menus next to each other and makes them one focus group, so Tab enters the bar once and leaves
it as a whole; Left and Right move between the menus, also while a popup is open. A mnemonic key opens a menu from
anywhere in its window, and `MenuBar::accelerate()` gives the bar a key of its own, F10 by default. Alt+letter is a
key of its own as well (`Key::AltA` through `Key::AltZ`), decoded from the escape character followed by the letter.

`TabView` shows a tab strip and one selected page at a time. Pages are hosted by `ViewPort` objects: a ViewPort is a
content surface with a text buffer and a local focus order, with no visibility or scroll state of its own. Tab enters
the tab bar, then walks the selected page's widgets in order, then leaves to the next widget in the window; Shift-Tab
reverses that path. The page focus order is attached to the tab control as a `FocusScope` in the root, so switching
pages changes which ViewPort the scope delegates to without editing the root focus chain. Scopes attach to their owner
in the root and nest recursively, so a TabView can itself live on a page (or inside a future ScrollArea's ViewPort)
and still be traversed in place; `Root::tabOrder()` moves the scope with its owner. A scope's `contains()` covers all
its widgets while `active()` reports the selected page, so focusing an inactive page's widget directly is ignored.
Left and Right switch tabs while the tab strip has focus, `SelectEvent` reports user changes, and switching pages
sends `ExposeEvent` to the page's widgets (reselecting the current page exposes it again; the initially selected page
is current from the start and is not exposed automatically). Page mouse input and the caret are translated once
across the ViewPort boundary; visibility and input clipping map fragments through the hosting ViewPort and its
display area.
No `Widget` visibility flag is involved.

A table widget (`Table<Index>`) displays lazy rows from a `TableSource<Index>`, whose rows are sequences of cell
values; rows may be indexed or tuple-like. A `TableCell` stores either text or a boolean: values convertible to
`Text` are used directly and other `std::formattable` values such as `int` are formatted with `{}`. The row format is
a `TableRowFormat` map of column number to `Widget *` (non-owning weak references hosted by the delegate view
port); a column without a widget renders boolean cells with a default `Checkbox` widget and other cells as text, and
a map entry overrides that (for example a `Checkbox` with a caption or a `Label`). Each table column is a
`jwezel::Surface::Element` on the content surface of a `TableDelegate`'s owned
`ViewPort`; the delegate view port is positioned at the upper-left corner of the row being painted, and the table
copies the resulting row crop into its own canvas. Header and body rows use the same delegate view port, surface,
column elements, and column widths, so a fixed header keeps the same column geometry while body rows scroll.
Default non-boolean columns are `TextElement`s. Column widths and row/header heights auto-size to the maximum cell
dimension (including a format widget's preferred size) over the header and a bounded scan of rows (256 by default);
explicit widths, `rowHeight()`, and `headerHeight()` override the automatic sizes. Because the delegate view port is
a `SurfaceHost`, custom delegates may also use widget columns and nested vertical or horizontal `Box` layouts, which
remain `Surface::Element`s on the delegate surface. The table keeps current-row selection, keyboard/mouse scrolling,
and a vertical scrollbar on body-row overflow; `Table` never derives from `Container`. It paints its explicit or
inherited background across the whole widget, including empty space, while the list color roles contribute
foreground and attributes without replacing that background. Header cells are painted as text without row-format
widgets and use the `table.header` color role (bold in the default style; it may also set the header band's
background) so column labels stand out from body rows.
`TableSource{source}` adapts by reference; `TableSource{rows}` is a non-owning vector view (an rvalue vector is
owned), `TableSource<Index>::owned(rows)` copies an lvalue vector, and `TableSource{size, row}` wraps a function pair.

A `TreeTable<Index>` derives from `Table<Index>` and displays a collapsible hierarchy from a `TreeTableSource<Index>`
(the same adapter pattern over node rows, roots, and children). It flattens currently expanded nodes into a
`TableSource`, keeps the base table's headers, columns, scrolling, and selection, and prefixes the first text cell
with a box-drawing outline (`├─`, `└─`, `│ `, plus `▾`/`▸` branch markers) configured by `UiStyle::tree`. Visible
row indices remain the base table's selection indices while `visibleNode()`/`visibleIndex()` map to stable node ids;
Left/Right/Space and an outline click toggle branches, emitting `TreeTableEvent` for user changes. A boolean first
cell keeps its checkbox behavior without a text outline; other boolean columns are unaffected.

`FocusScope` is the general mechanism behind that plug: a scope attaches to an owning widget, is traversed right
after it, and loops through its local weak widget order like a subroutine, leaving at its boundary; scopes attached to
widgets inside another scope nest recursively. `FocusGroup` remains the one-Tab-stop grouping used by menus and button
groups, and a ViewPort's local order treats a FocusGroup as one stop as well.

The overall `UiStyle::itemSelectionStyle` controls how a list box marks its current row: `ItemSelectionStyle::caret`
shows the configured `listMarker` (🢒), while `ItemSelectionStyle::highlight` highlights the full row. Highlight is the
default. A particular list can override the overall choice with `ListBox::itemSelectionStyle()` and return to the
overall style with `useUiItemSelectionStyle()`. Independently of this current-row style, every selected row uses the
`list.selected` color role. The current row has its own role, `list.current`, and when it is also selected it uses
`list.current.selected`, so keyboard position remains visible within a multi-selection.

### Multi-selection interaction

Multiple selection keeps the keyboard-current row, the selected set, and a range anchor separate. This follows familiar
file-picker/list conventions:

- **Arrow keys** move the current row without changing selection. **Space** selects only the current row, replacing
  any previous selection. **Ctrl+click** is the explicit way to toggle one item while preserving other selections.
- **Shift+arrow** extends an inclusive range from the anchor through the current row. The first extension selects the
  anchor as well as the row reached; extending or shrinking updates that range without dropping pre-existing
  selections outside it. **Shift+click** uses the same anchored range behavior.
- A plain click selects just that item. An unmodified drag replaces the selection with the rows crossed;
  **Ctrl-drag** extends the anchored range while preserving selected rows outside that range. **Ctrl+click** toggles
  one item without replacing the rest of the selection. **Shift+click** also selects an inclusive anchored range.
- **Ctrl+A** selects all enabled items. **Escape** clears a non-empty selection; when nothing is selected, Escape is
  left for the window's cancel/close action.

Every user-driven change emits one `SelectionEvent` per changed item, in ascending index order. Programmatic
`selectAll()`, `deselect()`, `clearSelection()`, `toggle()`, and range operations remain silent, like the other
programmatic selection APIs.

### `SelectEvent` and `SelectionEvent` are different

These event names are deliberately distinct because they describe different contracts:

| Event | Emitted by | Meaning |
| --- | --- | --- |
| `SelectEvent` | `DropDown`; `ListBox` in single mode | A single-choice item was chosen or the one selected row changed. It carries `index`, `previous`, `item`, and `changed()`. A drop-down reports choosing the current item again too; `changed()` tells whether the index actually differs. |
| `SelectionEvent` | `ListBox` in multiple mode | One item was added to or removed from the selection. It carries the changed `index`, the new `selected` state, and `item`; it is a delta, not the whole set. |
| `ActivateEvent` | `ListBox` | The current item was activated with Enter. Activation does not change selection. |

A range gesture emits one `SelectionEvent` for every changed index, in ascending order. Query `ListBox::selection()` for
the full selection. Programmatic calls such as `select()`, `toggle()`, `clearSelection()`, and `refresh()` are silent;
they do not synthesize user-input events. See [`ListBox`](\ref jwezel::ui::ListBox), [`SelectEvent`](\ref
jwezel::ui::SelectEvent), and [`SelectionEvent`](\ref jwezel::ui::SelectionEvent) in the API reference.

## Scrollbars

A `jwezel::ui::ScrollBar` widget shows a track and a thumb for content that is larger than the viewport. The
application keeps the content, updates the bar with `set(content, viewport, offset)`, and applies the offset of a
`ScrollEvent` when the user drags the thumb, clicks the track, or turns the wheel. The bar is mouse-driven and never
becomes a Tab stop.

List boxes, drop-down and menu popups, and text areas show bars when their content overflows, using the same geometry,
hit-testing, and painting helpers the widget uses (`scrollBarGeometry`, `scrollBarHit`, `scrollBarDragOffset`,
`scrollBarPageOffset`, and `paintScrollBar`). A list view shows a vertical bar in its last column; a text area shows a
vertical bar for extra lines and a horizontal bar for wide lines. `LineEdit` is one row high and keeps its
cursor-follow scrolling without a bar. Bar glyphs are part of `UiStyle`, and their colors use the roles `scrollbar`,
`scrollbar.thumb`, and `scrollbar.thumb.active`.

Scrolling a text area with the wheel or a bar moves the viewport without moving the cursor, and the hardware caret is
hidden while it is out of view; the next key press brings it back. The standalone bar emits `ScrollEvent` when the user
moves it; programmatic `set()` calls are silent, like other programmatic changes.

## Terminal I/O boundary

`jwezel::Display` owns terminal output, cursor control, screen selection, and display updates. Widgets never touch the
terminal: they render cells into their own element buffers on the window's surface, the surface composes the visible
fragments, and `Display` is the only component that turns them into terminal output. Keeping this boundary centralized
makes terminal state restoration predictable and testable.

`Display` keeps a logical screen and presents the difference to the terminal on `Display::flush()`. The event loop
calls `flush()` at the start of the terminal loop and after each event or posted work item, so widget construction and
layout intermediate states are never written to the terminal individually. Applications render widgets normally and do
not manage batches; manual loops using `Terminal::event()` call `display().flush()` after each turn.
