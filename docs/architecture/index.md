@page architecture Architecture overview

The library separates terminal mechanics from interface composition. The terminal layer is usable without the UI layer;
the UI layer composes those same surface and display primitives into widgets. The reasoning behind these structures is
recorded in the [architectural decisions](\ref ads).

## Terminal layer

`Terminal` coordinates the `Display`, `Keyboard`, terminal-sized `Surface`, and terminal windows. `Display` is the
only component that owns terminal output and screen/cursor control. `Surface` stores and composes drawable elements;
it does not decide what a widget means or how input should be handled. A `Window` is an `ElementDevice` on the
terminal surface: it nests elements on its own content surface, clips them to its area, and composes them above its
own drawing. The window's client-area insets tell the UI where the frame is, so widgets stay inside the content. A framed window
also manages itself with the mouse: its title bar drags it, and its left, right, and bottom borders resize it.

## UI layer

`Ui` binds the terminal to UI roots. A `ui::Window` is both a `jwezel::Window` (the terminal window) and a `Root`
(the UI host); widgets are elements on the terminal window's own content surface, offset by the content origin that
the `ui::Window`'s decoration insets define. A `Root` is a `SurfaceHost`, not a `Container`: widgets attach directly to
its Surface and reach the root through the host. The `ui::Window` draws its frame into the terminal window's own text;
widgets sit above the frame on the same surface. Optional layout containers (`Box`, `Grid`) compute geometry only; they never
host surfaces, provide root context, or participate in widget lifetime. The `ui::Window` translates the terminal
window's focus, geometry, and input events for the widgets attached to its host Surface.

## Event path

Keyboard and mouse input is decoded by `Keyboard` and read by `Terminal`. The terminal routes it to the focused
terminal window, whose `ui::Window` root routes it to the widget at the display position or to the focused widget. A
handler that returns `true` consumes an input event. When input is not consumed, `ui::Window` and widget `Action`s can
trigger shortcuts such as Enter and Escape. Typed widget events are emitted separately for observers of actions such as
a button press, a checkbox toggle, or text acceptance.

A terminal window can be transient to another one: the transient never takes the terminal focus, and while its owner
has the focus the terminal routes input that lands on the transient to it. This is how a popup's terminal window
receives mouse clicks while the `ui::Window` that owns the popup keeps the focus.

## List and menu path

List data is provided through `ListSource<Index>`, a value adapter over a lazy source, vector, function pair, or
runtime interface. `TableSource<Index>` adapts the same way onto rows of cell `Text` values; `TreeTable<Index>`
adds collapsible hierarchy nodes and decorates the first cell text with the hierarchy outline. Header and body
rows are painted through a `TableDelegate` whose owned `ViewPort` is positioned at each row's upper-left corner,
with columns as `jwezel::Surface::Element`s on the delegate's content `Surface`. Default columns are one-line
`TextElement`s with scanned widths; widget/box columns are possible because the delegate view port is a
`SurfaceHost`. `ListView<Index>` owns the scrolling/current/selection mechanics and asks the source only for rows
needed to render or measure it. `ListPopup` is the one-choice view shared by `DropDown` and `Menu`.
`UiStyle::popupPlacement` controls where it opens: `inside` places it in the same `ui::Window` as its control,
clipped to the content area and flipped above the control when there is not enough room below; `window` opens it in
a transient terminal window of its own, above the owner and not clipped by it. The default is `inside`. A `ListBox`
keeps its view visible and handles multi-item selection itself. Single-choice changes use `SelectEvent`, multi-selection deltas use
`SelectionEvent`, and activation is an independent `ActivateEvent`. A menu closes its popup before dispatching the
selected item's weakly referenced `Action`.

`MenuBar` does not draw: it orders application-owned menus and puts them in a `FocusGroup` in the root, which makes
the bar one Tab stop while Left and Right still move between its members. `Menu` extends the popup with hints, check
marks, separators, and submenus; `PopupChoice::openAt()` places a submenu at its item's row, inside the window, and
the parent keeps the input and forwards it to the open child. The keyboard decoder turns the escape character followed
by a letter into `Key::AltA` through `Key::AltZ`, so Alt+letter accelerators work through the ordinary `Action`
shortcut mechanism.

## Styles and serialization

`UiStyle` and `ColorStyle` are constexpr views: glyphs use `string_view` and colors use `frozen` constexpr tables.
`StyleData` (`src/ui/style_data.hh`) owns the same style as JSON-friendly strings, color role data, and a built-in
decoration descriptor; conversion functions copy between the constexpr views and owned data. `StyleSheet`
(`src/ui/style_sheet.hh`) owns a `StyleData`, a runtime `ColorRoleMap`, a built-in decoration, and the resulting
`UiStyle`/`ColorStyle` views; the pimpl keeps view addresses stable across moves. `src/ui/style_json.hh` uses
reflect-cpp to read and write `StyleData`/`StyleSheet` with strict unknown-field and enum-name checks and default
fields for sparse sheets. Frozen tables are only converted for writing; loaded roles live in the owned map so no
`frozen::string` view can dangle. See \ref adr_style_serialization.

## Rendering path

Widgets render `Text` and `Char` cells onto the terminal window's content surface; the `ui::Window`'s frame drawing is
below them. Widget areas are offset from content coordinates by the decoration insets, so a widget at content position
(0, 0) sits just inside the frame. Layout and geometry changes mark the affected regions; the display update mechanism
writes only the necessary terminal changes. Scrollbars are painted by their widget or container into its own canvas
when the content exceeds the viewport; the standalone `ScrollBar` is a regular widget in the same picture. A
`ViewPort` hosts widgets on an offscreen ElementDevice content surface and keeps a content-coordinate text buffer;
its owner crops that buffer and paints only what is current, as `TabView` does for its selected page. This keeps
rendering, terminal control, and application behavior in separate layers.

## Focus path

Widgets attach to a `SurfaceHost` and become root widget entries; `Root` walks widget entries and the
`FocusScope`s attached to them in order. A scope owns a local weak widget order (for example a ViewPort's attached
widgets) and is entered at its first or last member, traversed with next/previous, and left at its boundary before the
root continues; scopes attached to widgets inside another scope nest recursively. `TabView` attaches its scope to
its tab-bar widget, so Tab visits the bar, the selected page's widgets, then the next window widget, while Shift-Tab
reverses the sequence. FocusGroup remains a one-stop group inside a widget or scope order.
