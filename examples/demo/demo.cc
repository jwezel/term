///
/// Demo of the UI library
///
/// A main window with a menu bar, a text area and an event log, and a modal widget showcase window with tabs for
/// every widget category.
/// It is a show case: look at the TODO(feature) notes for what a real application would miss.
///
/// Keys: Tab / Shift-Tab move the focus, Ctrl-N opens the widget showcase, Alt+F / Alt+V / Alt+H or F10 open the
/// menus, Esc closes popups and the showcase, Ctrl-C quits.
/// The mouse works as well: click to focus, click a menu entry, drag from the menu to an entry and let go.
///
/// Like the other examples, the demo draws where the cursor is, scrolls the terminal if there is not enough room below
/// it, and leaves the screen to the shell afterwards. With --fullscreen it uses the alternate screen instead.

// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers)

#include <ext_ui/list_editor.hh>
#include <term/display.hh>
#include <term/event.hh>
#include <term/geometry.hh>
#include <term/keyboard.hh>
#include <term/term.hh>
#include <term/text.hh>
#include <ui/action.hh>
#include <ui/box.hh>
#include <ui/button.hh>
#include <ui/button_group.hh>
#include <ui/checkbox.hh>
#include <ui/color_style.hh>
#include <ui/drop_down.hh>
#include <ui/frame.hh>
#include <ui/grid.hh>
#include <ui/group_box.hh>
#include <ui/horizontal_box.hh>
#include <ui/label.hh>
#include <ui/line_edit.hh>
#include <ui/list_box.hh>
#include <ui/menu.hh>
#include <ui/menu_bar.hh>
#include <ui/radio_button.hh>
#include <ui/scroll_bar.hh>
#include <ui/tab_view.hh>
#include <ui/table.hh>
#include <ui/table_source.hh>
#include <ui/tree_table.hh>
#include <ui/tree_table_event.hh>
#include <ui/tree_table_source.hh>
#include <ui/text_area.hh>
#include <ui/ui.hh>
#include <ui/vertical_box.hh>
#include <ui/window.hh>

#include <algorithm>
#include <deque>
#include <exception>
#include <format>
#include <functional>
#include <iostream>
#include <optional>
#include <string>
#include <string_view>
#include <tuple>
#include <utility>
#include <vector>

using
  jwezel::Char,
  jwezel::CharAttributes,
  jwezel::Dim,
  jwezel::Event,
  jwezel::Key,
  jwezel::i1,
  jwezel::i2,
  jwezel::Rectangle,
  jwezel::Rgb,
  jwezel::RgbBlack,
  jwezel::RgbBlue2,
  jwezel::RgbBlue4,
  jwezel::RgbBlue5,
  jwezel::RgbBlue6,
  jwezel::RgbBlue7,
  jwezel::RgbCyan7,
  jwezel::RgbGray1,
  jwezel::RgbGray4,
  jwezel::RgbGray6,
  jwezel::RgbGray7,
  jwezel::RgbGray8,
  jwezel::RgbGray9,
  jwezel::RgbNone,
  jwezel::RectangleDefault,
  jwezel::RgbWhite,
  jwezel::RgbYellow,
  jwezel::Terminal,
  jwezel::Text,
  jwezel::Vector,
  jwezel::VectorMax,
  jwezel::VectorMin,
  jwezel::bold,
  jwezel::toDim,
  jwezel::ui::Action,
  jwezel::ui::BorderStyle,
  jwezel::ui::BoxLayout,
  jwezel::ui::Button,
  jwezel::ui::ButtonGroup,
  jwezel::ui::Checkbox,
  jwezel::ui::Container,
  jwezel::ui::ContentAlignment,
  jwezel::ui::ColorRoles,
  jwezel::ui::ColorStyle,
  jwezel::ui::DropDown,
  jwezel::ui::Element,
  jwezel::ui::FocusPolicy,
  jwezel::ui::Frame,
  jwezel::ui::Grid,
  jwezel::ui::GridLayout,
  jwezel::ui::GridOrder,
  jwezel::ui::GroupBox,
  jwezel::ui::HorizontalBox,
  jwezel::ui::InheritBackground,
  jwezel::ui::ItemSelectionStyle,
  jwezel::ui::LayoutSize,
  jwezel::ui::LayoutAlign,
  jwezel::ui::Label,
  jwezel::ui::LineEdit,
  jwezel::ui::ListBox,
  jwezel::ui::ListEditor,
  jwezel::ui::ListEditorEvent,
  jwezel::ui::ListSource,
  jwezel::ui::Menu,
  jwezel::ui::MenuBar,
  jwezel::ui::MenuItem,
  jwezel::ui::Orientation,
  jwezel::ui::RadioButton,
  jwezel::ui::ScrollBar,
  jwezel::ui::ScrollOrientation,
  jwezel::ui::SelectEvent,
  jwezel::ui::SelectionEvent,
  jwezel::ui::SelectionMode,
  jwezel::ui::SurfaceHost,
  jwezel::ui::Table,
  jwezel::ui::TableDelegate,
  jwezel::ui::TableRow,
  jwezel::ui::TableSource,
  jwezel::ui::TabView,
  jwezel::ui::TextArea,
  jwezel::ui::ToggleEvent,
  jwezel::ui::TreeTable,
  jwezel::ui::TreeTableEvent,
  jwezel::ui::TreeTableNode,
  jwezel::ui::TreeTableSource,
  jwezel::ui::Ui,
  jwezel::ui::UiStyle,
  jwezel::ui::VerticalBox,
  jwezel::ui::ViewPort,
  jwezel::ui::Widget,
  jwezel::ui::Window;

