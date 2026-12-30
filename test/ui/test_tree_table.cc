#include "ui/checkbox.hh"
#include "ui/color_style.hh"
#include "ui/decoration.hh"
#include "ui/label.hh"
#include "ui/table.hh"
#include "ui/table_delegate.hh"
#include "ui/table_source.hh"
#include "ui/tree_table.hh"
#include "ui/tree_table_event.hh"
#include "ui/tree_table_source.hh"
#include "ui/ui.hh"
#include "ui/window.hh"

#include <term/geometry.hh>
#include <term/surface.hh>
#include <term/term.hh>
#include <term/text.hh>

#include <cstdio>
#include <doctest/doctest.h>
#include <stdexcept>
#include <string>
#include <tuple>
#include <vector>

using
  jwezel::Char,
  jwezel::Device,
  jwezel::Rectangle,
  jwezel::Terminal,
  jwezel::Text,
  jwezel::Updates,
  jwezel::Vector,
  jwezel::VectorMin,
  jwezel::VectorMax,
  jwezel::Window,
  jwezel::i2,
  jwezel::operator""_C;

namespace {

struct NoFrame: jwezel::ui::Decoration {
  [[nodiscard]] auto insets() const -> jwezel::ui::Insets override {return jwezel::ui::Insets{0, 0, 0, 0};}

  [[nodiscard]] auto draw(
    const Vector &size, jwezel::ui::DecorationState, const Text &, const Char &, const jwezel::ui::ColorStyle &
  ) const -> Text override {
    return Text{jwezel::ui::Untouched, size};
  }
};

constexpr jwezel::ui::ColorRoles<1> noRoles{{"nothing", jwezel::CharAttributes{}}};
constexpr jwezel::ui::ColorStyle plainColors{noRoles};

struct NoopDevice: Device {
  void update(const Updates &) override {}
};

auto send(FILE *input, std::string_view text) -> void {
  REQUIRE_NE(fputs(std::string{text}.c_str(), input), EOF);
  REQUIRE_FALSE(fflush(input));
}

auto treeNodes() -> std::vector<jwezel::ui::TreeTableNode<i2>> {
  using jwezel::ui::TableRow;
  return {
    {TableRow{Text{"Documents"}, Text{"folder"}, true}, {1, 2}},
    {TableRow{Text{"Work"}, Text{"folder"}, true}, {3}},
    {TableRow{Text{"Pictures"}, Text{"folder"}, false}, {}},
    {TableRow{Text{"Report.txt"}, Text{"file"}, true}, {}},
    {TableRow{Text{"Shared"}, Text{"folder"}, false}, {5}},
    {TableRow{Text{"Team"}, Text{"file"}, true}, {}}
  };
}

} // namespace

