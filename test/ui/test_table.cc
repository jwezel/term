#include "ui/box.hh"
#include "ui/checkbox.hh"
#include "ui/color_style.hh"
#include "ui/decoration.hh"
#include "ui/label.hh"
#include "ui/table.hh"
#include "ui/table_delegate.hh"
#include "ui/table_source.hh"
#include "ui/ui.hh"
#include "ui/window.hh"

#include <term/geometry.hh>
#include <term/surface.hh>
#include <term/term.hh>
#include <term/text.hh>
#include <term/window.hh>

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <doctest/doctest.h>
#include <string>
#include <tuple>
#include <vector>

using
  jwezel::Char,
  jwezel::Device,
  jwezel::Rectangle,
  jwezel::Surface,
  jwezel::Terminal,
  jwezel::Text,
  jwezel::Updates,
  jwezel::Vector,
  jwezel::VectorMax,
  jwezel::VectorMin,
  jwezel::Window,
  jwezel::i1,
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

} // namespace

TEST_CASE("Table") {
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

  SUBCASE("Table source adapters are lazy and index-typed") {
    const std::vector<jwezel::ui::TableRow> rows{{Text{"Ada"}, Text{"42"}}, {Text{"Grace"}, Text{"7"}}};
    auto view{jwezel::ui::TableSource<i2>{rows}};
    CHECK_EQ(view.size(), i2{2});
    CHECK(view.row(0) == (jwezel::ui::TableRow{Text{"Ada"}, Text{"42"}}));
    CHECK(view[1] == (jwezel::ui::TableRow{Text{"Grace"}, Text{"7"}}));
    CHECK(jwezel::ui::tableCell(rows[0], 0) == Text{"Ada"});
    CHECK(jwezel::ui::tableCell(rows[0], 2) == Text{});

    auto owned{jwezel::ui::TableSource<i1>::owned(rows)};
    CHECK_EQ(owned.size(), i1{2});
    CHECK(owned.row(1) == (jwezel::ui::TableRow{Text{"Grace"}, Text{"7"}}));

    struct DuckSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::vector<Text> {
        return index == 0? std::vector<Text>{Text{"A"}, Text{"1"}}: std::vector<Text>{Text{"B"}};
      }
    };
    const DuckSource duck;
    auto adapted{jwezel::ui::TableSource{duck}};
    CHECK_EQ(adapted.size(), i2{2});
    CHECK(adapted.row(1) == (jwezel::ui::TableRow{Text{"B"}}));

    struct InterfaceSource: jwezel::ui::TableSourceInterface<i2> {
      [[nodiscard]] auto size() const -> i2 override {return 1;}
      [[nodiscard]] auto row(i2) const -> jwezel::ui::TableRow override {
        return jwezel::ui::TableRow{Text{"C"}, Text{"3"}};
      }
    };
    InterfaceSource interface;
    const jwezel::ui::TableSourceInterface<i2> &constInterface{interface};
    auto virtualized{jwezel::ui::TableSource{constInterface}};
    CHECK_EQ(virtualized.size(), i2{1});
    CHECK(virtualized.row(0) == (jwezel::ui::TableRow{Text{"C"}, Text{"3"}}));

    auto functions{jwezel::ui::TableSource{
      [] { return i1{1}; },
      [](i1) { return jwezel::ui::TableRow{Text{"D"}}; }
    }};
    CHECK_EQ(functions.size(), i1{1});
    CHECK(functions.row(0) == (jwezel::ui::TableRow{Text{"D"}}));

    auto tupleFunctions{jwezel::ui::TableSource{
      [] { return i1{1}; },
      [](i1) { return std::tuple<int, bool>{7, true}; }
    }};
    CHECK_EQ(tupleFunctions.size(), i1{1});
    const auto tupleRow{tupleFunctions.row(0)};
    CHECK_EQ(tupleRow.size(), 2u);
    CHECK_EQ(tableCell(tupleRow, 0), Text{"7"});
    CHECK(tupleRow[1].isBool());
    CHECK_EQ(tupleRow[1].boolean(), true);

    struct TypedSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<int, bool> {
        return index == 0? std::tuple<int, bool>{42, true}: std::tuple<int, bool>{-7, false};
      }
    };
    const TypedSource typedSource;
    auto typed{jwezel::ui::TableSource{typedSource}};
    CHECK_EQ(typed.row(0).size(), 2u);
    CHECK(not typed.row(0)[0].isBool());
    CHECK(typed.row(0)[1].isBool());
    CHECK_EQ(typed.row(0)[1].boolean(), true);
    CHECK_EQ(tableCell(typed.row(0), 0), Text{"42"});
    CHECK_EQ(tableCell(typed.row(0), 1), Text{"true"});
    CHECK_EQ(tableCell(typed.row(1), 0), Text{"-7"});
    CHECK_EQ(tableCell(typed.row(1), 1), Text{"false"});
  }

  SUBCASE("Table renders an int column and a bool column with Checkbox by default") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    struct TypedSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<int, bool> {
        return index == 0? std::tuple<int, bool>{42, true}: std::tuple<int, bool>{-7, false};
      }
    };
    const TypedSource source;
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 4},
      jwezel::ui::TableSource{source},
      jwezel::ui::TableRow{Text{"#"}, Text{"On"}}
    };
    CHECK_EQ(table.columnCount(), 2);
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{2, 3}));
    CHECK_EQ(table.rowHeight(), 1);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 6, 1}]}, std::string{"#  On \n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 6, 2}]}, std::string{"42 [✓]\n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 2, 6, 3}]}, std::string{"-7 [ ]\n"});
  }

  SUBCASE("Table row format map overrides the default Checkbox column") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    struct TypedSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<int, bool> {
        return index == 0? std::tuple<int, bool>{42, true}: std::tuple<int, bool>{-7, false};
      }
    };
    const TypedSource source;
    jwezel::ui::TableDelegate delegate{w1, 2, {}, ' '_C};
    jwezel::ui::Checkbox flag{delegate.viewPort(), Rectangle{0, 0, 1, 1}, Text{"?"}, false, ' '_C};
    delegate.rowFormat({{1, &flag}});
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 4},
      jwezel::ui::TableSource{source},
      delegate,
      jwezel::ui::TableRow{},
      {},
      ' '_C
    };
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{2, 5}));
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 8, 1}]}, std::string{"42 [✓] ?\n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 8, 2}]}, std::string{"-7 [ ] ?\n"});
  }

  SUBCASE("Table row format accepts a Label override after construction") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    struct TypedSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<int, bool> {
        return index == 0? std::tuple<int, bool>{42, true}: std::tuple<int, bool>{-7, false};
      }
    };
    const TypedSource source;
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 4},
      jwezel::ui::TableSource{source}
    };
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{2, 3}));
    jwezel::ui::Label flag{table.delegate().viewPort(), Rectangle{0, 0, 1, 1}, Text{}, ' '_C};
    table.rowFormat({{1, &flag}});
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{2, 5}));
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 8, 1}]}, std::string{"42 true \n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 8, 2}]}, std::string{"-7 false\n"});
  }

  SUBCASE("Table row format sizes rows to the maximum column values") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    struct MultiSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::tuple<Text, bool> {
        return index == 0? std::tuple<Text, bool>{Text{"AB\nCD"}, true}:
          std::tuple<Text, bool>{Text{"X"}, false};
      }
    };
    const MultiSource source;
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 6},
      jwezel::ui::TableSource{source}
    };
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{2, 3}));
    CHECK_EQ(table.rowHeight(), 2);
    CHECK_EQ(table.preferredSize(), (Vector{6, 4}));
  }

  SUBCASE("Table header stands out and ignores row format widgets") {
    constexpr jwezel::ui::ColorRoles<2> tableRoles{
      {"table.header", jwezel::CharAttributes{jwezel::RgbYellow, jwezel::RgbBlue4, jwezel::bold}},
      {"list", jwezel::CharAttributes{jwezel::RgbWhite, jwezel::RgbMagenta}}
    };
    const jwezel::ui::ColorStyle tableColors{tableRoles};
    const Char windowBackground{' ', jwezel::RgbNone, jwezel::RgbGray9};
    auto w1{
      jwezel::ui::Window(ui_, windowBackground, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &tableColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{{Text{"Ada"}, true}, {Text{"Grace"}, false}};
    jwezel::ui::TableDelegate delegate{w1, 2, {}, Char{' '}};
    jwezel::ui::Checkbox flag{delegate.viewPort(), Rectangle{0, 0, 1, 1}, Text{"on"}, false, Char{' '}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{rows},
      delegate,
      jwezel::ui::TableRow{Text{"Who"}, Text{"On"}}
    };
    table.rowFormat({{1, &flag}});
    table.select(-1);
    CHECK_EQ(jwezel::ui::defaultColorStyle()[jwezel::ui::tableHeaderRole].attr, jwezel::bold);
    const auto &display{term.display().text()};
    const auto headerLine{std::string{display[Rectangle{0, 0, 20, 1}]}};
    CHECK_NE(headerLine.find("Who"), std::string::npos);
    CHECK_NE(headerLine.find("On"), std::string::npos);
    CHECK_EQ(headerLine.find('['), std::string::npos);
    CHECK_EQ(display[Vector{0, 0}].attributes.fg, jwezel::RgbYellow);
    CHECK_EQ(display[Vector{0, 0}].attributes.bg, jwezel::RgbBlue4);
    CHECK_EQ(display[Vector{0, 0}].attributes.attr, jwezel::bold);
    CHECK_EQ(display[Vector{19, 0}].attributes.bg, jwezel::RgbBlue4);
    CHECK_EQ(display[Vector{0, 1}].attributes.bg, jwezel::RgbGray9);
    CHECK_EQ(display[Vector{0, 1}].attributes.attr, 0);
  }

  SUBCASE("Table paints its background across the whole area") {
    constexpr jwezel::ui::ColorRoles<2> tableRoles{
      {"list", jwezel::CharAttributes{jwezel::RgbWhite, jwezel::RgbMagenta}},
      {"list.focus", jwezel::CharAttributes{jwezel::RgbWhite, jwezel::RgbMagenta}}
    };
    const jwezel::ui::ColorStyle tableColors{tableRoles};
    const Char windowBackground{' ', jwezel::RgbNone, jwezel::RgbBlue4};
    const Char tableBackground{' ', jwezel::RgbNone, jwezel::RgbGreen};
    auto w1{
      jwezel::ui::Window(ui_, windowBackground, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &tableColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{{Text{"A"}, Text{"B"}}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 4},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Kind"}},
      {},
      tableBackground
    };
    table.select(-1);
    const auto &display{term.display().text()};
    CHECK_EQ(display[Vector{0, 1}].attributes.fg, jwezel::RgbWhite);
    CHECK_EQ(display[Vector{0, 1}].attributes.bg, jwezel::RgbGreen);
    CHECK_EQ(display[Vector{10, 1}].attributes.bg, jwezel::RgbGreen);
    CHECK_EQ(display[Vector{10, 3}].attributes.bg, jwezel::RgbGreen);
  }

  SUBCASE("Table draws header and rows with columns") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{{Text{"Alice"}, Text{"30"}}, {Text{"Bob"}, Text{"4"}}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Age"}}
    };
    CHECK_EQ(table.columnCount(), 2);
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{5, 3}));
    CHECK_EQ(table.size(), i2{2});
    CHECK_EQ(table.preferredSize(), (Vector{9, 3}));
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 9, 1}]}, std::string{"Name  Age\n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 9, 2}]}, std::string{"Alice 30 \n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 2, 9, 3}]}, std::string{"Bob   4  \n"});

    send(inputWrite, "\x1b[B");
    term.runEvent();
    CHECK_EQ(table.current(), i2{1});
    send(inputWrite, "\x1b[<0;1;2M");
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;2m");
    term.runEvent();
    CHECK_EQ(table.current(), i2{0});
    table.select(-1);
    CHECK_EQ(table.current(), i2{-1});
    table.select(0);
    CHECK_EQ(table.current(), i2{0});
  }

  SUBCASE("Table header stays fixed while body scrolls") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{
      {Text{"Alice"}, Text{"30"}},
      {Text{"Bob"}, Text{"4"}},
      {Text{"Carol"}, Text{"7"}},
      {Text{"Dave"}, Text{"9"}}
    };
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 3},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Age"}}
    };
    CHECK(table.hasScrollBar());
    CHECK_EQ(table.rows(), 2);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 9, 1}]}, std::string{"Name  Age\n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 9, 2}]}, std::string{"Alice 30 \n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 2, 9, 3}]}, std::string{"Bob   4  \n"});
    table.scroll(1);
    CHECK_EQ(table.first(), i2{1});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 9, 1}]}, std::string{"Name  Age\n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 9, 2}]}, std::string{"Bob   4  \n"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 2, 9, 3}]}, std::string{"Carol 7  \n"});
  }

  SUBCASE("Table honors explicit widths and grows and shrinks columns") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{{Text{"A"}, Text{"B"}}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"Name"}, Text{"Age"}},
      std::vector<jwezel::Dim>{8, 6}
    };
    CHECK(table.columnWidths() == (std::vector<jwezel::Dim>{8, 6}));
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 15, 1}]}, std::string{"Name     Age   \n"});

    jwezel::ui::Table narrow{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"One"}, Text{"Two"}, Text{"Three"}},
      std::vector<jwezel::Dim>{5}
    };
    CHECK(narrow.columnWidths() == (std::vector<jwezel::Dim>{5}));
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 5, 1}]}, std::string{"One  \n"});

    jwezel::ui::Table dynamic{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{std::vector<jwezel::ui::TableRow>{
        {Text{"A"}, Text{"B"}}
      }}
    };
    CHECK_EQ(dynamic.columnCount(), 2);
    CHECK_EQ(dynamic.delegate().columnCount(), 2);
    dynamic.source(jwezel::ui::TableSource<i2>{std::vector<jwezel::ui::TableRow>{
      {Text{"X"}, Text{"Y"}, Text{"Z"}}
    }});
    CHECK_EQ(dynamic.columnCount(), 3);
    CHECK_EQ(dynamic.delegate().columnCount(), 3);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 18, 1}]}.substr(0, 5), std::string{"X Y Z"});

    dynamic.source(jwezel::ui::TableSource<i2>{std::vector<jwezel::ui::TableRow>{{Text{"Q"}}}});
    CHECK_EQ(dynamic.columnCount(), 1);
    CHECK_EQ(dynamic.delegate().columnCount(), 1);

    jwezel::ui::Table scanned{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::TableSource<i2>{std::vector<jwezel::ui::TableRow>{
        {Text{"A"}}, {Text{"B"}}, {Text{"C"}, Text{"D"}}
      }}
    };
    scanned.preferredScanLimit(2);
    CHECK_EQ(scanned.columnCount(), 1);
    scanned.preferredScanLimit(3);
    CHECK_EQ(scanned.columnCount(), 2);
    CHECK_EQ(scanned.delegate().columnCount(), 2);
  }

  SUBCASE("Table keeps the current row visible when row height changes") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    std::vector<jwezel::ui::TableRow> rows;
    for (int index = 0; index < 8; ++index) {
      rows.push_back({Text{std::to_string(index)}});
    }
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 4},
      jwezel::ui::TableSource<i2>{std::move(rows)},
      jwezel::ui::TableRow{Text{"N"}}
    };
    table.current(5);
    CHECK_EQ(table.current(), i2{5});
    CHECK_EQ(table.rows(), 3);
    table.rowHeight(2);
    CHECK_EQ(table.rows(), 1);
    CHECK_EQ(table.first(), i2{5});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 4, 3}]}, std::string{"5   \n    \n"});
  }

  SUBCASE("Table scrollbar track pages and thumb drags") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{
      {Text{"A"}}, {Text{"B"}}, {Text{"C"}}, {Text{"D"}}
    };
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 3},
      jwezel::ui::TableSource<i2>{rows},
      jwezel::ui::TableRow{Text{"N"}}
    };
    CHECK(table.hasScrollBar());
    send(inputWrite, "\x1b[<0;20;3M"); // scrollbar track after thumb at body cell row 2
    term.runEvent();
    send(inputWrite, "\x1b[<0;20;3m");
    term.runEvent();
    CHECK_EQ(table.first(), i2{2});
    table.scroll(-2);
    CHECK_EQ(table.first(), i2{0});
    send(inputWrite, "\x1b[<0;20;2M"); // thumb at body cell row 1
    term.runEvent();
    send(inputWrite, "\x1b[<32;20;3M"); // drag down one cell
    term.runEvent();
    send(inputWrite, "\x1b[<0;20;3m");
    term.runEvent();
    CHECK_EQ(table.first(), i2{2});
  }

  SUBCASE("Table delegate draws columns as nested vertical and horizontal boxes") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    struct NestedDelegate: jwezel::ui::TableDelegate {
      NestedDelegate(jwezel::ui::SurfaceHost &host):
      TableDelegate{host, 0, {}, ' '_C},
      root{viewPort(), jwezel::RectangleDefault, jwezel::ui::BoxLayout{{}, {}, {}, 2, 0}, jwezel::ui::Orientation::horizontal},
      horizontal{root, jwezel::RectangleDefault, jwezel::ui::BoxLayout{{}, {}, {}, 1, 0}, jwezel::ui::Orientation::horizontal},
      vertical{root, jwezel::RectangleDefault, jwezel::ui::BoxLayout{{}, {}, {}, 0, 0}, jwezel::ui::Orientation::vertical},
      a{viewPort(), Text{"A"}, ' '_C},
      b{viewPort(), Text{"B"}, ' '_C},
      c{viewPort(), Text{"C"}, ' '_C},
      d{viewPort(), Text{"D"}, ' '_C}
      {
        horizontal.add(a);
        horizontal.add(b);
        vertical.add(c);
        vertical.add(d);
      }

      jwezel::ui::Box root;
      jwezel::ui::Box horizontal;
      jwezel::ui::Box vertical;
      jwezel::ui::Label a;
      jwezel::ui::Label b;
      jwezel::ui::Label c;
      jwezel::ui::Label d;
    };
    NestedDelegate delegate{w1};
    delegate.place(Rectangle{0, 0, 12, 2});
    delegate.paintRow(jwezel::ui::TableRow{}, {}, 2);
    CHECK_EQ(std::string{delegate.text()}, std::string{"A  B   C    \n       D    \n"});

    const std::vector<jwezel::ui::TableRow> rows{{Text{"1"}, Text{"2"}}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 12, 3},
      jwezel::ui::TableSource<i2>{rows},
      delegate,
      jwezel::ui::TableRow{},
      std::vector<jwezel::Dim>{3, 1},
      ' '_C
    };
    table.rowHeight(2);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 0, 12, 2}]}, std::string{"A  B   C    \n       D    \n"});
  }

  SUBCASE("Table delegate renders rows through its ViewPort Surface") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    jwezel::ui::TableDelegate delegate{w1, 2, {5, 4}, ' '_C};
    CHECK_EQ(&delegate.viewPort().content(), &delegate.surface());
    CHECK_EQ(delegate.columns().size(), 2u);
    for (auto *column: delegate.columns()) {
      REQUIRE(column);
      const auto &zorder{delegate.surface().zorder()};
      CHECK(zorder.end() != std::find(zorder.begin(), zorder.end(), column));
    }

    delegate.columnSpacing(1);
    delegate.place(Rectangle{7, 3, 17, 4});
    CHECK_EQ(delegate.viewPort().area(), (Rectangle{0, 0, 10, 1}));
    CHECK_EQ(delegate.viewPort().displayOrigin(), (Vector{7, 3}));
    delegate.columns({6, 2});
    CHECK_EQ(delegate.viewPort().area().width(), 9);
    delegate.columns({5, 4});
    delegate.columnSpacing(2);
    CHECK_EQ(delegate.viewPort().area().width(), 11);
    delegate.columnSpacing(1);

    delegate.paintHeader(jwezel::ui::TableRow{Text{"Name"}, Text{"Age"}}, {5, 4}, 1);
    CHECK_EQ(std::string{delegate.text()}, std::string{"Name  Age \n"});
    delegate.paintRow(jwezel::ui::TableRow{Text{"Ada"}, Text{"42"}}, {5, 4}, 1);
    CHECK_EQ(std::string{delegate.text()}, std::string{"Ada   42  \n"});
    delegate.paintRow(jwezel::ui::TableRow{Text{"Grace"}, Text{"7"}}, {5, 4}, 1);
    CHECK_EQ(std::string{delegate.text()}, std::string{"Grace 7   \n"});

    delegate.place(Rectangle{7, 4, 17, 6});
    delegate.paintRow(jwezel::ui::TableRow{Text{"Line"}, Text{"2"}}, {5, 4}, 2);
    const auto twoLine{delegate.text()};
    CHECK_EQ(twoLine.height(), 2);
    CHECK_NE(std::string{twoLine}.find("Line"), std::string::npos);
  }
}