namespace {

//~Colors~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~
// A color style is a constant table of named roles. What a role does not say is taken from what is there: the
// window background shines through wherever a role has no background.

// Dark blue main window
constexpr ColorRoles<28> mainRoles{
  {"frame", CharAttributes{RgbGray6}},
  {"frame.active", CharAttributes{RgbCyan7}},
  {"frame.inactive", CharAttributes{RgbGray4}},
  {"title", CharAttributes{RgbGray8}},
  {"title.active", CharAttributes{RgbYellow, RgbNone, bold}},
  {"title.inactive", CharAttributes{RgbGray6}},
  {"label", CharAttributes{RgbGray9}},
  {"button", CharAttributes{RgbBlack, RgbGray7}},
  {"button.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"checkbox", CharAttributes{RgbBlack, RgbGray7}},
  {"checkbox.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"radio", CharAttributes{RgbBlack, RgbGray7}},
  {"radio.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"input", CharAttributes{RgbWhite, RgbBlue4}},
  {"input.focus", CharAttributes{RgbWhite, RgbBlue6}},
  {"dropdown", CharAttributes{RgbBlack, RgbGray7}},
  {"dropdown.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"menu", CharAttributes{RgbBlack, RgbGray7}},
  {"menu.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"popup", CharAttributes{RgbBlack, RgbGray8}},
  {"popup.highlight", CharAttributes{RgbWhite, RgbBlue7, bold}},
  {"list", CharAttributes{RgbWhite, RgbBlue2}},
  {"table.header", CharAttributes{RgbWhite, RgbBlue4, bold}},
  {"list.focus", CharAttributes{RgbWhite, RgbBlue2}},
  {"list.selected", CharAttributes{RgbBlack, RgbCyan7, bold}},
  {"list.current", CharAttributes{RgbWhite, RgbBlue7, bold}},
  {"list.current.selected", CharAttributes{RgbBlack, RgbYellow, bold}},
  {"list.disabled", CharAttributes{RgbGray6}},
};
constexpr ColorStyle mainColors{mainRoles};

// Light dialog; it only has to name what is different from the main window, but it is a different table
constexpr Rgb pale{0.88, 0.93, 1.0};
constexpr ColorRoles<29> dialogRoles{
  {"frame", CharAttributes{RgbBlue5}},
  {"frame.inactive", CharAttributes{RgbGray4}},
  {"title", CharAttributes{RgbBlack, RgbNone, bold}},
  {"title.inactive", CharAttributes{RgbGray6}},
  {"label", CharAttributes{RgbBlack}},
  {"button", CharAttributes{RgbWhite, RgbBlue5}},
  {"button.focus", CharAttributes{RgbWhite, RgbBlue7}},
  {"checkbox", CharAttributes{RgbWhite, RgbBlue5}},
  {"checkbox.focus", CharAttributes{RgbWhite, RgbBlue7}},
  {"radio", CharAttributes{RgbWhite, RgbBlue5}},
  {"radio.focus", CharAttributes{RgbWhite, RgbBlue7}},
  {"input", CharAttributes{RgbBlack, RgbWhite}},
  {"input.focus", CharAttributes{RgbBlack, pale}},
  {"dropdown", CharAttributes{RgbWhite, RgbBlue5}},
  {"dropdown.focus", CharAttributes{RgbWhite, RgbBlue7}},
  {"popup", CharAttributes{RgbBlack, RgbGray9}},
  {"popup.highlight", CharAttributes{RgbWhite, RgbBlue7, bold}},
  {"menu", CharAttributes{RgbBlack, RgbGray7}},
  {"menu.focus", CharAttributes{RgbBlack, RgbCyan7}},
  {"list", CharAttributes{RgbBlack, RgbWhite}},
  {"table.header", CharAttributes{RgbBlack, RgbGray7, bold}},
  {"list.focus", CharAttributes{RgbBlack, pale}},
  {"list.selected", CharAttributes{RgbWhite, RgbBlue5}},
  {"list.current", CharAttributes{RgbWhite, RgbBlue7, bold}},
  {"list.current.selected", CharAttributes{RgbBlack, RgbYellow, bold}},
  {"list.disabled", CharAttributes{RgbGray4}},
  {"tab", CharAttributes{RgbWhite, RgbBlue5}},
  {"tab.focus", CharAttributes{RgbWhite, RgbBlue7}},
  {"tab.active", CharAttributes{RgbWhite, RgbBlue6}},
};
constexpr ColorStyle dialogColors{dialogRoles};

// A buddy label's punctuation is shared by the whole demo rather than included in each caption.
constexpr UiStyle demoStyle{.labelSuffix = ":"};

const Char desktopBackground{' ', RgbNone, RgbGray1};
const Char mainBackground{' ', RgbNone, RgbBlue2};
const Char dialogBackground{' ', RgbNone, RgbGray9};

//~Pages~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

using Log = std::function<void(std::string)>;

/// A page status label that also reports its text to the demo event log
struct StatusLine {
  StatusLine(SurfaceHost &host, const Rectangle &area, Log log, std::string text):
  label_{host, area, Text{text}},
  log_{std::move(log)}
  {}

  void set(const std::string &text) {
    label_.content(Text{text});
    log_(text);
  }

  Label label_;
  Log log_;
};

struct ShowcaseRow {
  Text name;
  int age;
  bool active;
};

struct ShowcaseTableSource {
  const std::vector<ShowcaseRow> &rows;

  [[nodiscard]] auto size() const -> jwezel::i2 {
    return static_cast<jwezel::i2>(rows.size());
  }

  [[nodiscard]] auto row(jwezel::i2 index) const -> std::tuple<Text, int, bool> {
    const auto &item{rows[static_cast<std::size_t>(index)]};
    return std::tuple<Text, int, bool>{item.name, item.age, item.active};
  }
};

struct BasicsPage {
  BasicsPage(SurfaceHost &host, Log log):
  left_{host, Rectangle{1, 0, 20, 1}, Text{"Left"}},
  center_{host, Rectangle{21, 0, 41, 1}, Text{"Center"}},
  right_{host, Rectangle{42, 0, 62, 1}, Text{"Right"}},
  multiline_{host, Rectangle{1, 1, 20, 3}, Text{"Multi\nline"}},
  buttonRow_{
    host,
    Rectangle{1, 4, 62, 5},
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::fit, LayoutSize::fit, LayoutSize::fit},
      .alignments = {},
      .spacing = 1,
      .padding = 0
    }
  },
  one_{host, Text{"One"}},
  two_{host, Text{"Two"}},
  wide_{host, Text{"Wider"}},
  checkboxRow_{
    host, Rectangle{1, 6, 62, 7},
    BoxLayout{.weights = {}, .sizes = {LayoutSize::fit, LayoutSize::fit}, .alignments = {}, .spacing = 1, .padding = 0}
  },
  checked_{host, Text{"Checked"}, true},
  unchecked_{host, Text{"Unchecked"}, false},
  radioRow_{
    host, Rectangle{1, 8, 62, 9},
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::fit, LayoutSize::fit, LayoutSize::fit, LayoutSize::fit},
      .alignments = {},
      .spacing = 1,
      .padding = 0
    }
  },
  radioOne_{host, Text{"Alpha"}, true},
  radioTwo_{host, Text{"Beta"}, false},
  radioThree_{host, Text{"Gamma"}, false},
  standalone_{host, Text{"Standalone"}, false},
  radioGroup_{},
  status_{host, Rectangle{1, 10, 62, 12}, std::move(log), "Events appear here"}
  {
    left_.horizontalAlignment(ContentAlignment::begin);
    center_.horizontalAlignment(ContentAlignment::center);
    right_.horizontalAlignment(ContentAlignment::end);
    multiline_.verticalAlignment(ContentAlignment::center);
    buttonRow_.add(one_);
    buttonRow_.add(two_);
    buttonRow_.add(wide_);
    one_.onPress([this](const Element &, const Event &) {status_.set("Button: One"); return true;});
    two_.onPress([this](const Element &, const Event &) {status_.set("Button: Two"); return true;});
    wide_.onPress([this](const Element &, const Event &) {status_.set("Button: Wider"); return true;});
    checkboxRow_.add(checked_);
    checkboxRow_.add(unchecked_);
    watchCheckbox(checked_, "Checked");
    watchCheckbox(unchecked_, "Unchecked");
    radioRow_.add(radioOne_);
    radioRow_.add(radioTwo_);
    radioRow_.add(radioThree_);
    radioRow_.add(standalone_);
    radioGroup_.add(radioOne_);
    radioGroup_.add(radioTwo_);
    radioGroup_.add(radioThree_);
    watchRadio(radioOne_, "Alpha");
    watchRadio(radioTwo_, "Beta");
    watchRadio(radioThree_, "Gamma");
    standalone_.onToggle(
      [this](const Element &, const Event &event) {
        status_.set(std::format("Radio Standalone: {}", event.as<ToggleEvent>().checked()? "on": "off"));
        return true;
      }
    );
  }

  void watchCheckbox(Checkbox &checkbox, std::string caption) {
    checkbox.onToggle(
      [this, caption = std::move(caption)](const Element &, const Event &event) {
        status_.set(std::format("Checkbox {}: {}", caption, event.as<ToggleEvent>().checked()? "on": "off"));
        return true;
      }
    );
  }

  void watchRadio(RadioButton &radio, std::string caption) {
    radio.onToggle(
      [this, caption = std::move(caption)](const Element &, const Event &event) {
        if (event.as<ToggleEvent>().checked()) {
          status_.set(std::format("Radio: {}", caption));
        }
        return true;
      }
    );
  }

  Label left_;
  Label center_;
  Label right_;
  Label multiline_;
  HorizontalBox buttonRow_;
  Button one_;
  Button two_;
  Button wide_;
  HorizontalBox checkboxRow_;
  Checkbox checked_;
  Checkbox unchecked_;
  HorizontalBox radioRow_;
  RadioButton radioOne_;
  RadioButton radioTwo_;
  RadioButton radioThree_;
  RadioButton standalone_;
  ButtonGroup radioGroup_;
  StatusLine status_;
};

struct InputPage {
  InputPage(SurfaceHost &host, Log log):
  shortLabel_{host, Rectangle{1, 0, 13, 1}, Text{"Short"}},
  shortInput_{host, Rectangle{14, 0, 45, 1}, "Ada Lovelace"},
  longLabel_{host, Rectangle{1, 1, 13, 2}, Text{"Long"}},
  longInput_{
    host,
    Rectangle{14, 1, 45, 2},
    "This line is deliberately wider than its edit box so it scrolls horizontally."
  },
  emptyLabel_{host, Rectangle{1, 2, 13, 3}, Text{"Empty"}},
  emptyInput_{host, Rectangle{14, 2, 45, 3}, ""},
  notesLabel_{host, Rectangle{1, 3, 13, 4}, Text{"Notes"}},
  notes_{
    host,
    Rectangle{14, 3, 63, 9},
    "This text area is deliberately wider and taller than its box.\n"
    "Its second line is long enough to need a horizontal scrollbar beside the vertical one.\n"
    "Line three\n"
    "Line four\n"
    "Line five\n"
    "Line six\n"
    "Line seven\n"
  },
  chooseLabel_{host, Rectangle{1, 9, 13, 10}, Text{"Pick"}},
  choose_{
    host,
    Rectangle{14, 9, 38, 10},
    std::vector<Text>{Text{"One"}, Text{"Two"}, Text{"Three"}, Text{"Four"}},
    jwezel::ui::ListIndex{1}
  },
  captionLabel_{host, Rectangle{1, 10, 13, 11}, Text{"Caption"}},
  captionChoice_{
    host,
    Rectangle{14, 10, 38, 11},
    std::vector<Text>{Text{"Alpha"}, Text{"Beta"}, Text{"Gamma"}},
    jwezel::ui::ListIndex{0}
  },
  status_{host, Rectangle{1, 12, 62, 14}, std::move(log), "Events appear here"}
  {
    const auto link{[](Label &label, Widget &input) {
      label.buddy(input);
      label.verticalAlignment(ContentAlignment::center);
    }};
    link(shortLabel_, shortInput_);
    link(longLabel_, longInput_);
    link(emptyLabel_, emptyInput_);
    link(notesLabel_, notes_);
    link(chooseLabel_, choose_);
    link(captionLabel_, captionChoice_);
    captionChoice_.caption(Text{"Pick one"});
    choose_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("DropDown picked #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
    captionChoice_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("Caption DropDown picked #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
  }

  Label shortLabel_;
  LineEdit shortInput_;
  Label longLabel_;
  LineEdit longInput_;
  Label emptyLabel_;
  LineEdit emptyInput_;
  Label notesLabel_;
  TextArea notes_;
  Label chooseLabel_;
  DropDown choose_;
  Label captionLabel_;
  DropDown captionChoice_;
  StatusLine status_;
};

struct ChoicesPage {
  ChoicesPage(SurfaceHost &host, Log log):
  singleLabel_{host, Rectangle{1, 0, 31, 1}, Text{"Single (caret, disabled row)"}},
  multipleLabel_{host, Rectangle{33, 0, 63, 1}, Text{"Multiple (highlight)"}},
  single_{
    host,
    Rectangle{1, 1, 31, 7},
    ListSource<i1>{std::vector<Text>{
      Text{"One"}, Text{"Two"}, Text{"Three"}, Text{"Four"}, Text{"Five"}, Text{"Six"}, Text{"Seven"}
    }},
    SelectionMode::single
  },
  multiple_{
    host,
    Rectangle{33, 1, 63, 7},
    ListSource<i1>{std::vector<Text>{
      Text{"Red"}, Text{"Green"}, Text{"Blue"}, Text{"Cyan"}, Text{"Yellow"}, Text{"Magenta"}, Text{"Black"}
    }},
    SelectionMode::multiple
  },
  editorRow_{
    host, Rectangle{1, 8, 63, 20},
    BoxLayout{.weights = {}, .sizes = {LayoutSize::stretch}, .alignments = {}, .spacing = 0, .padding = 0}
  },
  editor_{
    host,
    std::vector<Text>{Text{"Kind"}, Text{"Curious"}, Text{"Punctual"}, Text{"Patient"}},
    std::vector<Text>{Text{"Kind"}}
  },
  status_{host, Rectangle{1, 7, 63, 8}, std::move(log), "List selection and ListEditor events appear here"}
  {
    single_.itemSelectionStyle(ItemSelectionStyle::caret);
    single_.itemEnabled([](i1 index) {return index != i1{2};});
    single_.select(i1{1});
    multiple_.itemEnabled([](i1 index) {return index != i1{3};});
    multiple_.select(i1{0});
    multiple_.addSelection(i1{2});
    single_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("ListBox single: #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
    multiple_.onSelection(
      [this](const Element &, const Event &event) {
        const auto &selection{event.as<SelectionEvent>()};
        status_.set(std::format(
          "ListBox multiple: {} #{}",
          selection.selected()? "selected": "deselected",
          selection.index()
        ));
        return true;
      }
    );
    editorRow_.add(editor_);
    editor_.onChange(
      [this](const Element &, const Event &event) {
        const auto &change{event.as<ListEditorEvent>()};
        status_.set(std::format(
          "ListEditor {}: {} choices",
          change.change() == ListEditorEvent::Change::choices? "choices": "selection",
          change.choices().size()
        ));
        return true;
      }
    );
  }

  Label singleLabel_;
  Label multipleLabel_;
  ListBox<i1> single_;
  ListBox<i1> multiple_;
  HorizontalBox editorRow_;
  jwezel::ui::ListEditor editor_;
  StatusLine status_;
};

struct DataPage {
  DataPage(SurfaceHost &host, Log log):
  rows_{
    {Text{"Ada"}, 36, true},
    {Text{"Grace"}, 85, false},
    {Text{"Linus"}, 55, true},
    {Text{"Margaret"}, 90, true},
    {Text{"Donald"}, 88, false},
    {Text{"Barbara"}, 79, true},
    {Text{"Ken"}, 81, true},
    {Text{"Edsger"}, 82, false},
  },
  source_{rows_},
  tableLabel_{host, Rectangle{1, 0, 34, 1}, Text{"Typed table"}},
  table_{
    host,
    Rectangle{1, 1, 34, 9},
    TableSource<jwezel::i2>{source_},
    TableRow{Text{"Name"}, Text{"Age"}, Text{"On"}}
  },
  rows2_{
    {Text{"Ada"}, true},
    {Text{"Grace"}, false},
  },
  table2Label_{host, Rectangle{37, 0, 63, 1}, Text{"Row format map"}},
  delegate_{host, 2, {}, Char{' '}},
  override_{delegate_.viewPort(), Rectangle{0, 0, 1, 1}, Text{"on"}, false, Char{' '}},
  table2_{
    host,
    Rectangle{37, 1, 63, 6},
    TableSource<jwezel::i2>{rows2_},
    delegate_,
    TableRow{Text{"Who"}, Text{"On"}}
  },
  status_{host, Rectangle{1, 9, 63, 10}, log, "Table events appear here"},
  scrollLabel_{host, Rectangle{1, 10, 30, 11}, Text{"ScrollBars"}},
  vbar_{host, Rectangle{2, 11, 3, 19}, ScrollOrientation::vertical},
  hbar_{host, Rectangle{7, 15, 38, 16}, ScrollOrientation::horizontal},
  scrollStatus_{host, Rectangle{7, 11, 38, 14}, std::move(log), "vertical 0 · horizontal 0"}
  {
    table2_.rowFormat({{1, &override_}});
    table_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("Table row #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
    table2_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("Row format table row #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
    vbar_.set(40, 8, 0);
    hbar_.set(40, 10, 0);
    vbar_.onScroll(
      [this](const Element &, const Event &) {
        updateScrollStatus();
        return true;
      }
    );
    hbar_.onScroll(
      [this](const Element &, const Event &) {
        updateScrollStatus();
        return true;
      }
    );
  }

  void updateScrollStatus() {
    scrollStatus_.set(std::format("vertical {} · horizontal {}", vbar_.offset(), hbar_.offset()));
  }

  // rows_ and rows2_ must outlive the tables; delegate_ must outlive override_ and table2_
  std::vector<ShowcaseRow> rows_;
  ShowcaseTableSource source_;
  Label tableLabel_;
  Table<jwezel::i2> table_;
  std::vector<TableRow> rows2_;
  Label table2Label_;
  TableDelegate delegate_;
  Checkbox override_;
  Table<jwezel::i2> table2_;
  StatusLine status_;
  Label scrollLabel_;
  ScrollBar vbar_;
  ScrollBar hbar_;
  StatusLine scrollStatus_;
};

struct TreePage {
  TreePage(SurfaceHost &host, Log log):
  nodes_{
    {TableRow{Text{"Documents"}, Text{"folder"}, true}, {1, 2}},
    {TableRow{Text{"Work"}, Text{"folder"}, true}, {3}},
    {TableRow{Text{"Pictures"}, Text{"folder"}, false}, {}},
    {TableRow{Text{"Report.txt"}, Text{"file"}, true}, {}},
    {TableRow{Text{"Shared"}, Text{"folder"}, false}, {5}},
    {TableRow{Text{"Team"}, Text{"file"}, true}, {}}
  },
  title_{host, Rectangle{1, 0, 63, 1}, Text{"Collapsible hierarchy"}},
  table_{
    host,
    Rectangle{1, 1, 63, 10},
    TreeTableSource<i2>{nodes_},
    TableRow{Text{"Name"}, Text{"Kind"}, Text{"On"}}
  },
  status_{host, Rectangle{1, 10, 63, 11}, std::move(log), "Tree events appear here"},
  hint_{host, Rectangle{1, 11, 63, 12}, Text{"Left/Right or Space toggles · Click the outline"}}
  {
    table_.onSelect(
      [this](const Element &, const Event &event) {
        status_.set(std::format("Tree row #{}", event.as<SelectEvent>().index()));
        return true;
      }
    );
    table_.onTreeEvent(
      [this](const Element &, const Event &event) {
        const auto &treeEvent{event.as<TreeTableEvent>()};
        status_.set(std::format(
          "{} node #{}",
          treeEvent.expanded()? "Expanded": "Collapsed",
          treeEvent.node()
        ));
        return true;
      }
    );
  }

  // nodes_ must outlive the tree table
  std::vector<TreeTableNode<i2>> nodes_;
  Label title_;
  TreeTable<i2> table_;
  StatusLine status_;
  Label hint_;
};

struct LayoutPage {
  LayoutPage(SurfaceHost &host):
  heavy_{host, Rectangle{1, 0, 20, 4}, InheritBackground, BorderStyle{2, 0, false}, Text{"Heavy"}},
  dashed_{host, Rectangle{22, 0, 41, 4}, InheritBackground, BorderStyle{1, 1, false}, Text{"Dashed"}},
  rounded_{host, Rectangle{43, 0, 62, 4}, InheritBackground, BorderStyle{1, 0, true}, Text{"Rounded"}},
  heavyLabel_{host, Rectangle{2, 1, 19, 2}, Text{"Frame border"}},
  dashedLabel_{host, Rectangle{23, 1, 40, 2}, Text{"Frame border"}},
  roundedLabel_{host, Rectangle{44, 1, 61, 2}, Text{"Frame border"}},
  groupA_{
    host,
    Rectangle{1, 4, 31, 10},
    Text{"GroupBox"},
    BoxLayout{.weights = {}, .sizes = {LayoutSize::fit, LayoutSize::fit}, .alignments = {}, .spacing = 0, .padding = 0},
    Orientation::vertical
  },
  groupALabel_{host, Text{"Vertical layout"}},
  groupACheck_{host, Text{"Nested checkbox"}, true},
  groupB_{
    host,
    Rectangle{33, 4, 63, 10},
    Text{"Horizontal"},
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::fit, LayoutSize::fit},
      .alignments = {},
      .spacing = 1,
      .padding = 0
    },
    Orientation::horizontal
  },
  groupBLabel_{host, Text{"GroupBox"}},
  groupBCheck_{host, Text{"Children"}, false},
  gridA_{
    host,
    Rectangle{1, 11, 31, 17},
    GridLayout{
      .columns = 2,
      .columnWeights = {1., 2.},
      .rowWeights = {},
      .columnSpacing = 1,
      .rowSpacing = 0,
      .padding = 0,
      .order = GridOrder::rowMajor
    }
  },
  gridA1Label_{host, Text{"A1"}},
  gridA2Label_{host, Text{"A2"}},
  gridA3Label_{host, Text{"A3"}},
  gridA4Label_{host, Text{"A4"}},
  gridB_{
    host,
    Rectangle{33, 11, 63, 17},
    GridLayout{
      .columns = 2,
      .columnWeights = {},
      .rowWeights = {},
      .columnSpacing = 1,
      .rowSpacing = 0,
      .padding = 0,
      .order = GridOrder::columnMajor
    }
  },
  gridB1Label_{host, Text{"B1"}},
  gridB2Label_{host, Text{"B2"}},
  gridB3Label_{host, Text{"B3"}},
  gridB4Label_{host, Text{"B4"}},
  alignRow_{
    host,
    Rectangle{1, 18, 63, 20},
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::fit, LayoutSize::stretch, LayoutSize::fit},
      .alignments = {LayoutAlign::begin, LayoutAlign::center, LayoutAlign::end},
      .spacing = 1,
      .padding = 0
    }
  },
  alignFirst_{host, Text{"fit"}},
  alignStretch_{host, Text{"stretch"}},
  alignLast_{host, Text{"end"}}
  {
    heavy_.titlePadding(1);
    dashed_.titlePadding(1);
    rounded_.titlePadding(1);
    for (auto *label: {&heavyLabel_, &dashedLabel_, &roundedLabel_}) {
      label->verticalAlignment(ContentAlignment::center);
    }
    groupA_.add(groupALabel_);
    groupA_.add(groupACheck_);
    groupB_.add(groupBLabel_);
    groupB_.add(groupBCheck_);
    for (auto *label: {
      &gridA1Label_, &gridA2Label_, &gridA3Label_, &gridA4Label_,
      &gridB1Label_, &gridB2Label_, &gridB3Label_, &gridB4Label_
    }) {
      label->horizontalAlignment(ContentAlignment::center);
      label->verticalAlignment(ContentAlignment::center);
    }
    gridA_.add(gridA1Label_);
    gridA_.add(gridA2Label_);
    gridA_.add(gridA3Label_);
    gridA_.add(gridA4Label_);
    gridB_.add(gridB1Label_);
    gridB_.add(gridB2Label_);
    gridB_.add(gridB3Label_);
    gridB_.add(gridB4Label_);
    alignRow_.add(alignFirst_);
    alignRow_.add(alignStretch_);
    alignRow_.add(alignLast_);
  }

  Frame heavy_;
  Frame dashed_;
  Frame rounded_;
  Label heavyLabel_;
  Label dashedLabel_;
  Label roundedLabel_;
  GroupBox groupA_;
  Label groupALabel_;
  Checkbox groupACheck_;
  GroupBox groupB_;
  Label groupBLabel_;
  Checkbox groupBCheck_;
  Grid gridA_;
  Label gridA1Label_;
  Label gridA2Label_;
  Label gridA3Label_;
  Label gridA4Label_;
  Grid gridB_;
  Label gridB1Label_;
  Label gridB2Label_;
  Label gridB3Label_;
  Label gridB4Label_;
  HorizontalBox alignRow_;
  Label alignFirst_;
  Label alignStretch_;
  Label alignLast_;
};

struct MenusPage {
  MenusPage(SurfaceHost &host, Log log):
  title_{host, Rectangle{1, 0, 62, 1}, Text{"MenuBar, Menu, and MenuItem variants"}},
  status_{host, Rectangle{1, 2, 62, 3}, std::move(log), "Choose a menu item to see its event"},
  hint_{host, Rectangle{1, 4, 62, 5}, Text{"F10 bar  ·  Alt+A opens  ·  Left/Right moves"}},
  openAction_{[this] {status_.set("Menu: Open");}},
  toggleAction_{
    [this] {
      const auto checked{not actionsMenu_.checked(1)};
      actionsMenu_.checked(1, checked);
      status_.set(checked? "Menu: marks checked": "Menu: marks cleared");
    }
  },
  disabledAction_{[this] {status_.set("Menu: disabled action triggered");}},
  subAction_{[this] {status_.set("Menu: submenu action");}},
  moreAction_{[this] {status_.set("Menu: More info");}},
  subMenu_{host, Rectangle{0, 0, 0, 0}, std::vector<MenuItem>{{Text{"Sub item"}, &subAction_}}},
  actionsMenu_{
    host,
    Rectangle{1, 1, 12, 2},
    std::vector<MenuItem>{
      {Text{"Open"}, &openAction_, Text{"Hint"}},
      {Text{"Marks"}, &toggleAction_, {}, nullptr, true},
      MenuItem::rule(),
      {Text{"Disabled"}, &disabledAction_, Text{"off"}},
      MenuItem::withSubmenu(Text{"Submenu"}, subMenu_),
    }
  },
  moreMenu_{host, Rectangle{12, 1, 24, 2}, std::vector<MenuItem>{{Text{"Info"}, &moreAction_}}},
  menuBar_{std::vector<Menu *>{&actionsMenu_, &moreMenu_}}
  {
    disabledAction_.enabled(false);
    subMenu_.focusPolicy(FocusPolicy::none);
    actionsMenu_.caption(Text{"Actions"});
    moreMenu_.caption(Text{"More"});
    menuBar_.arrange(Rectangle{1, 1, 60, 2});
    menuBar_.accelerate(Key::F10);
    menuBar_.mnemonic(actionsMenu_, Key::AltA);
  }

  Label title_;
  StatusLine status_;
  Label hint_;
  Action openAction_;
  Action toggleAction_;
  Action disabledAction_;
  Action subAction_;
  Action moreAction_;
  Menu subMenu_;
  Menu actionsMenu_;
  Menu moreMenu_;
  MenuBar menuBar_;
};

/// A modal window with one tab per widget category
///
/// The page widgets are declared after `tabs_`, so they are destroyed before it. `done` must not destroy the window
/// synchronously; callers post the reset, as the demo does.
struct ShowcaseWindow {
  static constexpr Dim width{66};
  static constexpr Dim height{24};

  ShowcaseWindow(
    Ui &ui,
    const Vector &position,
    const ColorStyle *colors,
    const UiStyle *style,
    Log log,
    std::function<void()> done
  ):
  window_{
    ui, dialogBackground,
    Rectangle{position, Vector{toDim(position.x() + width), toDim(position.y() + height)}},
    Text{" Widget showcase "}, nullptr, colors, style
  },
  body_{
    window_, RectangleDefault,
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::stretch, LayoutSize::fit},
      .alignments = {},
      .spacing = 0,
      .padding = 0
    }
  },
  tabs_{window_},
  basics_{tabs_.add(Text{"Basics"}), log},
  input_{tabs_.add(Text{"Input"}), log},
  choices_{tabs_.add(Text{"Choices"}), log},
  data_{tabs_.add(Text{"Data"}), log},
  tree_{tabs_.add(Text{"Tree"}), log},
  layout_{tabs_.add(Text{"Layout"})},
  menus_{tabs_.add(Text{"Menus"}), std::move(log)},
  footer_{
    window_, RectangleDefault,
    BoxLayout{
      .weights = {},
      .sizes = {LayoutSize::stretch, LayoutSize::fit},
      .alignments = {},
      .spacing = 1,
      .padding = 0
    }
  },
  hint_{window_, Text{"Tab moves · Left/Right tabs · Esc closes", RgbGray4}},
  close_{window_, Text{"Close"}},
  closeAction_{[done] {done();}, {Key::Escape, '\x03'}}
  {
    body_.add(tabs_);
    footer_.add(hint_);
    footer_.add(close_);
    body_.add(footer_);
    window_.add(closeAction_);
    close_.add(closeAction_);
    tabs_.select(0);
    window_.focus(&tabs_);
  }

  ShowcaseWindow(const ShowcaseWindow &) = delete;

  ShowcaseWindow(ShowcaseWindow &&) = delete;

  auto operator=(const ShowcaseWindow &) -> ShowcaseWindow & = delete;

  auto operator=(ShowcaseWindow &&) -> ShowcaseWindow & = delete;

  ~ShowcaseWindow() = default;

  [[nodiscard]] auto window() -> Window & {return window_;}

  Window window_;
  VerticalBox body_;
  TabView tabs_;
  BasicsPage basics_;
  InputPage input_;
  ChoicesPage choices_;
  DataPage data_;
  TreePage tree_;
  LayoutPage layout_;
  MenusPage menus_;
  HorizontalBox footer_;
  Label hint_;
  Button close_;
  Action closeAction_;
};
//~Notice~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

/// A small modal message, used by the Help menu for its keys and its About box.
struct Notice {
  Notice(
    Ui &ui,
    const Rectangle &area,
    const Text &title,
    const Text &message,
    const ColorStyle *colors,
    const UiStyle *style,
    const std::function<void()> &done
  ):
  window_{ui, dialogBackground, area, title, nullptr, colors, style},
  message_{window_, Rectangle{2, 1, toDim(area.width() - 4), toDim(area.height() - 2)}, message},
  close_{[done] {done();}, {Key::Escape, Key::Enter, '\x03'}}
  {
    window_.add(close_);
    window_.modal(true);
    message_.verticalAlignment(ContentAlignment::center);
  }