TEST_CASE("Tree table") {
  const NoFrame noFrame;
  const jwezel::ui::UiStyle noFrameStyle{.decoration = &noFrame};
  char tempFilename[TMP_MAX];
  char outputFilename[TMP_MAX];
  (void)std::tmpnam(tempFilename); //NOLINT(concurrency-mt-unsafe)
  (void)std::tmpnam(outputFilename); //NOLINT(concurrency-mt-unsafe)
  auto *output{std::fopen(outputFilename, "ae")};
  auto *inputWrite{std::fopen(tempFilename, "we")};
  auto *inputRead{std::fopen(tempFilename, "re")};
  REQUIRE(output);
  REQUIRE(inputWrite);
  REQUIRE(inputRead);
  REQUIRE_NE(std::fputs("\x1b[1;1R", inputWrite), EOF);
  REQUIRE_NE(std::fputs("\x1b[1;1R", inputWrite), EOF);
  REQUIRE_NE(std::fputs("\x1b[30;40R", inputWrite), EOF);
  REQUIRE_FALSE(std::fflush(inputWrite));
  Terminal term('.'_C, VectorMin, VectorMin, VectorMax, output->_fileno, inputRead->_fileno);
  jwezel::ui::Ui ui_{term};

  SUBCASE("Tree table source adapters are value views") {
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTableSource<i2> view{nodes};
    CHECK_EQ(view.size(), i2{6});
    CHECK(view.roots() == (std::vector<i2>{0, 4}));
    CHECK(view.children(0) == (std::vector<i2>{1, 2}));
    CHECK(view.children(4) == (std::vector<i2>{5}));
    CHECK(jwezel::ui::tableCell(view.row(0), 0) == Text{"Documents"});
    CHECK(jwezel::ui::tableCell(view[0], 0) == Text{"Documents"});
    CHECK(view.row(0)[2].isBool());

    auto owned{jwezel::ui::TreeTableSource<i2>::owned(nodes)};
    CHECK_EQ(owned.size(), i2{6});
    CHECK(owned.roots() == (std::vector<i2>{0, 4}));

    auto rvalue{jwezel::ui::TreeTableSource<i2>{treeNodes()}};
    CHECK_EQ(rvalue.size(), i2{6});
    CHECK(rvalue.roots() == (std::vector<i2>{0, 4}));

    struct DuckSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<Text, Text> {
        return index == 0? std::tuple<Text, Text>{Text{"Root"}, Text{"folder"}}:
          std::tuple<Text, Text>{Text{"Child"}, Text{"file"}};
      }
      [[nodiscard]] auto roots() const -> std::vector<i2> {return {0};}
      [[nodiscard]] auto children(i2 index) const -> std::vector<i2> {
        return index == 0? std::vector<i2>{1}: std::vector<i2>{};
      }
    };
    const DuckSource duck;
    auto adapted{jwezel::ui::TreeTableSource{duck}};
    CHECK_EQ(adapted.size(), i2{2});
    CHECK(adapted.roots() == (std::vector<i2>{0}));
    CHECK(adapted.children(0) == (std::vector<i2>{1}));
    CHECK_EQ(jwezel::ui::tableCell(adapted.row(1), 0), Text{"Child"});
    CHECK_EQ(jwezel::ui::tableCell(adapted.row(1), 1), Text{"file"});

    struct InterfaceSource: jwezel::ui::TreeTableSourceInterface<i2> {
      [[nodiscard]] auto size() const -> i2 override {return 1;}
      [[nodiscard]] auto row(i2) const -> jwezel::ui::TableRow override {
        return jwezel::ui::TableRow{Text{"Only"}};
      }
      [[nodiscard]] auto roots() const -> std::vector<i2> override {return {0};}
      [[nodiscard]] auto children(i2) const -> std::vector<i2> override {return {};}
    };
    InterfaceSource interface;
    const jwezel::ui::TreeTableSourceInterface<i2> &constInterface{interface};
    auto virtualized{jwezel::ui::TreeTableSource{constInterface}};
    CHECK_EQ(virtualized.size(), i2{1});
    CHECK(virtualized.roots() == (std::vector<i2>{0}));
    CHECK(virtualized.children(0).empty());
    CHECK_EQ(jwezel::ui::tableCell(virtualized.row(0), 0), Text{"Only"});

    auto functions{jwezel::ui::TreeTableSource{
      []() -> i2 {return i2{1};},
      [](i2) -> jwezel::ui::TableRow {return jwezel::ui::TableRow{Text{"Function"}};},
      []() -> std::vector<i2> {return {0};},
      [](i2) -> std::vector<i2> {return {};}
    }};
    CHECK_EQ(functions.size(), i2{1});
    CHECK(functions.roots() == (std::vector<i2>{0}));
    CHECK(functions.children(0).empty());
    CHECK_EQ(jwezel::ui::tableCell(functions.row(0), 0), Text{"Function"});
  }

  SUBCASE("Tree table shows hierarchy outline and visible rows") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}, Text{"On"}}
    };
    CHECK_EQ(table.size(), i2{6});
    CHECK_EQ(table.visibleNode(0), i2{0});
    CHECK_EQ(table.visibleNode(1), i2{1});
    CHECK_EQ(table.visibleNode(2), i2{3});
    CHECK_EQ(table.visibleNode(3), i2{2});
    CHECK_EQ(table.visibleNode(4), i2{4});
    CHECK_EQ(table.visibleNode(5), i2{5});
    CHECK_EQ(table.visibleIndex(3), i2{2});
    CHECK_EQ(table.currentNode(), i2{0});
    CHECK_EQ(jwezel::ui::tableCell(table.row(0), 0), Text{"├─▾ Documents"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(1), 0), Text{"│ ├─▾ Work"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(2), 0), Text{"│ │ └─  Report.txt"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(3), 0), Text{"│ └─  Pictures"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(4), 0), Text{"└─▾ Shared"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(5), 0), Text{"  └─  Team"});
    CHECK_EQ(table.columnWidths().front(), jwezel::Dim{18});
    CHECK(table.row(0)[2].isBool());
    const auto screen{std::string{term.display().text()[Rectangle{0, 0, 40, 10}]}};
    CHECK_NE(screen.find("├─▾ Documents"), std::string::npos);
    CHECK_NE(screen.find("└─▾ Shared"), std::string::npos);
    CHECK_NE(screen.find("[✓]"), std::string::npos);

    CHECK(table.collapse(0));
    CHECK_EQ(table.size(), i2{3});
    CHECK_EQ(table.visibleNode(0), i2{0});
    CHECK_EQ(table.visibleNode(1), i2{4});
    CHECK_EQ(table.visibleNode(2), i2{5});
    CHECK_EQ(table.visibleIndex(3), i2{-1});
    CHECK_EQ(jwezel::ui::tableCell(table.row(0), 0), Text{"├─▸ Documents"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(1), 0), Text{"└─▾ Shared"});
    CHECK(table.expand(0));
    CHECK_EQ(table.size(), i2{6});
    CHECK(table.collapse(1));
    CHECK_EQ(table.size(), i2{5});
    CHECK_EQ(table.visibleIndex(3), i2{-1});
    CHECK_FALSE(table.collapse(3));
  }

  SUBCASE("Tree table preserves the current node across collapse") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}}
    };
    table.select(2);
    CHECK_EQ(table.currentNode(), i2{3});
    CHECK(table.collapse(1));
    CHECK_EQ(table.current(), i2{1});
    CHECK_EQ(table.currentNode(), i2{1});
    CHECK_EQ(table.visibleIndex(3), i2{-1});
    CHECK(table.expand(1));
    CHECK_EQ(table.currentNode(), i2{1});
    CHECK_EQ(table.visibleIndex(3), i2{2});
    nodes[3].cells[0] = Text{"Report.md"};
    table.refresh();
    CHECK_EQ(jwezel::ui::tableCell(table.row(2), 0), Text{"│ │ └─  Report.md"});

    CHECK_FALSE(table.toggle(3));
    CHECK(table.toggle(1));
    CHECK_FALSE(table.expanded(1));
    CHECK_EQ(table.size(), i2{5});
    CHECK(table.toggle(1));
    CHECK(table.expanded(1));
    CHECK_EQ(table.size(), i2{6});

    CHECK(table.collapse(1));
    CHECK_FALSE(table.expanded(1));
    nodes[1].children.clear();
    table.refresh();
    CHECK(table.expanded(1));
    CHECK_EQ(table.size(), i2{6});

    CHECK(table.collapse(0));
    table.source(jwezel::ui::TreeTableSource<i2>{treeNodes()});
    CHECK_EQ(table.size(), i2{6});
    CHECK(table.expanded(0));
    CHECK(table.expanded(1));
    CHECK_EQ(table.visibleIndex(3), i2{2});

    table.select(static_cast<i2>(-1));
    CHECK_EQ(table.current(), i2{-1});
    CHECK(table.collapse(0));
    CHECK_EQ(table.current(), i2{-1});
    CHECK_EQ(table.currentNode(), i2{-1});
    CHECK(table.expand(0));
    CHECK_EQ(table.current(), i2{-1});
  }

  SUBCASE("Tree table keyboard toggles and emits typed events") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}}
    };
    std::vector<i2> selectedNodes;
    std::vector<std::pair<i2, bool>> treeEvents;
    std::vector<Text> treeItems;
    std::vector<Text> selectedItems;
    std::vector<Text> activatedItems;
    table.onSelect(
      [&](const jwezel::ui::Element &, const jwezel::Event &event) {
        selectedNodes.push_back(table.visibleNode(event.as<jwezel::ui::SelectEvent>().index()));
        selectedItems.push_back(event.as<jwezel::ui::SelectEvent>().item());
        return true;
      }
    );
    table.onActivate(
      [&](const jwezel::ui::Element &, const jwezel::Event &event) {
        activatedItems.push_back(event.as<jwezel::ui::ActivateEvent>().item());
        return true;
      }
    );
    table.onTreeEvent(
      [&](const jwezel::ui::Element &, const jwezel::Event &event) {
        const auto &treeEvent{event.as<jwezel::ui::TreeTableEvent>()};
        treeEvents.emplace_back(static_cast<i2>(treeEvent.node()), treeEvent.expanded());
        treeItems.push_back(treeEvent.item());
        return true;
      }
    );
    send(inputWrite, "\x1b[B");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
    CHECK_EQ(table.currentNode(), i2{1});
    REQUIRE_EQ(selectedNodes.size(), 1u);
    CHECK_EQ(selectedNodes.front(), i2{1});
    CHECK_EQ(selectedItems.front(), Text{"Work"});
    send(inputWrite, "\r");
    term.runEvent();
    REQUIRE_EQ(activatedItems.size(), 1u);
    CHECK_EQ(activatedItems.front(), Text{"Work"});

    send(inputWrite, "\x1b[D");
    term.runEvent();
    CHECK_FALSE(table.expanded(1));
    CHECK_EQ(table.size(), i2{5});
    REQUIRE_EQ(treeEvents.size(), 1u);
    CHECK_EQ(treeEvents.front().first, i2{1});
    CHECK_FALSE(treeEvents.front().second);
    CHECK_EQ(treeItems.front(), Text{"Work"});

    send(inputWrite, " ");
    term.runEvent();
    CHECK(table.expanded(1));
    CHECK_EQ(table.size(), i2{6});
    REQUIRE_EQ(treeEvents.size(), 2u);
    CHECK(treeEvents.back().second);
    CHECK_EQ(treeItems.back(), Text{"Work"});

    send(inputWrite, "\x1b[D");
    term.runEvent();
    CHECK_FALSE(table.expanded(1));
    send(inputWrite, "\x1b[D");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    CHECK_EQ(table.currentNode(), i2{0});

    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
    CHECK_EQ(table.currentNode(), i2{1});

    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK(table.expanded(1));
    CHECK_EQ(table.size(), i2{6});

    const auto eventCount{treeEvents.size()};
    CHECK(table.collapse(1));
    CHECK(table.expand(1));
    CHECK_EQ(treeEvents.size(), eventCount);
  }

  SUBCASE("Tree table mouse prefix toggles a branch") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}}
    };
    send(inputWrite, "\x1b[<0;1;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;2m");
    term.runEvent();
    CHECK_FALSE(table.expanded(0));
    CHECK_EQ(table.size(), i2{3});
    CHECK_EQ(table.current(), i2{0});
    CHECK_EQ(table.currentNode(), i2{0});

    send(inputWrite, "\x1b[<0;1;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;2m");
    term.runEvent();
    CHECK(table.expanded(0));
    CHECK_EQ(table.size(), i2{6});

    // Clicking a leaf's prefix falls through to normal row selection.
    send(inputWrite, "\x1b[<0;2;4M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;2;4m");
    term.runEvent();
    CHECK_EQ(table.current(), i2{2});
    CHECK_EQ(table.currentNode(), i2{3});
    CHECK(table.expanded(0));

    // Clicking the row body selects without toggling the branch.
    send(inputWrite, "\x1b[<0;10;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;10;2m");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    CHECK_EQ(table.currentNode(), i2{0});
    CHECK(table.expanded(0));
  }

  SUBCASE("Tree table supports row format widgets and explicit widths") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TableDelegate delegate{w1, 3, {}, ' '_C};
    jwezel::ui::Label label{delegate.viewPort(), Rectangle{0, 0, 1, 1}, Text{}, ' '_C};
    delegate.rowFormat({{0, &label}});
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      delegate,
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}, Text{"On"}},
      std::vector<jwezel::Dim>{18, 6, 3},
      ' '_C
    };
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{18, 6, 3}));
    CHECK(table.delegate().rendersCellText(0));
    CHECK_EQ(label.content(), Text{"  └─  Team"});
    const auto screen{std::string{term.display().text()[Rectangle{0, 0, 40, 10}]}};
    CHECK_NE(screen.find("├─▾ Documents"), std::string::npos);

    // A click inside column 0 but past the outline selects Work without toggling it.
    send(inputWrite, "\x1b[<0;15;3M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;15;3m");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
    CHECK(table.expanded(1));
  }

  SUBCASE("Tree table paints the table background across the tree column") {
    auto w1{
      jwezel::ui::Window(
        ui_, Char{' ', jwezel::RgbNone, jwezel::RgbGray9}, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors,
        &noFrameStyle
      )
    };
    const std::vector<jwezel::ui::TreeTableNode<i2>> nodes{
      {jwezel::ui::TableRow{Text{"Documents"}, Text{"folder"}}, {1}},
      {jwezel::ui::TableRow{Text{"Work"}, Text{"folder"}}, {}}
    };
    const Char tableBackground{' ', jwezel::RgbNone, jwezel::RgbGreen};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 30, 8},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}},
      std::vector<jwezel::Dim>{14, 8},
      tableBackground
    };
    table.select(-1);
    const auto &display{term.display().text()};
    CHECK_EQ(display[Vector{0, 1}].attributes.bg, jwezel::RgbGreen);
    CHECK_EQ(display[Vector{13, 1}].attributes.bg, jwezel::RgbGreen);
    CHECK_EQ(display[Vector{15, 1}].attributes.bg, jwezel::RgbGreen);
    CHECK_EQ(display[Vector{23, 1}].attributes.bg, jwezel::RgbGreen);
  }

  SUBCASE("Tree table preserves styled first cells when decorating") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TreeTableNode<i2>> nodes{
      {jwezel::ui::TableRow{Text{"Styled", jwezel::CharAttributes{jwezel::RgbRed}}}, {}}
    };
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 30, 8},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}}
    };
    const auto styledCell{table.row(0)[0].text()};
    CHECK_EQ(styledCell.width(), jwezel::Dim{10});
    CHECK_EQ(std::string{styledCell}, std::string{"└─  Styled\n"});
    CHECK(styledCell[Vector{0, 0}].attributes.fg == jwezel::RgbRed);
    CHECK(styledCell[Vector{4, 0}].attributes.fg == jwezel::RgbRed);
  }

  SUBCASE("Tree table suppresses outline hotspots when a column widget replaces text") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TreeTableNode<i2>> nodes{
      {jwezel::ui::TableRow{Text{"Parent"}}, {1}},
      {jwezel::ui::TableRow{Text{"Child"}}, {}}
    };
    jwezel::ui::TableDelegate delegate{w1, 1, {}, ' '_C};
    jwezel::ui::Checkbox marker{delegate.viewPort(), Rectangle{0, 0, 1, 1}, Text{}, false, ' '_C};
    delegate.rowFormat({{0, &marker}});
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 30, 8},
      jwezel::ui::TreeTableSource<i2>{nodes},
      delegate,
      jwezel::ui::TableRow{Text{"Node"}},
      {},
      ' '_C
    };
    CHECK_FALSE(table.delegate().rendersCellText(0));
    const auto screen{std::string{term.display().text()[Rectangle{0, 0, 30, 8}]}};
    CHECK_EQ(screen.find("├"), std::string::npos);
    CHECK_EQ(screen.find("└"), std::string::npos);
    send(inputWrite, "\x1b[<0;1;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;2m");
    term.runEvent();
    CHECK(table.expanded(0));
    CHECK_EQ(table.size(), i2{2});
    CHECK_EQ(table.current(), i2{0});
  }

  SUBCASE("Tree table keeps checkbox behavior in a boolean first column") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TreeTableNode<i2>> nodes{
      {jwezel::ui::TableRow{true, Text{"Parent"}}, {1}},
      {jwezel::ui::TableRow{false, Text{"Child"}}, {}}
    };
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 30, 8},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"On"}, Text{"Name"}}
    };
    CHECK(table.row(0)[0].isBool());
    CHECK(table.row(0)[0].boolean());
    CHECK_EQ(jwezel::ui::tableCell(table.row(0), 1), Text{"Parent"});
    CHECK_EQ(table.size(), i2{2});
    CHECK(table.expanded(0));
    const auto screen{std::string{term.display().text()[Rectangle{0, 0, 30, 8}]}};
    CHECK_EQ(screen.find("├"), std::string::npos);
    CHECK_EQ(screen.find("└"), std::string::npos);
    CHECK(screen.find("[✓]") != std::string::npos);

    send(inputWrite, "\x1b[<0;1;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;2m");
    term.runEvent();
    CHECK(table.expanded(0));
    CHECK_EQ(table.size(), i2{2});
    CHECK_EQ(table.current(), i2{0});
    CHECK_EQ(table.currentNode(), i2{0});
    CHECK(table.row(0)[0].boolean());
  }

  SUBCASE("Tree table restyles hierarchy glyphs and resizes columns") {
    auto compactStyle{noFrameStyle};
    compactStyle.tree = jwezel::ui::TreeGlyphs{"+", "+", "|", " ", ">", "v", " "};
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &compactStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 10},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}}
    };
    CHECK_EQ(jwezel::ui::tableCell(table.row(0), 0), Text{"+>Documents"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(1), 0), Text{"|+>Work"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(2), 0), Text{"||+ Report.txt"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(5), 0), Text{" + Team"});
    CHECK_EQ(table.columnWidths().front(), jwezel::Dim{14});

    w1.style(&noFrameStyle);
    table.restyle();
    CHECK_EQ(jwezel::ui::tableCell(table.row(0), 0), Text{"├─▾ Documents"});
    CHECK_EQ(jwezel::ui::tableCell(table.row(2), 0), Text{"│ │ └─  Report.txt"});
    CHECK_EQ(table.columnWidths().front(), jwezel::Dim{18});
  }

  SUBCASE("Tree table keeps visible-row navigation and leaf keys") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const auto nodes{treeNodes()};
    jwezel::ui::TreeTable table{
      w1,
      Rectangle{0, 0, 40, 4},
      jwezel::ui::TreeTableSource<i2>{nodes},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}}
    };
    CHECK(table.hasScrollBar());
    CHECK(table.collapse(1));
    CHECK_EQ(table.size(), i2{5});

    send(inputWrite, "\x1b[F");
    term.runEvent();
    CHECK_EQ(table.current(), i2{4});
    CHECK_EQ(table.currentNode(), i2{5});
    send(inputWrite, "\x1b[H");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    CHECK_EQ(table.currentNode(), i2{0});
    send(inputWrite, "\x1b[6~");
    term.runEvent();
    CHECK_EQ(table.current(), i2{3});
    CHECK_EQ(table.currentNode(), i2{4});
    send(inputWrite, "\x1b[5~");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    send(inputWrite, "\x1b[B");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});

    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK(table.expanded(1));
    CHECK_EQ(table.current(), i2{1});
    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK_EQ(table.current(), i2{2});
    CHECK_EQ(table.currentNode(), i2{3});
    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK_EQ(table.current(), i2{2});
    CHECK_EQ(table.currentNode(), i2{3});
    send(inputWrite, "\x1b[D");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
    CHECK_EQ(table.currentNode(), i2{1});
    send(inputWrite, "\x1b[A");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    send(inputWrite, "\x1b[B");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
  }

  SUBCASE("Tree table rejects malformed hierarchy sources") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 45, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto makeTree = [&w1](jwezel::ui::TreeTableSource<i2> source) {
      jwezel::ui::TreeTable table{
        w1,
        Rectangle{0, 0, 30, 8},
        std::move(source),
        jwezel::ui::TableRow{Text{"Name"}}
      };
    };
    auto cyclic{jwezel::ui::TreeTableSource<i2>{
      []() -> i2 {return 2;},
      [](i2) -> jwezel::ui::TableRow {return jwezel::ui::TableRow{Text{"N"}};},
      []() -> std::vector<i2> {return {0};},
      [](i2 index) -> std::vector<i2> {
        return index == 0? std::vector<i2>{1}: std::vector<i2>{0};
      }
    }};
    CHECK_THROWS_AS(makeTree(cyclic), std::logic_error);
    auto repeated{jwezel::ui::TreeTableSource<i2>{
      []() -> i2 {return 2;},
      [](i2) -> jwezel::ui::TableRow {return jwezel::ui::TableRow{Text{"N"}};},
      []() -> std::vector<i2> {return {0};},
      [](i2 index) -> std::vector<i2> {
        return index == 0? std::vector<i2>{1, 1}: std::vector<i2>{};
      }
    }};
    CHECK_THROWS_AS(makeTree(repeated), std::logic_error);
    auto outOfRange{jwezel::ui::TreeTableSource<i2>{
      []() -> i2 {return 2;},
      [](i2) -> jwezel::ui::TableRow {return jwezel::ui::TableRow{Text{"N"}};},
      []() -> std::vector<i2> {return {0};},
      [](i2) -> std::vector<i2> {return {2};}
    }};
    CHECK_THROWS_AS(makeTree(outOfRange), std::out_of_range);
    const std::vector<jwezel::ui::TreeTableNode<i2>> cyclicNodes{
      {jwezel::ui::TableRow{Text{"A"}}, {1}},
      {jwezel::ui::TableRow{Text{"B"}}, {0}}
    };
    jwezel::ui::TreeTableSource<i2> cyclicVector{cyclicNodes};
    CHECK_THROWS_AS((void)cyclicVector.roots(), std::logic_error);
    CHECK_THROWS_AS(makeTree(cyclicVector), std::logic_error);
  }
}
