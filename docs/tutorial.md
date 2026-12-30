@page tutorial Tutorial

This tutorial starts with a complete, compiled program, then explains how to extend it. The source is
`examples/quick_start/quick_start.cc`; the README contains the same complete program and a screenshot.

## 1. Build and run

After installing dependencies and configuring the build as described in the [README Usage section](../README.md#usage),
build and run the example:

```sh
meson compile -C build quick_start
./build/quick_start
```

The program creates a `jwezel::Terminal`, wraps it in `jwezel::ui::Ui`, and creates a window with a label and a button.
The button receives focus. Its `onPress()` handler stops the UI loop; Enter or a mouse click can press it. The label
is passive and does not take focus.

The terminal, UI, window, and widgets are all local objects. Their declaration order is deliberate: the children are
destroyed before the window and the terminal they use.

@image html quick_start.png "The quick-start window running in a terminal"

## 2. Let a layout assign areas

Explicit rectangles are convenient for the first screen, but boxes make a UI adapt to a changing window size. A
vertical box arranges children from top to bottom; a horizontal box arranges them from left to right. To replace the
quick-start label and button, include `ui/line_edit.hh` and `ui/vertical_box.hh`, then use this block inside the same
`main()` after `window` has been created:

```cpp
#include <ui/line_edit.hh>
#include <ui/vertical_box.hh>

jwezel::ui::VerticalBox column{
  window,
  jwezel::Rectangle{2, 2, 38, 9},
  jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit}, .spacing = 1}
};
jwezel::ui::Label heading{column, jwezel::Text{"Contacts"}};
jwezel::ui::LineEdit search{column};
jwezel::ui::Button add{column, jwezel::Text{"Add"}};
add.onPress([&ui](const jwezel::ui::Element &, const jwezel::Event &) {
  ui.stop();
  return true;
});
```

The heading requests its preferred size; the line edit and button stretch to share the remaining height. Passing
`jwezel::RectangleDefault` as a widget's area explicitly requests parent-managed sizing.

By default children stretch to fill their slice. Add `LayoutSize::fit` to `BoxLayout::sizes` to size a child along the
box's main axis to its `preferredSize()`. `BoxLayout::alignments` controls its cross-axis placement. See
`jwezel::ui::BoxLayout`, `jwezel::ui::LayoutSize`, and `jwezel::ui::LayoutAlign` in the API reference.

## 3. Handle widget events and actions

Widgets expose typed event helpers such as `Button::onPress`, `DropDown::onSelect`, `Checkbox::onToggle`, and
`TextInput::onAccept`. General event handlers use the same `(const Element &, const Event &)` signature and can
inspect the typed event with `event.as<YourEvent>()`.

A checkbox is a focusable field with its own caption; Space, Enter, or a click toggles it and `onToggle()` reports the
new state:

```cpp
#include <ui/checkbox.hh>

jwezel::ui::Checkbox active{window, jwezel::Text{"Active"}, true};
active.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &event) {
  const auto checked{event.as<jwezel::ui::ToggleEvent>().checked()};
  (void)checked;
  return true;
});
```

Radio buttons use the same caption and input contract, with a `ButtonGroup` coordinating exclusivity and one Tab
stop. The application still owns the buttons and can place them in any layout box:

```cpp
#include <ui/button_group.hh>
#include <ui/radio_button.hh>

jwezel::ui::ButtonGroup contact{};
jwezel::ui::RadioButton byEmail{window, jwezel::Text{"Email"}};
jwezel::ui::RadioButton byPhone{window, jwezel::Text{"Phone"}};
contact.add(byEmail);
contact.add(byPhone);
contact.select(byEmail);
```

A group box reuses `Frame` for its titled border and arranges child widgets inside it:

```cpp
#include <ui/group_box.hh>

jwezel::ui::GroupBox contactDetails{window, jwezel::Text{"Contact"}, jwezel::ui::BoxLayout{.spacing = 1}};
jwezel::ui::Label email{window, jwezel::Text{"Email"}};
contactDetails.add(email);
```

Use an `Action` when an operation should have both a visible control and a keyboard shortcut. Add the same action to
the button and its window, or use a window action for default Enter / Escape behavior. An action is a value that must
outlive every host to which it is registered.

## 4. Show lazy data in a list box

A list source can be a small type with a `size()` and an `operator[]`; the size's signed return type selects the index
width. Here the rows are generated on demand, and `i1` is sufficient for at most 127 entries:

```cpp
#include <ui/list_box.hh>

struct ContactSource {
  const std::vector<Person> &people;
  auto size() const -> jwezel::i1 {return static_cast<jwezel::i1>(people.size());}
  auto operator[](jwezel::i1 index) const -> jwezel::Text {
    return jwezel::Text{people[static_cast<std::size_t>(index)].name};
  }
};

ContactSource source{people};
jwezel::ui::ListBox<jwezel::i1> contacts{
  window, area, jwezel::ui::ListSource{source}
};
```

This is a multi-select list by default. Use `onSelection()` for per-item additions/removals and query
`contacts.selection()` for the complete set. In `SelectionMode::single`, listen with `onSelect()` instead: a
`SelectEvent` is a one-choice replacement, whereas a `SelectionEvent` is one delta in a multi-selection. See
[`SelectEvent` versus `SelectionEvent`](\ref concepts) and the [source concepts](\ref concepts).

## 5. Use actions for menus

Menu items keep weak references to `Action`s, so declare each action before the menu and keep it alive for the menu's
lifetime. A chosen item closes the popup before invoking the action:

```cpp
#include <ui/menu.hh>

jwezel::ui::Action save{[&] { saveDocument(); }};
jwezel::ui::Action quit{[&] { ui.stop(); }};
jwezel::ui::Menu menu{
  window,
  {{jwezel::Text{"Save"}, &save}, {jwezel::Text{"Quit"}, &quit}}
};
```

An action that is disabled, or a null action, is shown as unavailable and skipped during navigation. Unlike a
drop-down, choosing a menu item triggers its action rather than emitting `SelectEvent`.

Items can also show a hint, a check mark, a rule, or open a submenu:

```cpp
#include <ui/menu_bar.hh>

jwezel::ui::Menu submenu{window, {{jwezel::Text{"Open"}, &openList}}};
jwezel::ui::Menu file{
  window,
  {
    {jwezel::Text{"Save"}, &save, jwezel::Text{"Ctrl-S"}},
    jwezel::ui::MenuItem::rule(),
    jwezel::ui::MenuItem::withSubmenu(jwezel::Text{"Contacts"}, submenu),
    {jwezel::Text{"Quit"}, &quit}
  }
};
jwezel::ui::Menu view{window, {{jwezel::Text{"Colors"}, &toggleColors, {}, nullptr, true}}};
jwezel::ui::MenuBar bar{{&file, &view}};
file.caption(jwezel::Text{"File"});
view.caption(jwezel::Text{"View"});
bar.arrange(jwezel::Rectangle{2, 1, 24, 2});
bar.accelerate(jwezel::Key::F10);
bar.mnemonic(file, jwezel::Key::AltF);
```

The bar is one Tab stop. Left and Right move between its menus, Down opens one, and Escape closes it. Alt+letter opens
the menu it is given to. An item's action shortcuts are registered with the window and shown as hints, so for example
`Action quit{..., {'\x11'}}` (Ctrl-Q) works whether the menu is open or not. A menu bar, its menus, and a submenu are plain values: the application declares them and
keeps them alive; the bar holds weak references.

## 6. Keep application data in the application

Widgets edit and display input; they are not the application's data model. Read a `LineEdit` with `contents()`, or use
`TextArea` with a `TextBuffer` for multi-line documents. Copy values into your own record type when the application
accepts them. This keeps validation, persistence, and domain behavior independent of rendering.

For a larger working example, build `demo` and run `./build/demo`. It includes an action-backed menu bar, a lazy contact
list with a deliberately narrow index type, a detailed person-and-address dialog, a text area, focus traversal, and an
event log.

\example quick_start.cc