  [[nodiscard]] auto window() -> Window & {return window_;}

  private:
  Window window_;
  Label message_;
  Action close_;
};

//~Demo~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~~

///
/// The demo application: a main window with a menu
struct Demo {
  static constexpr Dim width{64};
  static constexpr Dim height{20};
  static constexpr Dim margin{3};

  explicit Demo(Terminal &terminal):
  terminal_{terminal},
  ui_{terminal},
  window_{
    ui_, mainBackground, Rectangle{margin, 1, static_cast<Dim>(margin + width), static_cast<Dim>(1 + height)},
    Text{" jwezel UI demo "}, nullptr, &mainColors, &demoStyle
  },
  openShowcase_{[this] {openShowcase();}, {'\x0e'}}, // Ctrl-N
  toggleColorsAction_{[this] {toggleColors();}, {'\x14'}}, // Ctrl-T
  exit_{[this] {quit();}, {'\x11'}}, // Ctrl-Q
  quit_{[this] {quit();}, {'\x03'}}, // Ctrl-C comes as a key, the terminal is in raw mode
  keysAction_{
    [this] {
      openNotice(
        Text{" Keys "},
        Text{
          "Tab moves the focus\n"
          "Ctrl-N opens the widget showcase\n"
          "Space or Down opens a menu\n"
          "Alt+F, Alt+V, Alt+H open a menu\n"
          "F10 focuses the menu bar\n"
          "Esc closes popups and windows\n"
          "Menu items work by their shown shortcut\n"
          "Ctrl-C quits"
        }
      );
    },
    {Key::F1}
  },
  aboutAction_{
    [this] {
      openNotice(
        Text{" About "},
        Text{"jwezel UI demo\nA value-owned terminal UI library\nC++23  ·  " __DATE__}
      );
    }
  },
  fileMenu_{
    window_, Rectangle{2, 1, 10, 2},
    std::vector<MenuItem>{
      {Text{"Widget showcase..."}, &openShowcase_},
      MenuItem::rule(),
      {Text{"Exit"}, &exit_}
    }
  },
  viewMenu_{
    window_, Rectangle{13, 1, 20, 2},
    std::vector<MenuItem>{{Text{"Colors"}, &toggleColorsAction_, {}, nullptr, true}}
  },
  helpMenu_{
    window_, Rectangle{22, 1, 30, 2},
    std::vector<MenuItem>{
      {Text{"Keys..."}, &keysAction_},
      {Text{"About..."}, &aboutAction_}
    }
  },
  menuBar_{std::vector<Menu *>{&fileMenu_, &viewMenu_, &helpMenu_}},
  title_{window_, Rectangle{29, 1, 62, 2}, Text{"Everything is a widget"}},
  notesLabel_{window_, Rectangle{2, 3, 62, 4}, Text{"Notes"}},
  notes_{
    window_, Rectangle{2, 4, 62, 10},
    "This is a text area.\nType, move with the arrow keys,\nor click to put the cursor somewhere."
  },
  eventsLabel_{window_, Rectangle{2, 11, 62, 12}, Text{"Events"}},
  events_{window_, Rectangle{2, 12, 62, 17}, Text{}},
  hint_{window_, Rectangle{2, 18, 62, 19}, Text{"Tab: next  Ctrl-N: showcase  Alt+F/V/H: menus  Esc: close"}}
  {
    window_.add(quit_); // Tab and Shift-Tab go from the menu to the notes and back, without anybody saying so
    window_.focus(&fileMenu_);
    fileMenu_.caption(Text{"File"}); // a menu shows what it is called, not what was chosen from it
    viewMenu_.caption(Text{"View"});
    helpMenu_.caption(Text{"Help"});
    menuBar_.mnemonic(fileMenu_, Key::AltF);
    menuBar_.mnemonic(viewMenu_, Key::AltV);
    menuBar_.mnemonic(helpMenu_, Key::AltH);
    menuBar_.accelerate(Key::F10);
    menuBar_.arrange(Rectangle{2, 1, 34, 2});
    viewMenu_.checked(0, true);
    log("started");
  }

