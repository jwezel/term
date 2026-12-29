#include "ui/table_source.hh"

#include <doctest/doctest.h>
#include <string>
#include <vector>

using
  jwezel::i1,
  jwezel::i2,
  jwezel::Text;

namespace {



} // namespace

TEST_CASE("Table") {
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
}
