#include "ui/box.hh"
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
    auto view{jwezel::ui::tableSource<i2>(rows)};
    CHECK_EQ(view.size(), i2{2});
    CHECK(view.row(0) == (jwezel::ui::TableRow{Text{"Ada"}, Text{"42"}}));
    CHECK(view[1] == (jwezel::ui::TableRow{Text{"Grace"}, Text{"7"}}));
    CHECK(jwezel::ui::tableCell(rows[0], 0) == Text{"Ada"});
    CHECK(jwezel::ui::tableCell(rows[0], 2) == Text{});

    auto owned{jwezel::ui::ownedTableSource<i1>(rows)};
    CHECK_EQ(owned.size(), i1{2});
    CHECK(owned.row(1) == (jwezel::ui::TableRow{Text{"Grace"}, Text{"7"}}));

    struct DuckSource {
      [[nodiscard]] auto size() const -> i2 {return 2;}
      [[nodiscard]] auto row(i2 index) const -> std::vector<Text> {
        return index == 0? std::vector<Text>{Text{"A"}, Text{"1"}}: std::vector<Text>{Text{"B"}};
      }
    };
    const DuckSource duck;
    auto adapted{jwezel::ui::tableSource(duck)};
    CHECK_EQ(adapted.size(), i2{2});
    CHECK(adapted.row(1) == (jwezel::ui::TableRow{Text{"B"}}));

    struct InterfaceSource: jwezel::ui::TableSourceInterface<i2> {
      [[nodiscard]] auto size() const -> i2 override {return 1;}
      [[nodiscard]] auto row(i2) const -> jwezel::ui::TableRow override {
        return jwezel::ui::TableRow{Text{"C"}, Text{"3"}};
      }
    };
    InterfaceSource interface;
    auto virtualized{jwezel::ui::tableSource(interface)};
    CHECK_EQ(virtualized.size(), i2{1});
    CHECK(virtualized.row(0) == (jwezel::ui::TableRow{Text{"C"}, Text{"3"}}));

    auto functions{jwezel::ui::tableSource(
      [] { return i1{1}; },
      [](i1) { return jwezel::ui::TableRow{Text{"D"}}; }
    )};
    CHECK_EQ(functions.size(), i1{1});
    CHECK(functions.row(0) == (jwezel::ui::TableRow{Text{"D"}}));
  }

  SUBCASE("Table draws header and rows with columns") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    const std::vector<jwezel::ui::TableRow> rows{{Text{"Alice"}, Text{"30"}}, {Text{"Bob"}, Text{"4"}}};
    jwezel::ui::Table table{
      w1,
      Rectangle{0, 0, 20, 5},
      jwezel::ui::tableSource<i2>(rows),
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
      jwezel::ui::tableSource<i2>(rows),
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