  Demo(const Demo &) = delete;

  Demo(Demo &&) = delete;

  auto operator=(const Demo &) -> Demo & = delete;

  auto operator=(Demo &&) -> Demo & = delete;

  ~Demo() = default;

  void run() {
    ui_.run();
  }

  private:
  void log(const std::string &line) {
    lines_.push_back(line);
    while (lines_.size() > 5) {
      lines_.pop_front();
    }
    std::string joined;
    for (const auto &item: lines_) {
      joined += (joined.empty()? "": "\n") + item;
    }
    events_.content(Text{joined});
  }

  void quit() {
    ui_.post([this] {ui_.stop();});
  }

  void openNotice(const Text &title, const Text &message) {
    if (notice_) {
      return;
    }
    constexpr Dim noticeWidth{50};
    const auto area{window_.area()};
    const auto noticeHeight{toDim(message.height() + 4)};
    const Vector position{
      static_cast<Dim>(area.x1() + (width - noticeWidth) / 2),
      static_cast<Dim>(area.y1() + (height - noticeHeight) / 2)
    };
    notice_.emplace(
      ui_,
      Rectangle{position, Vector{toDim(position.x() + noticeWidth), toDim(position.y() + noticeHeight)}},
      title,
      message,
      colored_? &dialogColors: nullptr,
      &demoStyle,
      [this] {
        ui_.post([this] {
          notice_.reset();
          terminal_.focus(&window_);
        });
      }
    );
    log("notice: opened");
  }

  void openShowcase() {
    if (showcase_) {
      log("showcase: already open");
      return;
    }
    const auto area{window_.area()};
    const Vector position{
      static_cast<Dim>(area.x1() + (width - ShowcaseWindow::width) / 2),
      std::max(Dim{0}, static_cast<Dim>(area.y1() + (height - ShowcaseWindow::height) / 2))
    };
    showcase_.emplace(
      ui_,
      position,
      colored_? &dialogColors: nullptr,
      &demoStyle,
      [this](std::string message) {log(message);},
      [this] {
        ui_.post([this] {
          showcase_.reset();
          terminal_.focus(&window_);
        });
      }
    );
    showcase_->window().modal(true);
    log("showcase: opened");
  }

  void toggleColors() {
    colored_ = not colored_;
    viewMenu_.checked(0, colored_);
    window_.colors(colored_? &mainColors: nullptr);
    if (showcase_) {
      showcase_->window().colors(colored_? &dialogColors: nullptr);
    }
    log(colored_? "colors: demo theme": "colors: default style");
  }

  Terminal &terminal_;
  Ui ui_;
  Window window_;
  Action openShowcase_;
  Action toggleColorsAction_;
  Action exit_;
  Action quit_;
  Action keysAction_;
  Action aboutAction_;
  Menu fileMenu_;
  Menu viewMenu_;
  Menu helpMenu_;
  MenuBar menuBar_;
  Label title_;
  Label notesLabel_;
  TextArea notes_;
  Label eventsLabel_;
  Label events_;
  Label hint_;
  std::deque<std::string> lines_;
  bool colored_{true};
  std::optional<ShowcaseWindow> showcase_;
  std::optional<Notice> notice_;
};

} // namespace

auto main(int argc, char *argv[]) -> int {
  try {
    const auto fullscreen{argc > 1 and std::string_view{argv[1]} == "--fullscreen"};
    Terminal terminal{
      desktopBackground,
      VectorMin,
      VectorMin,
      VectorMax,
      1,
      0,
      true,
      false,
      fullscreen? jwezel::Display::Screen::alternate: jwezel::Display::Screen::main
    };
    terminal.display().mouseMode(jwezel::Display::MouseMode::anything);
    const auto needed{
      Vector{Demo::width + 2 * Demo::margin, std::max(static_cast<Dim>(Demo::height + 2), ShowcaseWindow::height)}
    };
    if (terminal.display().maxSize().x() < needed.x() or terminal.display().maxSize().y() < needed.y()) {
      throw std::runtime_error(std::format("The terminal needs to be at least {} x {}", needed.x(), needed.y()));
    }
    Demo demo{terminal};
    demo.run();
  } catch (const std::exception &error) {
    std::cerr << "Error: " << error.what() << '\n';
    return 1;
  }
  return 0;
}

// NOLINTEND(cppcoreguidelines-avoid-magic-numbers)