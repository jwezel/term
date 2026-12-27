#include "ui/action.hh"
#include "ui/button.hh"
#include "ui/button_group.hh"
#include "ui/checkbox.hh"
#include "ui/color_style.hh"
#include "ui/decoration.hh"
#include "ui/frame.hh"
#include "ui/grid.hh"
#include "ui/group_box.hh"
#include "ui/drop_down.hh"
#include "ui/horizontal_box.hh"
#include "ui/label.hh"
#include "ui/line_edit.hh"
#include "ui/list_box.hh"
#include "ui/focus_group.hh"
#include "ui/menu.hh"
#include "ui/menu_bar.hh"
#include "ui/radio_button.hh"
#include "ui/text_area.hh"
#include "ui/scroll_bar.hh"
#include "ui/vertical_box.hh"
#include "ui/widget.hh"
#include <ui/ui.hh>
#include <ui/window.hh>

#include <term/geometry.hh>
#include <term/keyboard.hh>
#include <term/term.hh>
#include <term/text.hh>
#include <term/window.hh>

#include <cstdio>
#include <doctest/doctest.h>
#include <fstream>
#include <iterator>
#include <stdexcept>
#include <vector>
#include <format>
#include <string>

using
  jwezel::AttributeMode::mix,
  jwezel::Dim,
  jwezel::Char,
  jwezel::clear,
  jwezel::Line,
  jwezel::Rectangle,
  jwezel::Terminal,
  jwezel::Text,
  jwezel::Vector,
  jwezel::VectorMax,
  jwezel::VectorMin,
  jwezel::Window,
  jwezel::operator""_C,
  jwezel::ui::FocusGroup,
  jwezel::ui::MenuBar;

// NOLINTBEGIN(cppcoreguidelines-avoid-non-const-global-variables)
// NOLINTBEGIN(readability-function-cognitive-complexity)
// NOLINTBEGIN(hicpp-no-assembler)
// NOLINTBEGIN(hicpp-avoid-c-arrays)
// NOLINTBEGIN(hicpp-no-array-decay)
// NOLINTBEGIN(modernize-avoid-c-arrays)
// NOLINTBEGIN(cppcoreguidelines-avoid-c-arrays)
// NOLINTBEGIN(cppcoreguidelines-pro-bounds-array-to-pointer-decay)
// NOLINTBEGIN(cppcoreguidelines-avoid-magic-numbers)
// NOLINTBEGIN(readability-magic-numbers)
// NOLINTBEGIN(misc-use-anonymous-namespace)

namespace {

using jwezel::ui::ColorRoles, jwezel::ui::ColorStyle, jwezel::ui::DecorationState;

constexpr jwezel::ui::UiStyle colonStyle{.labelSuffix = ":"};

// A decoration without any frame
struct NoFrame: jwezel::ui::Decoration {
  [[nodiscard]] auto insets() const -> jwezel::ui::Insets override {return jwezel::ui::Insets{0, 0, 0, 0};}

  [[nodiscard]] auto draw(
    const Vector &size, DecorationState, const Text &, const Char &, const ColorStyle &
  ) const -> Text override {
    return Text{jwezel::ui::Untouched, size};
  }
};

// A decoration that remembers the states it was asked to draw
struct Recording: jwezel::ui::BoxDecoration {
  [[nodiscard]] auto draw(
    const Vector &size, DecorationState state, const Text &title, const Char &background, const ColorStyle &colors
  ) const -> Text override {
    states.push_back(state);
    return BoxDecoration::draw(size, state, title, background, colors);
  }

  mutable std::vector<DecorationState> states;
};

constexpr ColorRoles<4> paintRoles{
  {"frame", jwezel::CharAttributes{jwezel::RgbBlue}},
  {"frame.inactive", jwezel::CharAttributes{jwezel::RgbGray5}},
  {"title", jwezel::CharAttributes{jwezel::RgbYellow, jwezel::RgbNone, jwezel::bold}},
  {"title.inactive", jwezel::CharAttributes{jwezel::RgbGray5, jwezel::RgbNone, jwezel::underline}},
};
constexpr ColorStyle paint{paintRoles};

// Colors for every widget; the attributes are there to see that they are taken away again
constexpr ColorRoles<16> widgetRoles{
  {"label", jwezel::CharAttributes{jwezel::RgbYellow}},
  {"button", jwezel::CharAttributes{jwezel::RgbBlue}},
  {"button.focus", jwezel::CharAttributes{jwezel::RgbGreen}},
  {"button.active", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbRed, jwezel::reverse}},
  {"input", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbGray2}},
  {"input.focus", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbGray5}},
  {"dropdown", jwezel::CharAttributes{jwezel::RgbCyan}},
  {"dropdown.active", jwezel::CharAttributes{jwezel::RgbMagenta}},
  {"popup", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbGray3}},
  {"popup.highlight", jwezel::CharAttributes{jwezel::RgbWhite, jwezel::RgbBlue5, jwezel::bold}},
  {"checkbox", jwezel::CharAttributes{jwezel::RgbCyan}},
  {"checkbox.focus", jwezel::CharAttributes{jwezel::RgbGreen}},
  {"checkbox.active", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbRed, jwezel::reverse}},
  {"radio", jwezel::CharAttributes{jwezel::RgbCyan}},
  {"radio.focus", jwezel::CharAttributes{jwezel::RgbGreen}},
  {"radio.active", jwezel::CharAttributes{jwezel::RgbNone, jwezel::RgbRed, jwezel::reverse}},
};
constexpr ColorStyle widgetColors{widgetRoles};

using jwezel::ui::Brackets;

// Other glyphs for the widgets
constexpr jwezel::ui::UiStyle roundStyle{
  .button = {Brackets{"( ", " )"}, Brackets{"< ", " >"}, Brackets{"{ ", " }"}},
  .dropDown = {Brackets{"( ", " v )"}, Brackets{"( ", " v )"}, Brackets{"( ", " ^ )"}},
  .popup = Brackets{"|", "|"},
};

// Popup glyphs that do not add up to the width of the default ones
constexpr jwezel::ui::UiStyle wideStyle{
  .popup = Brackets{"<<", ">>>"},
};

// Colors without any role: for tests of what is where, not of how it looks
constexpr ColorRoles<1> noRoles{{"nothing", jwezel::CharAttributes{}}};
constexpr ColorStyle plain{noRoles};

// What the frame of a window looks like on the display: the default decoration, solid or (inactive) dashed
auto framed(const Vector &size, const Text &title, bool inactive = false) -> Text {
  auto result{Text{' '_C, size}};
  result.box(jwezel::Box{jwezel::RectangleMax, 1, inactive? jwezel::u1{1}: jwezel::u1{0}});
  result.patch(title, Vector{1, 0});
  return result;
}

struct CountingElement: jwezel::ui::Element {
  explicit CountingElement(Rectangle area): area_{area} {}

  void move(const Rectangle &area) override {
    ++moves;
    area_ = area;
  }

  [[nodiscard]] auto bounds() -> Rectangle override {return area_;}

  Rectangle area_;
  int moves{0};
};

} // namespace

TEST_CASE("UI Window") {
  char tempFilename[TMP_MAX];
  char outputFilename[TMP_MAX];
  (void)tmpnam(tempFilename); //NOLINT(concurrency-mt-unsafe)
  (void)tmpnam(outputFilename); //NOLINT(concurrency-mt-unsafe)
  auto *output{fopen(outputFilename, "ae")};
  auto *inputWrite{fopen(tempFilename, "we")};
  auto *inputRead{fopen(tempFilename, "re")};
  MESSAGE(std::string(tempFilename));
  MESSAGE(std::string(outputFilename));
  REQUIRE_NE(fputs("\x1b[1;1R", inputWrite), EOF);
  REQUIRE_NE(fputs("\x1b[1;1R", inputWrite), EOF);
  REQUIRE_NE(fputs("\x1b[30;40R", inputWrite), EOF);
  REQUIRE_FALSE(fflush(inputWrite));
  CAPTURE(ftell(inputWrite));
  Terminal term('.'_C, VectorMin, VectorMin, VectorMax, output->_fileno, inputRead->_fileno);
  jwezel::ui::Ui ui_{term};

  SUBCASE("Default window size") {
    // The default area is two thirds of the display: both dimensions have to be scaled
    auto w{jwezel::ui::Window(ui_)};
    CHECK_GT(w.area().width(), 0);
    CHECK_GT(w.area().height(), 0);
  }
  SUBCASE("Window") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 20, 12}, Text{"Title"}, nullptr, &plain)};
    auto test{Text{' '_C, Vector{20, 12}}};
    test.box();
    test.patch(Text{"Title"}, Vector{1, 0});
    CHECK_EQ(w1.text(), test);
    CHECK_EQ(term.display().text(), test);
    SUBCASE("Widget") {
      auto w2{jwezel::ui::Widget(Rectangle{0, 0, 7, 1}, ' '_C, w1)};
      w2.write(Vector{0, 0}, Text{"xxxxxxxxxxxxx"});
      auto test2{test};
      test2.patch(Text{"xxxxxxx"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      SUBCASE("Move widget") {
        w2.move(Rectangle{1, 0, 8, 1});
        auto test3{test};
        test3.patch(Text{"xxxxxxx"}, Vector{2, 1});
        CHECK_EQ(term.display().text(), test3);
      }
      SUBCASE("Mouse input") {
        bool called{false};
        REQUIRE_NE(fputs("\x1b[<0;3;2M", inputWrite), EOF); // row 2 (1-based) = widget at content row 0
        REQUIRE_FALSE(fflush(inputWrite));
        CAPTURE(ftell(inputWrite));
        w2.onMouseButton(
          [&called, &w2](const jwezel::ui::Element &el, const jwezel::Event &ev) {
            if (&el == &w2 and ev.type() == jwezel::MouseButtonEvent::type_) {
              called = true;
            }
            return true;
          }
        );
        CHECK_EQ(ftell(inputRead), 20);
        term.runEvent();
        CHECK_EQ(ftell(inputRead), 29);
        CHECK(called);
      }
      SUBCASE("Keyboard input") {
        bool called{false};
        REQUIRE_NE(fputs("x", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        CAPTURE(ftell(inputWrite));
        w2.onKey(
          [&called, &w2](const jwezel::ui::Element &el, const jwezel::Event &ev) {
            if (&el == &w2 and ev.type() == jwezel::KeyEvent::type_) {
              called = true;
            }
            return true;
          }
        );
        CHECK_EQ(ftell(inputRead), 20);
        term.runEvent();
        CHECK_EQ(ftell(inputRead), 21);
        CHECK(called);
      }
    }
    SUBCASE("Vertical box") {
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 18, 10})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 18, 3}));
      CHECK_EQ(w3.bounds(), (Rectangle{0, 3, 18, 7}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 7, 18, 10}));
    }
    SUBCASE("Vertical spacing") {
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::BoxLayout{.spacing = 1})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 18, 3}));
      CHECK_EQ(w3.bounds(), (Rectangle{0, 4, 18, 6}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 7, 18, 10}));
    }
    SUBCASE("Vertical padding") {
      auto box{
        jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::BoxLayout{.spacing = 1, .padding = 1})
      };
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{1, 1, 17, 3}));
      CHECK_EQ(w3.bounds(), (Rectangle{1, 4, 17, 6}));
      CHECK_EQ(w4.bounds(), (Rectangle{1, 7, 17, 9}));
    }
    SUBCASE("Vertical weights") {
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::BoxLayout{.weights = {1, 2, 3}})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 18, 2}));
      CHECK_EQ(w3.bounds(), (Rectangle{0, 2, 18, 5}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 5, 18, 10}));
    }
    SUBCASE("Horizontal box") {
      auto box{jwezel::ui::HorizontalBox(w1, Rectangle{0, 0, 18, 10})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 6, 10}));
      CHECK_EQ(w3.bounds(), (Rectangle{6, 0, 12, 10}));
      CHECK_EQ(w4.bounds(), (Rectangle{12, 0, 18, 10}));
    }
    SUBCASE("Horizontal spacing") {
      auto box{jwezel::ui::HorizontalBox(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::BoxLayout{.spacing = 1})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w2);
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w3);
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 5, 10}));
      CHECK_EQ(w3.bounds(), (Rectangle{6, 0, 12, 10}));
      CHECK_EQ(w4.bounds(), (Rectangle{13, 0, 18, 10}));
    }

    SUBCASE("Grid layout") {
      auto grid{jwezel::ui::Grid(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::GridLayout{.columns = 2})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w5{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      grid.add(w5);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 9, 5}));
      CHECK_EQ(w3.bounds(), (Rectangle{9, 0, 18, 5}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 5, 9, 10}));
      CHECK_EQ(w5.bounds(), (Rectangle{9, 5, 18, 10}));
    }

    SUBCASE("Grid incomplete last row and remove") {
      auto grid{jwezel::ui::Grid(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::GridLayout{.columns = 2})};
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 9, 5}));
      CHECK_EQ(w3.bounds(), (Rectangle{9, 0, 18, 5}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 5, 9, 10}));
      grid.remove(w2);
      CHECK_EQ(w3.bounds(), (Rectangle{0, 0, 9, 10}));
      CHECK_EQ(w4.bounds(), (Rectangle{9, 0, 18, 10}));
    }

    SUBCASE("Grid column-major order") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 9},
          jwezel::ui::GridLayout{.columns = 2, .order = jwezel::ui::GridOrder::columnMajor}
        )
      };
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w5{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w6{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      grid.add(w5);
      grid.add(w6);
      // 3 rows: 9 / 3 = 3 rows high, 18 / 2 = 9 columns wide; five children fill column 0 first
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 9, 3}));
      CHECK_EQ(w3.bounds(), (Rectangle{0, 3, 9, 6}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 6, 9, 9}));
      CHECK_EQ(w5.bounds(), (Rectangle{9, 0, 18, 3}));
      CHECK_EQ(w6.bounds(), (Rectangle{9, 3, 18, 6}));
    }

    SUBCASE("Grid column-major preferred size") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 10},
          jwezel::ui::GridLayout{.columns = 2, .order = jwezel::ui::GridOrder::columnMajor}
        )
      };
      auto longLabel{jwezel::ui::Label(w1, Text{"VeryLong"})};
      auto world{jwezel::ui::Label(w1, Text{"World"})};
      auto shortLabel{jwezel::ui::Label(w1, Text{"A"})};
      grid.add(longLabel);
      grid.add(world);
      grid.add(shortLabel);
      // Column-major: column 0 has VeryLong (8) and World (5); column 1 has A (1); preferred width is 8 + 1 = 9.
      CHECK_EQ(grid.preferredSize(), (Vector{9, 2}));
    }

    SUBCASE("Grid column-major can leave the final column empty") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 8},
          jwezel::ui::GridLayout{.columns = 3, .order = jwezel::ui::GridOrder::columnMajor}
        )
      };
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w5{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      grid.add(w5);
      // 4 children, 3 columns: 2 rows; columns 0 and 1 are full, column 2 is empty
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 6, 4}));
      CHECK_EQ(w3.bounds(), (Rectangle{0, 4, 6, 8}));
      CHECK_EQ(w4.bounds(), (Rectangle{6, 0, 12, 4}));
      CHECK_EQ(w5.bounds(), (Rectangle{6, 4, 12, 8}));
    }

    SUBCASE("Grid weights") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 8},
          jwezel::ui::GridLayout{.columns = 2, .columnWeights = {1., 2.}, .rowWeights = {1., 3.}}
        )
      };
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w5{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      grid.add(w5);
      CHECK_EQ(w2.bounds(), (Rectangle{0, 0, 6, 2}));
      CHECK_EQ(w3.bounds(), (Rectangle{6, 0, 18, 2}));
      CHECK_EQ(w4.bounds(), (Rectangle{0, 2, 6, 8}));
      CHECK_EQ(w5.bounds(), (Rectangle{6, 2, 18, 8}));
    }

    SUBCASE("Grid spacing and padding") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 10},
          jwezel::ui::GridLayout{.columns = 2, .columnSpacing = 2, .rowSpacing = 2, .padding = 1}
        )
      };
      auto w2{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w3{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w4{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      auto w5{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(w2);
      grid.add(w3);
      grid.add(w4);
      grid.add(w5);
      CHECK_EQ(w2.bounds(), (Rectangle{1, 1, 8, 4}));
      CHECK_EQ(w3.bounds(), (Rectangle{10, 1, 17, 4}));
      CHECK_EQ(w4.bounds(), (Rectangle{1, 6, 8, 9}));
      CHECK_EQ(w5.bounds(), (Rectangle{10, 6, 17, 9}));
    }

    SUBCASE("Grid preferred size and validation") {
      auto grid{
        jwezel::ui::Grid(
          w1, Rectangle{0, 0, 18, 10},
          jwezel::ui::GridLayout{.columns = 2, .columnSpacing = 1, .rowSpacing = 1, .padding = 1}
        )
      };
      auto hello{jwezel::ui::Label(w1, Text{"Hello"})};
      auto world{jwezel::ui::Label(w1, Text{"World"})};
      auto shortLabel{jwezel::ui::Label(w1, Text{"A"})};
      grid.add(hello);
      grid.add(world);
      grid.add(shortLabel);
      CHECK_EQ(grid.preferredSize(), (Vector{13, 5}));
      auto invalid{jwezel::ui::GridLayout{.columns = 0}};
      CHECK_THROWS_AS(
        jwezel::ui::Grid(w1, Rectangle{0, 0, 18, 10}, invalid),
        std::invalid_argument
      );
    }

    SUBCASE("Grid skips unchanged children") {
      auto grid{jwezel::ui::Grid(w1, Rectangle{0, 0, 18, 10}, jwezel::ui::GridLayout{.columns = 2})};
      CountingElement child{Rectangle{0, 0, 18, 10}};
      grid.add(child);
      CHECK_EQ(child.moves, 1);
      grid.layout();
      CHECK_EQ(child.moves, 1);
    }

    SUBCASE("Group box drawing") {
      auto group{jwezel::ui::GroupBox(w1, Rectangle{2, 1, 16, 6}, Text{"Details"})};
      CHECK_EQ(group.focusPolicy(), jwezel::ui::FocusPolicy::none);
      CHECK_EQ(group.title(), Text{"Details"});
      CHECK_EQ(group.contentArea(), (Rectangle{3, 2, 15, 5}));
      CHECK_EQ(group.preferredSize(), Vector{11, 2});
      CHECK_EQ(
        std::string(term.display().text()[Rectangle{3, 2, 17, 7}]),
        "┌ Details ───┐\n"
        "│            │\n"
        "│            │\n"
        "│            │\n"
        "└────────────┘\n"
      );
      group.title(Text{"A"});
      CHECK_EQ(
        std::string(term.display().text()[Rectangle{3, 2, 17, 3}]),
        "┌ A ─────────┐\n"
      );
      CHECK_EQ(group.preferredSize(), (Vector{5, 2}));
      group.title(Text{});
      CHECK_EQ(
        std::string(term.display().text()[Rectangle{3, 2, 17, 3}]),
        "┌────────────┐\n"
      );
      CHECK_EQ(group.preferredSize(), (Vector{2, 2}));
      auto tiny{jwezel::ui::GroupBox(w1, Rectangle{0, 7, 2, 9}, Text{"T"})};
      CHECK_EQ(std::string(term.display().text()[Rectangle{1, 8, 3, 10}]), "┌┐\n└┘\n");
    }

    SUBCASE("Group box children") {
      auto group{
        jwezel::ui::GroupBox(
          w1, Rectangle{0, 0, 12, 5}, Text{"G"},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit},
            .alignments = {},
            .spacing = 1
          }
        )
      };
      auto one{jwezel::ui::Label(w1, Text{"One"})};
      auto two{jwezel::ui::Label(w1, Text{"Two"})};
      group.add(one);
      group.add(two);
      CHECK_EQ(group.contentArea(), (Rectangle{1, 1, 11, 4}));
      CHECK_EQ(one.bounds(), (Rectangle{1, 1, 11, 2}));
      CHECK_EQ(two.bounds(), (Rectangle{1, 3, 11, 4}));
      CHECK_EQ(group.preferredSize(), (Vector{5, 5}));
      group.remove(one);
      CHECK_EQ(two.bounds(), (Rectangle{1, 1, 11, 2})); // remaining fit child takes its preferred height
      group.add(one);
      CHECK_EQ(one.bounds(), (Rectangle{1, 3, 11, 4}));
    }

    SUBCASE("Group box movement and layout propagation") {
      auto group{jwezel::ui::GroupBox(w1, Rectangle{1, 1, 12, 5}, Text{"G"})};
      auto label{jwezel::ui::Label(w1, Text{"L"})};
      group.add(label);
      CHECK_EQ(label.bounds(), (Rectangle{2, 2, 11, 4}));
      group.move(Rectangle{4, 3, 15, 7});
      CHECK_EQ(label.bounds(), (Rectangle{5, 4, 14, 6}));
      CHECK_EQ(
        std::string(term.display().text()[Rectangle{5, 4, 16, 8}]),
        "┌ G ──────┐\n"
        "│L        │\n"
        "│         │\n"
        "└─────────┘\n"
      );
      CHECK_EQ(term.display().text()[Rectangle{2, 2, 5, 4}], (Text{' '_C, Vector{3, 2}}));

      auto row{
        jwezel::ui::HorizontalBox(
          w1, Rectangle{0, 0, 18, 10},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit},
            .alignments = {},
          }
        )
      };
      auto boxed{jwezel::ui::GroupBox(w1, Text{"Box"})};
      auto inner{jwezel::ui::Label(w1, Text{"A"})};
      boxed.add(inner);
      row.add(boxed);
      CHECK_EQ(boxed.bounds(), (Rectangle{0, 0, 7, 10}));
      inner.content(Text{"Longer"});
      CHECK_EQ(boxed.bounds(), (Rectangle{0, 0, 8, 10}));
    }

    SUBCASE("Group box focus and colors") {
      {
        auto group{jwezel::ui::GroupBox(w1, Text{"G"})};
        CHECK_EQ(group.focusPolicy(), jwezel::ui::FocusPolicy::none);
        CHECK_EQ(group.bounds(), (Rectangle{0, 0, 18, 10}));
        auto button{jwezel::ui::Button(w1, Text{"Go"})};
        group.add(button);
        CHECK_EQ(w1.focus(), &button);
      }

      w1.colors(&paint);
      auto framedGroup{jwezel::ui::GroupBox(w1, Rectangle{0, 0, 10, 4}, Text{"Hi"})};
      CHECK_EQ(framedGroup.title(), Text{"Hi"});
      const auto cell{
        [&](jwezel::Dim x, jwezel::Dim y) -> jwezel::Char {
          return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];
        }
      };
      // w1 content origin is (1, 1); group top-left is at display (1, 1)
      CHECK_EQ(cell(1, 1).rune, U'┌');
      CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbGray5); // frame.inactive
      CHECK_EQ(cell(1, 1).attributes.attr, jwezel::clear);
      CHECK_EQ(cell(2, 1).rune, U' ');
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbGray5); // padding uses the frame role
      CHECK_EQ(cell(2, 1).attributes.attr, jwezel::clear);
      CHECK_EQ(cell(3, 1).rune, U'H'); // title starts after the padded space
      CHECK_EQ(cell(3, 1).attributes.fg, jwezel::RgbGray5); // title.inactive
      CHECK_EQ(cell(3, 1).attributes.attr, jwezel::underline);
      CHECK_EQ(cell(5, 1).rune, U' ');
      CHECK_EQ(cell(5, 1).attributes.attr, jwezel::clear);
      CHECK_EQ(term.display().text()[Rectangle{2, 2, 9, 4}], (Text{' '_C, Vector{7, 2}})); // untouched interior
      w1.colors(&plain);
    }

    SUBCASE("Group box line styles") {
      const auto drawn{
        [&](jwezel::ui::BorderStyle border) {
          jwezel::ui::GroupBox group{
            w1, Rectangle{0, 0, 10, 4}, Text{"S"}, jwezel::ui::BoxLayout{},
            jwezel::ui::Orientation::vertical, jwezel::ui::InheritBackground, border
          };
          return std::string(term.display().text()[Rectangle{1, 1, 11, 5}]);
        }
      };
      CHECK_EQ(
        drawn(jwezel::ui::BorderStyle{2, 0, false}),
        "┏ S ━━━━━┓\n"
        "┃        ┃\n"
        "┃        ┃\n"
        "┗━━━━━━━━┛\n"
      );
      CHECK_EQ(
        drawn(jwezel::ui::BorderStyle{1, 1, false}),
        "┌ S ╌╌╌╌╌┐\n"
        "╎        ╎\n"
        "╎        ╎\n"
        "└╌╌╌╌╌╌╌╌┘\n"
      );
      CHECK_EQ(
        drawn(jwezel::ui::BorderStyle{1, 0, true}),
        "╭ S ─────╮\n"
        "│        │\n"
        "│        │\n"
        "╰────────╯\n"
      );
      CHECK_EQ(
        drawn(jwezel::ui::BorderStyle{2, 0, true}),
        drawn(jwezel::ui::BorderStyle{2, 0, false})
      ); // heavy has no rounded corners
    }

    SUBCASE("Group box title padding updates preferred size") {
      auto row{
        jwezel::ui::HorizontalBox(
          w1, Rectangle{0, 0, 18, 10},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit},
            .alignments = {},
          }
        )
      };
      auto boxed{jwezel::ui::GroupBox(w1, Text{"Hi"})};
      row.add(boxed);
      CHECK_EQ(boxed.bounds(), (Rectangle{0, 0, 6, 10}));
      CHECK_EQ(boxed.preferredSize(), (Vector{6, 2}));
      boxed.titlePadding(2);
      CHECK_EQ(boxed.bounds(), (Rectangle{0, 0, 8, 10}));
      CHECK_EQ(boxed.preferredSize(), (Vector{8, 2}));
      CHECK_EQ(std::string(term.display().text()[Rectangle{1, 1, 9, 2}]), "┌  Hi  ┐\n");
      boxed.titlePadding(0);
      CHECK_EQ(boxed.bounds(), (Rectangle{0, 0, 4, 10}));
      CHECK_EQ(boxed.preferredSize(), (Vector{4, 2}));
      CHECK_EQ(std::string(term.display().text()[Rectangle{1, 1, 5, 2}]), "┌Hi┐\n");
    }

    SUBCASE("Group box content padding and horizontal layout") {
      auto padded{
        jwezel::ui::GroupBox(
          w1, Rectangle{0, 0, 12, 5}, Text{"G"},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit},
            .alignments = {},
            .padding = 1,
          }
        )
      };
      auto label{jwezel::ui::Label(w1, Text{"L"})};
      padded.add(label);
      CHECK_EQ(padded.contentArea(), (Rectangle{2, 2, 10, 3}));
      CHECK_EQ(label.bounds(), (Rectangle{2, 2, 10, 3}));
      CHECK_EQ(padded.preferredSize(), (Vector{5, 5}));

      auto horizontal{
        jwezel::ui::GroupBox(
          w1, Rectangle{0, 5, 12, 9}, Text{"H"},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::stretch, jwezel::ui::LayoutSize::stretch},
            .alignments = {},
          },
          jwezel::ui::Orientation::horizontal
        )
      };
      auto left{jwezel::ui::Label(w1, Text{"A"})};
      auto right{jwezel::ui::Label(w1, Text{"B"})};
      horizontal.add(left);
      horizontal.add(right);
      CHECK_EQ(left.bounds(), (Rectangle{1, 6, 6, 8}));
      CHECK_EQ(right.bounds(), (Rectangle{6, 6, 11, 8}));
    }

    SUBCASE("Destroyed group box detaches surviving children") {
      auto label{jwezel::ui::Label(w1, Text{"A"})};
      {
        auto group{jwezel::ui::GroupBox(w1, Rectangle{0, 0, 10, 4}, Text{"G"})};
        group.add(label);
        REQUIRE_EQ(label.bounds(), (Rectangle{1, 1, 9, 3}));
        label.content(Text{"B"});
      }
      label.content(Text{"C"}); // must not reach the destroyed private content box
      CHECK_EQ(label.bounds(), (Rectangle{1, 1, 9, 3}));
    }

    SUBCASE("Auto size") {
      auto box{
        jwezel::ui::VerticalBox(
          w1, Rectangle{0, 0, 18, 10}, jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit}}
        )
      };
      auto label{jwezel::ui::Label(w1, Text{"Hello"})};
      box.add(label);
      auto rest{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(rest);
      CHECK_EQ(label.bounds(), (Rectangle{0, 0, 18, 1})); // one row, the height of the text
      CHECK_EQ(rest.bounds(), (Rectangle{0, 1, 18, 10})); // the rest
      CHECK_EQ(term.display().text()[Rectangle{1, 1, 6, 2}], Text{"Hello"});
      SUBCASE("With spacing, padding and weights") {
        auto box2{
          jwezel::ui::VerticalBox(
            w1, Rectangle{0, 0, 18, 10},
            jwezel::ui::BoxLayout{
              .weights = {1, 1, 1, 2},
              .sizes = {
                jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit,
                jwezel::ui::LayoutSize::stretch, jwezel::ui::LayoutSize::stretch
              },
              .spacing = 1,
              .padding = 1
            }
          )
        };
        auto title{jwezel::ui::Label(w1, Text{"T"})};
        box2.add(title);
        auto note{jwezel::ui::Label(w1, Text{"Note"})};
        box2.add(note);
        auto top{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
        box2.add(top);
        auto bottom{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
        box2.add(bottom);
        CHECK_EQ(title.bounds(), (Rectangle{1, 1, 17, 2}));
        CHECK_EQ(note.bounds(), (Rectangle{1, 3, 17, 4}));
        CHECK_EQ(top.bounds(), (Rectangle{1, 5, 17, 6})); // of the three rows that are left, one
        CHECK_EQ(bottom.bounds(), (Rectangle{1, 7, 17, 9})); // and two
      }
      SUBCASE("More than there is room for") {
        auto box2{
          jwezel::ui::VerticalBox(
            w1, Rectangle{0, 0, 18, 1},
            jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit}}
          )
        };
        auto first{jwezel::ui::Label(w1, Text{"first"})};
        box2.add(first);
        auto second{jwezel::ui::Label(w1, Text{"second"})};
        box2.add(second);
        CHECK_EQ(first.bounds(), (Rectangle{0, 0, 18, 1}));
        CHECK_EQ(second.bounds(), (Rectangle{0, 1, 18, 1})); // nothing is left
      }
      SUBCASE("Alignment") {
        auto box2{
          jwezel::ui::VerticalBox(
            w1, Rectangle{0, 0, 18, 10},
            jwezel::ui::BoxLayout{
              .sizes = {
                jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::stretch, jwezel::ui::LayoutSize::fit
              },
              .alignments = {
                jwezel::ui::LayoutAlign::center, jwezel::ui::LayoutAlign::stretch, jwezel::ui::LayoutAlign::end
              }
            }
          )
        };
        auto middle{jwezel::ui::Label(w1, Text{"Hello"})};
        box2.add(middle);
        auto rest{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
        box2.add(rest);
        auto right{jwezel::ui::Label(w1, Text{"Hi"})};
        box2.add(right);
        CHECK_EQ(middle.bounds(), (Rectangle{6, 0, 11, 1})); // 18 wide, 5 text: 6 to the left
        CHECK_EQ(rest.bounds(), (Rectangle{0, 1, 18, 9}));
        CHECK_EQ(right.bounds(), (Rectangle{16, 9, 18, 10}));
        CHECK_EQ(term.display().text()[Rectangle{7, 1, 12, 2}], Text{"Hello"});
        CHECK_EQ(term.display().text()[Rectangle{17, 10, 19, 11}], Text{"Hi"});
      }
      SUBCASE("Horizontal") {
        auto box2{
          jwezel::ui::HorizontalBox(
            w1, Rectangle{0, 0, 18, 10},
            jwezel::ui::BoxLayout{
              .sizes = {
                jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::stretch
              },
              .alignments = {
                jwezel::ui::LayoutAlign::begin, jwezel::ui::LayoutAlign::end, jwezel::ui::LayoutAlign::stretch
              }
            }
          )
        };
        auto left{jwezel::ui::Label(w1, Text{"L"})};
        box2.add(left);
        auto right{jwezel::ui::Label(w1, Text{"RR"})};
        box2.add(right);
        auto rest{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
        box2.add(rest);
        CHECK_EQ(left.bounds(), (Rectangle{0, 0, 1, 1}));
        CHECK_EQ(right.bounds(), (Rectangle{1, 9, 3, 10}));
        CHECK_EQ(rest.bounds(), (Rectangle{3, 0, 18, 10}));
        CHECK_EQ(term.display().text()[Rectangle{1, 1, 2, 2}], Text{"L"});
        CHECK_EQ(term.display().text()[Rectangle{2, 10, 4, 11}], Text{"RR"});
      }
    }
    SUBCASE("Preferred sizes") {
      auto label{jwezel::ui::Label(w1, Rectangle{1, 1, 6, 2}, Text{"Hello"})};
      auto button{jwezel::ui::Button(w1, Rectangle{1, 3, 7, 4}, Text{"OK"})};
      auto entry{jwezel::ui::LineEdit(w1, Rectangle{1, 5, 9, 6}, "abc")};
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 7, 9, 10}, "a\nbc")};
      const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}};
      auto drop{jwezel::ui::DropDown(w1, Rectangle{1, 10, 19, 11}, fruit)};
      CHECK_EQ(label.preferredSize(), Vector{5, 1});
      CHECK_EQ(button.preferredSize(), Vector{6, 1}); // "[ OK ]"
      CHECK_EQ(entry.preferredSize(), Vector{4, 1}); // the text and the caret behind it
      CHECK_EQ(area.preferredSize(), Vector{3, 2});
      CHECK_EQ(drop.preferredSize(), Vector{12, 1}); // "[ Banana ▼ ]"
      drop.caption(Text{"Choose"});
      CHECK_EQ(drop.preferredSize(), Vector{12, 1}); // still the widest item
      drop.caption(Text{"Choose something"});
      CHECK_EQ(drop.preferredSize(), Vector{22, 1}); // the caption is wider
      drop.caption(Text{});
      CHECK_EQ(drop.preferredSize(), Vector{12, 1});
    }
    SUBCASE("Auto size follows the text") {
      auto box{
        jwezel::ui::HorizontalBox(
          w1, Rectangle{1, 1, 19, 11},
          jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::stretch}}
        )
      };
      auto entry{jwezel::ui::LineEdit(w1, "ab")};
      box.add(entry);
      auto rest{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      box.add(rest);
      CHECK_EQ(entry.area(), (Rectangle{2, 2, 5, 12})); // three wide; window-relative (content + insets)
      CHECK_EQ(rest.area(), (Rectangle{5, 2, 20, 12}));
      w1.focus(&entry);
      REQUIRE_NE(fputs("c", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_EQ(entry.area(), (Rectangle{2, 2, 6, 12})); // four now, and the rest moved over
      CHECK_EQ(rest.area(), (Rectangle{6, 2, 20, 12}));
      CHECK_EQ(entry.preferredSize(), Vector{4, 1});
    }
    SUBCASE("A box asks its children for the size") {
      auto outer{
        jwezel::ui::VerticalBox(
          w1, Rectangle{1, 1, 19, 11},
          jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit}, .spacing = 1}
        )
      };
      auto inner{
        jwezel::ui::HorizontalBox(
          outer, jwezel::RectangleDefault,
          jwezel::ui::BoxLayout{.sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit}}
        )
      };
      auto a{jwezel::ui::Label(w1, Text{"A"})};
      inner.add(a);
      auto b{jwezel::ui::Label(w1, Text{"BB"})};
      inner.add(b);
      auto rest{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      outer.add(rest);
      CHECK_EQ(inner.preferredSize(), Vector{3, 1});
      CHECK_EQ(inner.bounds(), (Rectangle{1, 1, 19, 2}));
      CHECK_EQ(a.area(), (Rectangle{2, 2, 3, 3})); // window-relative (content + insets)
      CHECK_EQ(b.area(), (Rectangle{3, 2, 5, 3}));
      CHECK_EQ(rest.area(), (Rectangle{2, 4, 20, 12}));
    }
    SUBCASE("Background") {
      auto w2{jwezel::ui::Window(ui_, '#'_C, Rectangle{2, 2, 22, 14}, Text{"B"}, nullptr, &plain)};
      auto label{jwezel::ui::Label(w2, Rectangle{0, 0, 7, 1}, Text{"Hi"})};
      auto own{jwezel::ui::Label(w2, Rectangle{0, 2, 7, 3}, Text{"Hi"}, ' '_C)};
      auto box{jwezel::ui::VerticalBox(w2, Rectangle{0, 4, 7, 8})};
      auto nested{jwezel::ui::Label(w2, Text{"Hi"})};
      box.add(nested);
      CHECK_EQ(label.background(), '#'_C);
      CHECK_EQ(own.background(), ' '_C); // it has one of its own
      CHECK_EQ(nested.background(), '#'_C);
      CHECK_EQ(term.display().text()[Rectangle{3, 3, 10, 4}], Text{"Hi#####"});
      CHECK_EQ(term.display().text()[Rectangle{3, 5, 10, 6}], Text{"Hi     "});
      auto onDesktop{jwezel::ui::Label(ui_.desktop(), Rectangle{0, 0, 1, 1}, Text{"D"})};
      CHECK_EQ(onDesktop.background(), '.'_C); // the background of the desktop
      term.focus(&w1); // the second window took the focus, and w1 must have it again for the rest of the test
    }
    SUBCASE("Label") {
      auto label{jwezel::ui::Label(w1, Rectangle{0, 0, 18, 2}, Text{"Hello"})};
      auto test2{test};
      test2.patch(Text{"Hello"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      SUBCASE("Move label") {
        label.move(Rectangle{1, 1, 18, 3});
        auto test3{test};
        test3.patch(Text{"Hello"}, Vector{2, 2});
        CHECK_EQ(term.display().text(), test3);
      }
      SUBCASE("Change the text") {
        label.content(Text{"Hi\nthere"});
        CHECK_EQ(label.content(), Text{"Hi\nthere"});
        auto test3{test};
        test3.patch(Text{"Hi\nthere"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3); // nothing is left of "Hello"
        label.content(Text{"x"});
        auto test4{test};
        test4.patch(Text{"x"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test4); // nor of the second line
      }
      SUBCASE("Content alignment positions and clips the same way") {
        label.contentAlignment(
          jwezel::ui::ContentAlignment::center,
          jwezel::ui::ContentAlignment::center
        );
        auto centered{test};
        centered.patch(Text{"Hello"}, Vector{7, 1});
        CHECK_EQ(term.display().text(), centered);

        label.contentAlignment(jwezel::ui::ContentAlignment::end, jwezel::ui::ContentAlignment::end);
        auto atEnd{test};
        atEnd.patch(Text{"Hello"}, Vector{14, 2});
        CHECK_EQ(term.display().text(), atEnd);

        auto clipped{jwezel::ui::Label(w1, Rectangle{0, 3, 3, 1}, Text{"Hello"})};
        clipped.horizontalAlignment(jwezel::ui::ContentAlignment::center);
        auto centeredClip{atEnd};
        centeredClip.patch(Text{"ell"}, Vector{1, 4});
        CHECK_EQ(term.display().text(), centeredClip);

        clipped.horizontalAlignment(jwezel::ui::ContentAlignment::end);
        auto endClip{atEnd};
        endClip.patch(Text{"llo"}, Vector{1, 4});
        CHECK_EQ(term.display().text(), endClip);
      }
    }
    SUBCASE("Buddy labels share rows across parallel columns") {
      w1.style(&colonStyle);
      auto columns{
        jwezel::ui::HorizontalBox(
          w1,
          Rectangle{0, 0, 18, 9},
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::stretch},
            .alignments = {}
          }
        )
      };
      auto labels{
        jwezel::ui::VerticalBox(
          columns, jwezel::RectangleDefault,
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit},
            .alignments = {}
          }
        )
      };
      auto editors{
        jwezel::ui::VerticalBox(
          columns, jwezel::RectangleDefault,
          jwezel::ui::BoxLayout{
            .weights = {},
            .sizes = {jwezel::ui::LayoutSize::fit, jwezel::ui::LayoutSize::fit},
            .alignments = {}
          }
        )
      };
      auto firstInput{jwezel::ui::TextArea(w1, "one\ntwo")};
      editors.add(firstInput);
      auto secondInput{jwezel::ui::LineEdit(w1, "second")};
      editors.add(secondInput);
      auto firstLabel{jwezel::ui::Label(w1, Text{"First"})};
      labels.add(firstLabel);
      auto secondLabel{jwezel::ui::Label(w1, Text{"Second"})};
      labels.add(secondLabel);
      firstLabel.buddy(firstInput);
      secondLabel.buddy(secondInput);

      CHECK_EQ(firstLabel.preferredSize().x(), 6);
      CHECK_EQ(secondLabel.preferredSize().x(), 7);
      const auto origin{w1.contentOrigin()};
      const auto firstColon{origin + Vector{jwezel::toDim(firstLabel.bounds().x1() + 5), firstLabel.bounds().y1()}};
      const auto secondColon{origin + Vector{jwezel::toDim(secondLabel.bounds().x1() + 6), secondLabel.bounds().y1()}};
      CHECK_EQ(
        term.display().text()[firstColon], Char{':' }
      );
      CHECK_EQ(
        term.display().text()[secondColon], Char{':' }
      );

      CHECK_EQ(firstLabel.bounds().y1(), firstInput.bounds().y1());
      CHECK_EQ(firstLabel.bounds().y2(), firstInput.bounds().y2());
      CHECK_EQ(secondLabel.bounds().y1(), secondInput.bounds().y1());
      CHECK_EQ(secondLabel.bounds().y2(), secondInput.bounds().y2());
      CHECK_EQ(firstLabel.bounds().y2(), secondInput.bounds().y1());

      firstInput.contents("one");
      CHECK_EQ(firstLabel.bounds().height(), 1);
      CHECK_EQ(firstLabel.bounds().y2(), secondInput.bounds().y1());

      firstInput.contents("one\ntwo\nthree");
      CHECK_EQ(firstLabel.bounds().height(), 3);
      CHECK_EQ(firstLabel.bounds().y2(), secondInput.bounds().y1());

      auto standalone{jwezel::ui::Label(w1, Rectangle{0, 8, 11, 9}, Text{"Standalone"})};
      CHECK_EQ(term.display().text()[Vector{11, 9}], Char{' '});
    }
    SUBCASE("Label in box") {
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 18, 8})};
      auto label{jwezel::ui::Label(w1, Text{"Hello"})};
      box.add(label);
      auto label2{jwezel::ui::Label(w1, Text{"World"})};
      box.add(label2);
      auto test2{test};
      test2.patch(Text{"Hello"}, Vector{1, 1});
      test2.patch(Text{"World"}, Vector{1, 5});
      CHECK_EQ(term.display().text(), test2);
      SUBCASE("Clip label") {
        auto label3{jwezel::ui::Label(w1, Rectangle{0, 8, 18, 10}, Text{"Hello World and much more"})};
        auto test3{test2};
        test3.patch(Text{"Hello World and mu"}, Vector{1, 9});
        CHECK_EQ(term.display().text(), test3);
      }
    }
    SUBCASE("Button") {
      auto button{jwezel::ui::Button(w1, Rectangle{0, 0, 7, 1}, Text{"OK"})};
      auto test2{test};
      test2.patch(Text{"< OK >"}, Vector{1, 1}); // it has the focus
      CHECK_EQ(term.display().text(), test2);
      SUBCASE("Change the text") {
        button.content(Text{"Cancel"});
        auto test3{test};
        test3.patch(Text{"< Cance"}, Vector{1, 1}); // the button has the focus; its area is 7 wide, the rest is clipped
        CHECK_EQ(term.display().text(), test3);
        button.content(Text{"No"});
        auto test4{test};
        test4.patch(Text{"< No >"}, Vector{1, 1}); // and nothing is left of the longer one
        CHECK_EQ(term.display().text(), test4);
      }
      SUBCASE("Press with space") {
        bool called{false};
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        CAPTURE(ftell(inputWrite));
        button.onPress(
          [&called](const jwezel::ui::Element &, const jwezel::Event &) {
            called = true;
            return true;
          }
        );
        CHECK_EQ(ftell(inputRead), 20);
        term.runEvent();
        CHECK_EQ(ftell(inputRead), 21);
        CHECK(called);
      }
      SUBCASE("Click with mouse") {
        bool called{false};
        REQUIRE_NE(fputs("\x1b[<0;3;2M", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        CAPTURE(ftell(inputWrite));
        button.onPress(
          [&called](const jwezel::ui::Element &, const jwezel::Event &) {
            called = true;
            return true;
          }
        );
        CHECK_EQ(ftell(inputRead), 20);
        term.runEvent();
        CHECK_EQ(ftell(inputRead), 29);
        CHECK_FALSE(called); // a press alone is not a click
        REQUIRE_NE(fputs("\x1b[<0;3;2m", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK_EQ(ftell(inputRead), 38);
        CHECK(called);
      }
      SUBCASE("Click calls off by moving out") {
        int called{0};
        button.onPress(
          [&called](const jwezel::ui::Element &, const jwezel::Event &) {
            ++called;
            return true;
          }
        );
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<0;3;2M"); // press inside
        send("\x1b[<32;11;2M"); // drag out (motion with the button down)
        send("\x1b[<0;11;2m"); // release outside: the release still reaches the button
        CHECK_EQ(called, 0);
        send("\x1b[<0;3;2m"); // a stray release inside does not click either
        CHECK_EQ(called, 0);
        send("\x1b[<0;11;2M"); // press outside
        send("\x1b[<32;3;2M"); // drag in
        send("\x1b[<0;3;2m"); // release inside
        CHECK_EQ(called, 0);
        send("\x1b[<0;3;2M");
        send("\x1b[<32;4;2M"); // moving inside is fine
        send("\x1b[<0;4;2m");
        CHECK_EQ(called, 1);
        send("\x1b[<64;3;2M"); // the wheel is not a click
        CHECK_EQ(called, 1);
        send("\x1b[<1;3;2M"); // neither is another button
        send("\x1b[<1;3;2m");
        CHECK_EQ(called, 1);
      }
      SUBCASE("Mouse outside") {
        bool called{false};
        REQUIRE_NE(fputs("\x1b[<0;11;2M", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        CAPTURE(ftell(inputWrite));
        button.onPress(
          [&called](const jwezel::ui::Element &, const jwezel::Event &) {
            called = true;
            return true;
          }
        );
        term.runEvent();
        CHECK_FALSE(called);
      }
    }
    SUBCASE("Checkbox") {
      auto checkbox{jwezel::ui::Checkbox(w1, Rectangle{0, 0, 14, 1}, Text{"Remember"}, true)};
      auto test2{test};
      test2.patch(Text{"[✓] Remember"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      CHECK(checkbox.checked());
      CHECK_EQ(checkbox.focusPolicy(), jwezel::ui::FocusPolicy::strong);
      CHECK_EQ(w1.focus(), &checkbox);
      CHECK_EQ(checkbox.preferredSize().x(), Dim{12});
      CHECK_EQ(checkbox.preferredSize().y(), Dim{1});

      SUBCASE("Space toggles it") {
        bool called{false};
        bool state{true};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &event) {
          called = true;
          state = event.as<jwezel::ui::ToggleEvent>().checked();
          return true;
        });
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK_FALSE(checkbox.checked());
        CHECK(called);
        CHECK_FALSE(state);
        auto test3{test};
        test3.patch(Text{"[ ] Remember"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
      }

      SUBCASE("Enter toggles it") {
        REQUIRE_NE(fputs("\r", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK_FALSE(checkbox.checked());
        REQUIRE_NE(fputs("\r", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK(checkbox.checked());
      }

      SUBCASE("Click toggles it") {
        int calls{0};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<0;2;2M"); // press inside: still checked
        CHECK(checkbox.checked());
        CHECK_EQ(calls, 0);
        send("\x1b[<0;2;2m"); // release inside: toggles
        CHECK_FALSE(checkbox.checked());
        CHECK_EQ(calls, 1);
      }

      SUBCASE("Click outside cancels") {
        int calls{0};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<0;2;2M"); // press inside
        send("\x1b[<32;20;2M"); // drag outside
        send("\x1b[<0;20;2m"); // release outside: no toggle
        CHECK(checkbox.checked());
        CHECK_EQ(calls, 0);
        send("\x1b[<0;2;2m"); // stray release inside: no toggle either
        CHECK(checkbox.checked());
        CHECK_EQ(calls, 0);
      }

      SUBCASE("Wheel and other buttons do not toggle") {
        int calls{0};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<64;2;2M"); // wheel up
        send("\x1b[<65;2;2M"); // wheel down
        send("\x1b[<1;2;2M"); // another button
        send("\x1b[<1;2;2m");
        CHECK(checkbox.checked());
        CHECK_EQ(calls, 0);
      }

      SUBCASE("Pressing outside then releasing inside does not toggle") {
        int calls{0};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<0;16;2M"); // press inside the window, outside the checkbox
        send("\x1b[<32;2;2M"); // drag in
        send("\x1b[<0;2;2m"); // release inside: no toggle
        CHECK(checkbox.checked());
        CHECK_EQ(calls, 0);
      }

      SUBCASE("Programmatic checked is silent") {
        int calls{0};
        checkbox.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        checkbox.checked(false);
        CHECK_FALSE(checkbox.checked());
        CHECK_EQ(calls, 0);
        auto test3{test};
        test3.patch(Text{"[ ] Remember"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
      }

      SUBCASE("Caption change resizes") {
        checkbox.caption(Text{"Notify"});
        CHECK_EQ(checkbox.preferredSize().x(), Dim{10});
        auto test3{test};
        test3.patch(Text{"[✓] Notify"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
      }

      SUBCASE("Actions run when toggled") {
        int calls{0};
        jwezel::ui::Action toggleAction{[&calls] {++calls;}};
        checkbox.add(toggleAction);
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK_EQ(calls, 1);
      }
    }
    SUBCASE("Radio button") {
      auto radio{jwezel::ui::RadioButton(w1, Rectangle{0, 0, 14, 1}, Text{"Choice"}, false)};
      auto test2{test};
      test2.patch(Text{"( ) Choice"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      CHECK_FALSE(radio.checked());
      CHECK_EQ(radio.focusPolicy(), jwezel::ui::FocusPolicy::strong);
      CHECK_EQ(w1.focus(), &radio);
      CHECK_EQ(radio.preferredSize().x(), Dim{10});
      CHECK_EQ(radio.preferredSize().y(), Dim{1});

      SUBCASE("Space selects it and a second Space keeps it selected") {
        int calls{0};
        bool state{false};
        radio.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &event) {
          ++calls;
          state = event.as<jwezel::ui::ToggleEvent>().checked();
          return true;
        });
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK(radio.checked());
        CHECK_EQ(calls, 1);
        CHECK(state);
        auto test3{test};
        test3.patch(Text{"(•) Choice"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK(radio.checked());
        CHECK_EQ(calls, 1);
      }

      SUBCASE("Enter selects it") {
        REQUIRE_NE(fputs("\r", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK(radio.checked());
      }

      SUBCASE("Click selects it and clicking again keeps it selected") {
        int calls{0};
        radio.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        auto send{
          [&](const char *input) {
            REQUIRE_NE(fputs(input, inputWrite), EOF);
            REQUIRE_FALSE(fflush(inputWrite));
            term.runEvent();
          }
        };
        send("\x1b[<0;2;2M");
        send("\x1b[<0;2;2m");
        CHECK(radio.checked());
        CHECK_EQ(calls, 1);
        send("\x1b[<0;2;2M");
        send("\x1b[<0;2;2m");
        CHECK(radio.checked());
        CHECK_EQ(calls, 1);
      }

      SUBCASE("Programmatic checked is silent") {
        int calls{0};
        radio.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++calls; return true;});
        radio.checked(true);
        CHECK(radio.checked());
        CHECK_EQ(calls, 0);
        auto test3{test};
        test3.patch(Text{"(•) Choice"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
        radio.checked(false);
        CHECK_FALSE(radio.checked());
        CHECK_EQ(calls, 0);
      }

      SUBCASE("Actions run when selected") {
        int calls{0};
        jwezel::ui::Action selectAction{[&calls] {++calls;}};
        radio.add(selectAction);
        REQUIRE_NE(fputs(" ", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        CHECK_EQ(calls, 1);
      }
    }

    SUBCASE("Button group") {
      auto first{jwezel::ui::RadioButton(w1, Rectangle{0, 0, 12, 1}, Text{"One"})};
      auto second{jwezel::ui::RadioButton(w1, Rectangle{0, 2, 12, 3}, Text{"Two"})};
      auto third{jwezel::ui::RadioButton(w1, Rectangle{0, 4, 12, 5}, Text{"Three"})};
      jwezel::ui::ButtonGroup group{};
      group.add(first);
      group.add(second);
      group.add(third);
      auto send{
        [&](const char *input) {
          REQUIRE_NE(fputs(input, inputWrite), EOF);
          REQUIRE_FALSE(fflush(inputWrite));
          term.runEvent();
        }
      };

      SUBCASE("Programmatic selection is silent and exclusive") {
        int changes{0};
        first.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++changes; return true;});
        second.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &) {++changes; return true;});
        group.select(second);
        CHECK_EQ(group.selected(), &second);
        CHECK_FALSE(first.checked());
        CHECK(second.checked());
        CHECK_FALSE(third.checked());
        CHECK_EQ(changes, 0);
        group.clearSelection();
        CHECK_EQ(group.selected(), nullptr);
        CHECK_FALSE(second.checked());
      }

      SUBCASE("Arrow keys move focus and selection and wrap") {
        int changes{0};
        bool lastState{false};
        auto watch{
          [&](jwezel::ui::RadioButton &radio) {
            radio.onToggle([&](const jwezel::ui::Element &, const jwezel::Event &event) {
              ++changes;
              lastState = event.as<jwezel::ui::ToggleEvent>().checked();
              return true;
            });
          }
        };
        watch(first);
        watch(second);
        watch(third);
        group.select(first);
        send("\x1b[C"); // Right -> second
        CHECK_EQ(w1.focus(), &second);
        CHECK_EQ(group.selected(), &second);
        CHECK_FALSE(first.checked());
        CHECK(second.checked());
        CHECK_EQ(changes, 2); // first false, second true
        CHECK(lastState);
        send("\x1b[D"); // Left -> first
        CHECK_EQ(w1.focus(), &first);
        CHECK_EQ(group.selected(), &first);
        CHECK_EQ(changes, 4);
        send("\x1b[D"); // Left from first wraps to third
        CHECK_EQ(w1.focus(), &third);
        CHECK_EQ(group.selected(), &third);
        CHECK_EQ(changes, 6);
        send("\x1b[A"); // Up -> second
        CHECK_EQ(w1.focus(), &second);
        CHECK_EQ(group.selected(), &second);
      }

      SUBCASE("Tab enters and leaves the group as one stop") {
        auto next{jwezel::ui::Button(w1, Rectangle{0, 6, 8, 7}, Text{"Next"})};
        REQUIRE_EQ(w1.focus(), &first);
        send("\t");
        CHECK_EQ(w1.focus(), &next); // leaves the group
        send("\x1b[Z"); // Shift-Tab enters at the last member
        CHECK_EQ(w1.focus(), &third);
        send("\t");
        CHECK_EQ(w1.focus(), &next);
      }

      SUBCASE("Adding a checked radio keeps the existing selection") {
        group.select(first);
        auto fourth{jwezel::ui::RadioButton(w1, Rectangle{0, 8, 12, 9}, Text{"Four"}, true)};
        group.add(fourth);
        CHECK_EQ(group.selected(), &first);
        CHECK_FALSE(fourth.checked());
        group.remove(second);
        CHECK_FALSE(group.contains(second));
        CHECK_EQ(group.buttons().size(), 3);
      }

      SUBCASE("A radio cannot be in two groups") {
        jwezel::ui::ButtonGroup other{};
        CHECK_THROWS_AS(other.add(first), std::invalid_argument);
        CHECK_EQ(first.group(), &group);
      }

      SUBCASE("Only the newly selected radio triggers actions") {
        int firstActions{0};
        int secondActions{0};
        jwezel::ui::Action firstAction{[&firstActions] {++firstActions;}};
        jwezel::ui::Action secondAction{[&secondActions] {++secondActions;}};
        first.add(firstAction);
        second.add(secondAction);
        group.select(first);
        send("\x1b[C"); // Right -> second
        CHECK_EQ(firstActions, 0);
        CHECK_EQ(secondActions, 1);
      }

      SUBCASE("Selecting a non-member throws") {
        auto stranger{jwezel::ui::RadioButton(w1, Rectangle{0, 6, 12, 7}, Text{"Stranger"})};
        CHECK_THROWS_AS(group.select(stranger), std::invalid_argument);
        CHECK_EQ(group.selected(), nullptr);
      }

      SUBCASE("Checked radio added to an empty group becomes selected") {
        auto only{jwezel::ui::RadioButton(w1, Rectangle{0, 6, 12, 7}, Text{"Only"}, true)};
        jwezel::ui::ButtonGroup empty{};
        empty.add(only);
        CHECK_EQ(empty.selected(), &only);
        CHECK(only.checked());
      }

      SUBCASE("Vector constructor adds in order and rolls back conflicts") {
        auto a{jwezel::ui::RadioButton(w1, Rectangle{0, 6, 12, 7}, Text{"A"})};
        auto b{jwezel::ui::RadioButton(w1, Rectangle{0, 8, 12, 9}, Text{"B"})};
        jwezel::ui::ButtonGroup built{std::vector<jwezel::ui::RadioButton *>{&a, &b}};
        CHECK_EQ(built.selected(), nullptr);
        CHECK_EQ(built.buttons().size(), 2);
        CHECK_EQ(a.group(), &built);
        CHECK_EQ(b.group(), &built);
        auto buildConflicting = [&] {
          jwezel::ui::ButtonGroup conflicting{std::vector<jwezel::ui::RadioButton *>{&third, &a}};
        };
        CHECK_THROWS_AS(buildConflicting(), std::invalid_argument);
        CHECK_EQ(third.group(), &group);
        CHECK_EQ(a.group(), &built);
        auto c{jwezel::ui::RadioButton(w1, Rectangle{0, 10, 12, 11}, Text{"C"})};
        auto buildLaterConflict = [&] {
          jwezel::ui::ButtonGroup conflicting{std::vector<jwezel::ui::RadioButton *>{&c, &a}};
        };
        CHECK_THROWS_AS(buildLaterConflict(), std::invalid_argument);
        CHECK_EQ(c.group(), nullptr);
        CHECK_EQ(a.group(), &built);
      }

      SUBCASE("Destroying a selected radio clears the group selection") {
        {
          jwezel::ui::RadioButton temp{w1, Rectangle{0, 6, 12, 7}, Text{"Temp"}};
          group.add(temp);
          group.select(temp);
          REQUIRE_EQ(group.selected(), &temp);
          CHECK(temp.checked());
        }
        CHECK_EQ(group.selected(), nullptr);
        CHECK_EQ(group.buttons().size(), 3);
      }

      SUBCASE("Destroying the group leaves its radios usable") {
        auto a{jwezel::ui::RadioButton(w1, Rectangle{0, 6, 12, 7}, Text{"A"})};
        auto b{jwezel::ui::RadioButton(w1, Rectangle{0, 8, 12, 9}, Text{"B"})};
        {
          jwezel::ui::ButtonGroup local{};
          local.add(a);
          local.add(b);
          local.select(b);
        }
        CHECK_EQ(a.group(), nullptr);
        CHECK_EQ(b.group(), nullptr);
        CHECK_FALSE(a.checked());
        CHECK(b.checked());
        a.checked(true);
        CHECK(a.checked());
      }

      SUBCASE("Removing a selected radio clears it and allows another group") {
        group.select(second);
        REQUIRE(second.checked());
        group.remove(second);
        CHECK_EQ(group.selected(), nullptr);
        CHECK_FALSE(second.checked());
        CHECK_FALSE(group.contains(second));
        jwezel::ui::ButtonGroup other{};
        other.add(second);
        CHECK_EQ(second.group(), &other);
        other.select(second);
        CHECK(second.checked());
      }

      SUBCASE("Arrow keys skip radios that cannot take focus") {
        group.select(first);
        second.focusPolicy(jwezel::ui::FocusPolicy::none);
        send("\x1b[C"); // Right from first skips second -> third
        CHECK_EQ(w1.focus(), &third);
        CHECK_EQ(group.selected(), &third);
        CHECK_FALSE(second.checked());
        send("\x1b[C"); // Right from third wraps to first, skipping second again
        CHECK_EQ(w1.focus(), &first);
        CHECK_EQ(group.selected(), &first);
        CHECK_FALSE(second.checked());
      }

      SUBCASE("Arrow keys stay put when no other radio can take focus") {
        group.select(first);
        second.focusPolicy(jwezel::ui::FocusPolicy::none);
        third.focusPolicy(jwezel::ui::FocusPolicy::none);
        send("\x1b[C");
        CHECK_EQ(w1.focus(), &first);
        CHECK_EQ(group.selected(), &first);
        CHECK_FALSE(second.checked());
        CHECK_FALSE(third.checked());
      }
    }
    SUBCASE("Tab reaches a checkbox") {
      auto before{jwezel::ui::Button(w1, Rectangle{0, 0, 8, 1}, Text{"Before"})};
      auto checkbox{jwezel::ui::Checkbox(w1, Rectangle{0, 2, 14, 3}, Text{"Remember"}, true)};
      REQUIRE_EQ(w1.focus(), &before);
      REQUIRE_NE(fputs("\t", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_EQ(w1.focus(), &checkbox);
      REQUIRE_NE(fputs("\x1b[Z", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_EQ(w1.focus(), &before);
    }
    SUBCASE("Text input") {
      auto input{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 18, 3}, "Hello")};
      auto test2{test};
      test2.patch(Text{"Hello"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      CHECK_EQ(term.display().caret(), Vector{6, 1});
      SUBCASE("Content alignment moves text and caret together") {
        input.contentAlignment(jwezel::ui::ContentAlignment::center, jwezel::ui::ContentAlignment::center);
        auto centered{test};
        centered.patch(Text{"Hello"}, Vector{7, 2});
        CHECK_EQ(term.display().text(), centered);
        CHECK_EQ(term.display().caret(), Vector{12, 2});

        input.contentAlignment(jwezel::ui::ContentAlignment::end, jwezel::ui::ContentAlignment::end);
        auto atEnd{test};
        atEnd.patch(Text{"Hello"}, Vector{13, 3});
        CHECK_EQ(term.display().text(), atEnd);
        CHECK_EQ(term.display().caret(), Vector{18, 3});
      }
      SUBCASE("Type") {
        REQUIRE_NE(fputs("X", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        auto test3{test};
        test3.patch(Text{"HelloX"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
        CHECK_EQ(input.lines()[0][5], 'X');
        CHECK_EQ(term.display().caret(), Vector{7, 1});
      }
      SUBCASE("Arrow left and type") {
        REQUIRE_NE(fputs("\x1b[D\x1b[D\x1b[DX", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        term.runEvent();
        term.runEvent();
        term.runEvent();
        auto test3{test};
        test3.patch(Text{"HeXllo"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
        CHECK_EQ(input.lines()[0][2], 'X');
        CHECK_EQ(term.display().caret(), Vector{4, 1});
      }
      SUBCASE("Backspace") {
        REQUIRE_NE(fputs("\x7f", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        auto test3{test};
        test3.patch(Text{"Hell"}, Vector{1, 1});
        CHECK_EQ(term.display().text(), test3);
      }
      SUBCASE("Enter accepts") {
        bool called{false};
        REQUIRE_NE(fputs("\x0d", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        input.onAccept(
          [&called](const jwezel::ui::Element &, const jwezel::Event &) {
            called = true;
            return true;
          }
        );
        term.runEvent();
        CHECK(called);
        CHECK_EQ(input.lines().size(), 1);
      }
    }
    SUBCASE("Scrolling input") {
      auto input{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 6, 1}, "HelloWorld")};
      auto test2{test};
      test2.patch(Text{"World"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      REQUIRE_NE(fputs("X", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      auto test3{test};
      test3.patch(Text{"orldX"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test3);
    }
    SUBCASE("Text area") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{0, 0, 18, 3}, "Hello")};
      auto test2{test};
      test2.patch(Text{"Hello"}, Vector{1, 1});
      CHECK_EQ(term.display().text(), test2);
      SUBCASE("Enter inserts newline") {
        REQUIRE_NE(fputs("\x0dWorld", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        term.runEvent();
        term.runEvent();
        term.runEvent();
        term.runEvent();
        term.runEvent();
        auto test3{test};
        test3.patch(Text{"Hello"}, Vector{1, 1});
        test3.patch(Text{"World"}, Vector{1, 2});
        CHECK_EQ(term.display().text(), test3);
        CHECK_EQ(area.lines().size(), 2);
      }
      SUBCASE("Backspace joins lines") {
        REQUIRE_NE(fputs("\x0d\x7f", inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
        term.runEvent();
        CHECK_EQ(area.lines().size(), 1);
        CHECK_EQ(area.lines()[0].size(), 5);
      }
    }
    SUBCASE("Click to focus") {
      auto input1{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 18, 1}, "One")};
      auto input2{jwezel::ui::LineEdit(w1, Rectangle{0, 2, 18, 3}, "Two")};
      REQUIRE_NE(fputs("\x1b[<0;3;4M", inputWrite), EOF); // row 4 (1-based) = display row 3 = content row 2 = input2
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      REQUIRE_NE(fputs("X", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      auto test2{test};
      test2.patch(Text{"One"}, Vector{1, 1});
      test2.patch(Text{"TwoX"}, Vector{1, 3});
      CHECK_EQ(term.display().text(), test2);
      CHECK_EQ(input2.lines()[0][3], 'X');
      CHECK_EQ(input1.lines()[0].size(), 3);
      CHECK_EQ(term.display().caret(), Vector{5, 3});
    }
    CHECK_EQ(term.display().text(), test);
  }

  SUBCASE("Offset window") {
    const Rectangle placement{4, 3, 24, 15};
    auto w1{jwezel::ui::Window(ui_, ' '_C, placement, Text{"Title"}, nullptr, &plain)};
    auto test{Text{' '_C, Vector{20, 12}}};
    test.box();
    test.patch(Text{"Title"}, Vector{1, 0});
    auto input1{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 18, 1}, "One")};
    auto input2{jwezel::ui::LineEdit(w1, Rectangle{0, 2, 18, 3}, "Two")};
    auto button{jwezel::ui::Button(w1, Rectangle{0, 4, 18, 5}, Text{"Ok"})};
    test.patch(Text{"One"}, Vector{1, 1});
    test.patch(Text{"Two"}, Vector{1, 3});
    test.patch(Text{"[ Ok ]"}, Vector{1, 5});
    CHECK_EQ(input1.bounds(), Rectangle{0, 0, 18, 1});
    CHECK_EQ(term.display().text()[placement], test);
    CHECK_EQ(term.display().caret(), Vector{8, 4}); // display position, end of "One"
    SUBCASE("Click to focus") {
      REQUIRE_NE(fputs("\x1b[<0;7;7M", inputWrite), EOF); // window-relative (2, 3), display (6, 6)
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      REQUIRE_NE(fputs("X", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      test.patch(Text{"TwoX"}, Vector{1, 3});
      CHECK_EQ(term.display().text()[placement], test);
      CHECK_EQ(input1.lines()[0].size(), 3);
      CHECK_EQ(input2.lines()[0].size(), 4);
      CHECK_EQ(term.display().caret(), Vector{9, 6});
      std::ifstream written{outputFilename};
      const std::string output_{std::istreambuf_iterator<char>{written}, {}};
      // Hide, paint X at display (8, 6), show again: the cursor ends up right behind X, at the caret (9, 6)
      CHECK(output_.ends_with("\x1b[?25lX\x1b[?25h"));
    }
    SUBCASE("Click button") {
      bool pressed{false};
      button.onPress(
        [&pressed](const jwezel::ui::Element &, const jwezel::Event &) {
          pressed = true;
          return true;
        }
      );
      REQUIRE_NE(fputs("\x1b[<0;7;9M", inputWrite), EOF); // window-relative (2, 5), display (6, 8)
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_FALSE(pressed);
      CHECK_FALSE(term.display().caret()); // a button has no caret
      REQUIRE_NE(fputs("\x1b[<0;7;9m", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK(pressed);
    }
    SUBCASE("Click on focused widget keeps focus") {
      REQUIRE_NE(fputs("\x1b[<0;7;5M", inputWrite), EOF); // display (6,4) is input1
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      REQUIRE_NE(fputs("X", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_EQ(input1.lines()[0].size(), 4);
    }
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    SUBCASE("Click on frame is ignored") {
      send("\x1b[<0;5;4M"); // display (4, 3): top left corner of the window frame
      send("X");
      CHECK_EQ(input1.lines()[0].size(), 4); // focus unchanged
      CHECK_EQ(input2.lines()[0].size(), 3);
    }
    SUBCASE("Covered widget") {
      // Display areas: input1 {5, 4, 23, 5}, input2 {5, 6, 23, 7}
      SUBCASE("Completely covered gets no keyboard input") {
        {
          Window cover{&term, Rectangle{5, 4, 23, 5}, '#'_C};
          term.focus(&w1);
          CHECK_FALSE(term.display().caret()); // the caret is hidden as well
          send("X");
          CHECK_EQ(input1.lines()[0].size(), 3);
        }
        CHECK_EQ(term.display().caret(), Vector{8, 4}); // uncovered: caret is back
        send("X");
        CHECK_EQ(input1.lines()[0].size(), 4);
        CHECK_EQ(term.display().caret(), Vector{9, 4});
      }
      SUBCASE("Partly covered still gets keyboard input") {
        Window cover{&term, Rectangle{15, 4, 23, 5}, '#'_C};
        term.focus(&w1);
        CHECK_EQ(term.display().caret(), Vector{8, 4}); // caret cell itself is visible
        send("X");
        CHECK_EQ(input1.lines()[0].size(), 4);
        CHECK_EQ(term.display().caret(), Vector{9, 4});
      }
      SUBCASE("Caret cell covered") {
        Window cover{&term, Rectangle{8, 4, 23, 5}, '#'_C};
        term.focus(&w1);
        CHECK_FALSE(term.display().caret());
        send("X"); // the widget is still partly visible
        CHECK_EQ(input1.lines()[0].size(), 4);
        CHECK_FALSE(term.display().caret());
      }
      SUBCASE("Click on covered widget is ignored") {
        Window cover{&term, Rectangle{5, 6, 23, 7}, '#'_C};
        term.focus(&w1);
        send("\x1b[<0;7;7M"); // display (6, 6): input2, covered
        send("X");
        CHECK_EQ(input1.lines()[0].size(), 4); // focus did not move
        CHECK_EQ(input2.lines()[0].size(), 3);
      }
      SUBCASE("Click on uncovered part of a widget still focuses it") {
        Window cover{&term, Rectangle{15, 6, 23, 7}, '#'_C};
        term.focus(&w1);
        send("\x1b[<0;7;7M"); // display (6, 6): input2, visible
        send("X");
        CHECK_EQ(input2.lines()[0].size(), 4);
        CHECK_EQ(input1.lines()[0].size(), 3);
      }
    }
    SUBCASE("Two windows") {
      auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{26, 3, 40, 10}, Text{"Other"})};
      auto other{jwezel::ui::LineEdit(w2, Rectangle{0, 0, 12, 1}, "AB")};
      CHECK_EQ(term.focus(), &w2); // the newest window has the focus
      CHECK_EQ(term.display().caret(), Vector{29, 4});
      SUBCASE("Click on widget of another window focuses it") {
        send("\x1b[<0;7;7M"); // display (6, 6): input2 of w1
        CHECK_EQ(term.focus(), &w1);
        CHECK_EQ(w1.focus(), &input2);
        CHECK_EQ(term.display().caret(), Vector{8, 6}); // w2's caret is gone, w1's is shown
        send("X");
        CHECK_EQ(input2.lines()[0].size(), 4);
        CHECK_EQ(other.lines()[0].size(), 2);
        CHECK_EQ(term.display().caret(), Vector{9, 6});
      }
      SUBCASE("Click on frame of another window focuses it") {
        send("\x1b[<0;5;4M"); // display (4, 3): frame of w1
        CHECK_EQ(term.focus(), &w1);
        CHECK_EQ(w1.focus(), &input1); // the focused widget of w1 is unchanged
        CHECK_EQ(term.display().caret(), Vector{8, 4});
        send("X");
        CHECK_EQ(input1.lines()[0].size(), 4);
        CHECK_EQ(other.lines()[0].size(), 2);
      }
      SUBCASE("Click back") {
        send("\x1b[<0;7;7M");
        CHECK_EQ(term.focus(), &w1);
        send("\x1b[<0;30;5M"); // display (29, 4): other
        CHECK_EQ(term.focus(), &w2);
        CHECK_EQ(term.display().caret(), Vector{29, 4});
        send("X");
        CHECK_EQ(other.lines()[0].size(), 3);
        CHECK_EQ(input2.lines()[0].size(), 3);
      }
      SUBCASE("Click on desktop focuses it") {
        send("\x1b[<0;1;1M"); // display (0, 0): bare desktop
        CHECK_EQ(term.focus(), &term.desktop());
        CHECK_FALSE(term.display().caret()); // nothing on the desktop has a caret
        send("X"); // the desktop has no widget to type into
        CHECK_EQ(other.lines()[0].size(), 2);
        CHECK_EQ(input1.lines()[0].size(), 3);
        send("\x1b[<0;30;5M"); // and clicking another window takes the focus away from it
        CHECK_EQ(term.focus(), &w2);
        CHECK_EQ(term.display().caret(), Vector{29, 4});
      }
      SUBCASE("Mouse move does not change focus") {
        send("\x1b[<35;7;7M"); // button-less motion over input2 of w1
        CHECK_EQ(term.focus(), &w2);
      }
      SUBCASE("Press, drag and release stay with the window of the press") {
        int w1Buttons{0}, w1Moves{0}, w2Buttons{0}, w2Moves{0};
        input2.onMouseButton(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++w1Buttons;
            return false;
          }
        );
        input2.onMouseMove(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++w1Moves;
            return false;
          }
        );
        other.onMouseButton(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++w2Buttons;
            return false;
          }
        );
        other.onMouseMove(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++w2Moves;
            return false;
          }
        );
        send("\x1b[<0;7;7M"); // press on input2 of w1
        CHECK_EQ(term.focus(), &w1);
        send("\x1b[<32;31;5M"); // drag over the input of w2
        send("\x1b[<0;31;5m"); // release over it
        CHECK_EQ(w1Buttons, 2); // press and release
        CHECK_EQ(w1Moves, 1);
        CHECK_EQ(w2Buttons, 0);
        CHECK_EQ(w2Moves, 0);
        CHECK_EQ(term.focus(), &w1); // releasing over w2 did not focus it
        send("\x1b[<35;31;5M"); // motion without a button goes to the window under the mouse again
        CHECK_EQ(w2Moves, 1);
        CHECK_EQ(w1Moves, 1);
        send("\x1b[<0;31;5M"); // a new press over w2 is for w2
        CHECK_EQ(term.focus(), &w2);
        CHECK_EQ(w2Buttons, 1);
        send("\x1b[<0;31;5m");
        CHECK_EQ(w2Buttons, 2);
        CHECK_EQ(w1Buttons, 2);
      }
      SUBCASE("Press on frame is not for the widgets it is dragged over") {
        int buttons{0}, moves{0};
        input2.onMouseButton(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++buttons;
            return false;
          }
        );
        input2.onMouseMove(
          [&](const jwezel::ui::Element &, const jwezel::Event &) {
            ++moves;
            return false;
          }
        );
        send("\x1b[<0;5;4M"); // press on the frame of w1
        send("\x1b[<32;7;7M"); // drag over input2
        send("\x1b[<0;7;7m"); // release over it
        CHECK_EQ(buttons, 0);
        CHECK_EQ(moves, 0);
        CHECK_EQ(term.focus(), &w1);
        CHECK_EQ(w1.focus(), &input1);
      }
      SUBCASE("Lost release") {
        send("\x1b[<0;7;7M"); // press on input2 of w1, the release never arrives
        send("\x1b[<0;30;5M"); // the next press starts over, at w2
        CHECK_EQ(term.focus(), &w2);
        send("\x1b[<0;30;5m");
      }
      SUBCASE("Modal window") {
        w2.modal(true); // the newest window is the modal one, and has the focus
        CHECK(w2.modal());
        CHECK_EQ(term.focus(), &w2);
        send("\x1b[<0;7;7M"); // display (6, 6): a widget of w1, which is not modal
        CHECK_EQ(term.focus(), &w2); // the other window did not take the focus while the modal one was open
        send("X"); // the keyboard goes to the modal window
        CHECK_EQ(other.lines()[0].size(), 3);
      }
    }
    SUBCASE("Destroyed focused window hands focus to the desktop") {
      {
        Window extra{&term, Rectangle{26, 3, 40, 10}, '#'_C};
        CHECK_EQ(term.focus(), &extra);
      }
      CHECK_EQ(term.focus(), &term.desktop());
      send("X"); // goes nowhere, but must not crash
      CHECK_EQ(input1.lines()[0].size(), 3);
      send("\x1b[<0;7;7M"); // click on input2 of w1 gets the focus back
      CHECK_EQ(term.focus(), &w1);
      send("X");
      CHECK_EQ(input2.lines()[0].size(), 4);
    }
    SUBCASE("Move window") {
      const Rectangle moved{10, 6, 30, 18};
      w1.move(moved);
      CHECK_EQ(input1.bounds(), Rectangle{0, 0, 18, 1});
      CHECK_EQ(term.display().text()[moved], test);
      REQUIRE_NE(fputs("\x1b[<0;13;10M", inputWrite), EOF); // window-relative (2, 3), display (12, 9)
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      REQUIRE_NE(fputs("X", inputWrite), EOF);
      REQUIRE_FALSE(fflush(inputWrite));
      term.runEvent();
      CHECK_EQ(input2.lines()[0].size(), 4);
      CHECK_EQ(term.display().caret(), Vector{15, 9});
    }
    SUBCASE("Move window carries caret") {
      w1.move(Rectangle{10, 6, 30, 18});
      CHECK_EQ(term.display().caret(), Vector{14, 7});
    }
  }

  SUBCASE("Desktop") {
    auto &desktop{ui_.desktop()};
    desktop.colors(&plain);
    auto input{jwezel::ui::LineEdit(desktop, Rectangle{2, 1, 12, 2}, "Hi")};
    auto button{jwezel::ui::Button(desktop, Rectangle{2, 3, 12, 4}, Text{"Go"})};
    int clicks{0};
    button.onPress(
      [&clicks](const jwezel::ui::Element &, const jwezel::Event &) {
        ++clicks;
        return true;
      }
    );
    auto send{
      [&](const char *input_) {
        REQUIRE_NE(fputs(input_, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    CHECK_EQ(term.focus(), &term.desktop());
    CHECK_EQ(desktop.focus(), &input); // the first widget starts focused, like in any window
    CHECK_EQ(term.display().caret(), Vector{4, 1});
    CHECK_EQ(term.display().text()[Rectangle{2, 1, 4, 2}], Text{"Hi"});
    CHECK_EQ(term.display().text()[Rectangle{2, 3, 8, 4}], Text{"[ Go ]"});
    SUBCASE("Type") {
      send("X");
      CHECK_EQ(input.lines()[0].size(), 3);
      CHECK_EQ(term.display().text()[Rectangle{2, 1, 5, 2}], Text{"HiX"});
      CHECK_EQ(term.display().caret(), Vector{5, 1});
    }
    SUBCASE("Click button") {
      send("\x1b[<0;4;4M"); // display (3, 3)
      CHECK_EQ(clicks, 0);
      CHECK_EQ(desktop.focus(), &button);
      CHECK_FALSE(term.display().caret());
      send("\x1b[<0;4;4m");
      CHECK_EQ(clicks, 1);
    }
    SUBCASE("Click input") {
      send("\x1b[<0;4;4M");
      send("\x1b[<0;4;4m");
      CHECK_EQ(desktop.focus(), &button);
      send("\x1b[<0;4;2M"); // display (3, 1)
      send("\x1b[<0;4;2m");
      CHECK_EQ(desktop.focus(), &input);
      CHECK_EQ(term.display().caret(), Vector{4, 1});
      send("X");
      CHECK_EQ(input.lines()[0].size(), 3);
    }
    SUBCASE("Box") {
      auto box{jwezel::ui::VerticalBox(desktop, Rectangle{0, 5, 10, 9})};
      auto top{jwezel::ui::LineEdit(desktop, "A")};
      box.add(top);
      auto bottom{jwezel::ui::LineEdit(desktop, "B")};
      box.add(bottom);
      CHECK_EQ(top.bounds(), Rectangle{0, 5, 10, 7});
      CHECK_EQ(bottom.bounds(), Rectangle{0, 7, 10, 9});
      CHECK_EQ(term.display().text()[Rectangle{0, 7, 1, 8}], Text{"B"});
      send("\x1b[<0;3;8M"); // display (2, 7): bottom
      CHECK_EQ(desktop.focus(), &bottom);
      send("X");
      CHECK_EQ(bottom.lines()[0].size(), 2);
      CHECK_EQ(top.lines()[0].size(), 1);
      CHECK_EQ(term.display().caret(), Vector{2, 7});
    }
    SUBCASE("Window over the desktop") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{6, 0, 20, 6}, Text{"Title"})};
      auto inner{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 12, 1}, "In")}; // content-relative
      CHECK_EQ(term.focus(), &w1);
      CHECK_EQ(term.display().caret(), Vector{9, 1}); // display = window(7,1) + content(0,0) + caret(2,0)
      send("X");
      CHECK_EQ(inner.lines()[0].size(), 3);
      CHECK_EQ(input.lines()[0].size(), 2);
      send("\x1b[<0;4;2M"); // display (3, 1): the input on the desktop, not covered by the window
      send("\x1b[<0;4;2m");
      CHECK_EQ(term.focus(), &term.desktop());
      CHECK_EQ(term.display().caret(), Vector{4, 1});
      send("Y");
      CHECK_EQ(input.lines()[0].size(), 3);
      CHECK_EQ(inner.lines()[0].size(), 3);
    }
    SUBCASE("Widgets leave when destroyed") {
      {
        auto extra{jwezel::ui::LineEdit(desktop, Rectangle{2, 5, 12, 6}, "Tmp")};
        send("\x1b[<0;4;6M"); // display (3, 5)
        send("\x1b[<0;4;6m");
        CHECK_EQ(desktop.focus(), &extra);
        CHECK_EQ(term.display().caret(), Vector{5, 5});
        CHECK_EQ(desktop.tabChain().size(), 3);
      }
      CHECK_EQ(desktop.focus(), nullptr);
      CHECK_EQ(desktop.tabChain().size(), 2);
      CHECK_FALSE(term.display().caret());
      send("X"); // nowhere to go, must not crash
      send("\x1b[<0;4;6M"); // nor a click where the widget was
      send("\x1b[<0;4;6m");
      CHECK_EQ(input.lines()[0].size(), 2);
    }
  }

  SUBCASE("Desktop layout") {
    Window extra{&term, Rectangle{0, 0, 20, 12}, '#'_C}; // the display, and with it the desktop, is 20 x 12 now
    auto &desktop{ui_.desktop()};
    CHECK_EQ(desktop.bounds(), Rectangle{0, 0, 20, 12});
    auto box{jwezel::ui::VerticalBox(desktop, jwezel::RectangleDefault)};
    auto top{jwezel::ui::LineEdit(desktop, "A")};
    box.add(top);
    auto bottom{jwezel::ui::LineEdit(desktop, "B")};
    box.add(bottom);
    auto fixed{jwezel::ui::Label(desktop, Rectangle{2, 2, 6, 3}, Text{"ok"})};
    CHECK_EQ(box.bounds(), Rectangle{0, 0, 20, 12});
    CHECK_EQ(top.bounds(), Rectangle{0, 0, 20, 6});
    CHECK_EQ(bottom.bounds(), Rectangle{0, 6, 20, 12});
    CHECK_EQ(fixed.bounds(), Rectangle{2, 2, 6, 3});
    SUBCASE("The desktop grows") {
      Window bigger{&term, Rectangle{0, 0, 30, 15}, '#'_C};
      CHECK_EQ(desktop.bounds(), Rectangle{0, 0, 30, 15});
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 30, 15}); // fills the desktop
      CHECK_EQ(top.bounds(), Rectangle{0, 0, 30, 8});
      CHECK_EQ(bottom.bounds(), Rectangle{0, 8, 30, 15});
      CHECK_EQ(fixed.bounds(), Rectangle{2, 2, 6, 3}); // has an area of its own
      CHECK_EQ(top.area(), Rectangle{0, 0, 30, 8});
    }
    SUBCASE("A box with an area of its own does not fill") {
      auto sized{jwezel::ui::HorizontalBox(desktop, Rectangle{1, 1, 11, 5})};
      Window bigger{&term, Rectangle{0, 0, 30, 15}, '#'_C};
      CHECK_EQ(sized.bounds(), Rectangle{1, 1, 11, 5});
    }
  }

  SUBCASE("Window resize") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{2, 1, 22, 13}, Text{"T"})};
    auto box{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
    auto input{jwezel::ui::LineEdit(w1, "Hi")};
    box.add(input);
    auto fixed{jwezel::ui::Label(w1, Rectangle{1, 1, 3, 2}, Text{"ok"})};
    CHECK_EQ(w1.content(), Rectangle{0, 0, 18, 10}); // inside the frame, content-relative
    CHECK_EQ(box.bounds(), Rectangle{0, 0, 18, 10});
    CHECK_EQ(input.bounds(), Rectangle{0, 0, 18, 10});
    CHECK_EQ(w1.text().size(), Vector{20, 12}); // frame is the right size
    SUBCASE("Grow") {
      w1.move(Rectangle{2, 1, 32, 16});
      CHECK_EQ(w1.content(), Rectangle{0, 0, 28, 13}); // content-relative
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 28, 13});
      CHECK_EQ(input.bounds(), Rectangle{0, 0, 28, 13});
      CHECK_EQ(input.area(), Rectangle{1, 1, 29, 14}); // window-relative (bounds + insets)
      CHECK_EQ(fixed.bounds(), Rectangle{1, 1, 3, 2}); // keeps its original content-relative bounds
      CHECK_EQ(w1.text().size(), Vector{30, 15}); // frame resized
      CHECK_EQ(term.display().caret(), Vector{5, 2}); // end of "Hi"
    }
    SUBCASE("Shrink") {
      w1.move(Rectangle{2, 1, 12, 8});
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 8, 5}); // content-relative, window is 10x7, content is 8x5
      CHECK_EQ(input.bounds(), Rectangle{0, 0, 8, 5});
      CHECK_EQ(w1.text().size(), Vector{10, 7}); // frame shrunk
    }
    SUBCASE("Move only") {
      w1.move(Rectangle{6, 4, 26, 16});
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 18, 10}); // content-relative: nothing changed
      CHECK_EQ(input.area(), Rectangle{1, 1, 19, 11}); // window-relative (bounds + insets)
      CHECK_EQ(fixed.area(), Rectangle{2, 2, 4, 3}); // window-relative (bounds + insets)
      CHECK_EQ(term.display().caret(), Vector{9, 5});
    }
    SUBCASE("Moved by the terminal") {
      term.moveWindow(w1, Rectangle{6, 4, 36, 19}); // moved and resized, not through the window
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 28, 13}); // content-relative, window is 30x15, content is 28x13
      CHECK_EQ(input.area(), Rectangle{1, 1, 29, 14}); // window-relative (bounds + insets)
      CHECK_EQ(fixed.area(), Rectangle{2, 2, 4, 3}); // window-relative (bounds + insets)
      CHECK_EQ(w1.text().size(), Vector{30, 15}); // frame resized
    }
    SUBCASE("Without room for content") {
      w1.move(Rectangle{2, 1, 4, 3}); // nothing left inside the frame
      CHECK_EQ(w1.content().width(), 0);
      CHECK_EQ(w1.text().size(), Vector{2, 2});
      w1.move(Rectangle{2, 1, 22, 13}); // and back
      CHECK_EQ(box.bounds(), Rectangle{0, 0, 18, 10}); // content-relative
      CHECK_EQ(input.bounds(), Rectangle{0, 0, 18, 10});
    }
  }

  SUBCASE("Drop down") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 20, 12}, Text{"Title"})};
    const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}, Text{"Cherry"}};
    auto drop{jwezel::ui::DropDown(w1, Rectangle{0, 0, 18, 1}, fruit, 1)}; // content-relative
    auto field{jwezel::ui::LineEdit(w1, Rectangle{0, 2, 18, 3}, "x")}; // content-relative
    auto field2{jwezel::ui::LineEdit(w1, Rectangle{0, 5, 18, 6}, "y")}; // content-relative
    int chosen{0};
    drop.onSelect(
      [&chosen](const jwezel::ui::Element &, const jwezel::Event &) {
        ++chosen;
        return true;
      }
    );
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto padded{[](const std::string &text) {return text + std::string(18 - text.size(), ' ');}};
    auto closed{[&](const std::string &item) {return "[ " + item + std::string(12 - item.size(), ' ') + " ▼ ]";}};
    auto row{
      [&](int line) { // the characters of a row; how it looks is checked separately
        auto result{term.display().text()[Rectangle{1, jwezel::toDim(line), 19, jwezel::toDim(line + 1)}]};
        for (auto &cell: result.data.at(0)) {
          cell.attributes = jwezel::CharAttributes{}; // the content, not how it looks: the highlight, the tint
        }
        return result;
      }
    };
    auto reversed{
      [&](int line) {
        return (term.display().text().data[static_cast<size_t>(line)][1].attributes.attr & jwezel::reverse) != 0;
      }
    };
    CHECK_EQ(drop.selected(), 1);
    CHECK_FALSE(drop.isOpen());
    CHECK_EQ(w1.focus(), &drop);
    CHECK_EQ(row(1), Text{closed("Banana")});
    CHECK_EQ(row(3), Text{padded("x")});
    CHECK_FALSE(term.display().caret());

    SUBCASE("Caption") {
      drop.caption(Text{"Menu"});
      CHECK_EQ(row(1), Text{closed("Menu")});
      CHECK_EQ(drop.selected(), 1); // the caption does not change what is selected
      drop.select(2);
      CHECK_EQ(drop.selected(), 2);
      CHECK_EQ(row(1), Text{closed("Menu")}); // a menu shows what it is called, not the choice
      SUBCASE("The list still shows the items") {
        send(" ");
        CHECK(drop.isOpen());
        CHECK(reversed(4)); // Cherry, the selection
        CHECK_EQ(row(2), Text{padded(" Apple")});
        send("\x1b");
        CHECK_FALSE(drop.isOpen());
      }
      SUBCASE("An empty caption shows the selected item again") {
        drop.caption(Text{});
        CHECK_EQ(row(1), Text{closed("Cherry")});
      }
    }
    SUBCASE("Open") {
      send(" ");
      CHECK(drop.isOpen());
      CHECK_EQ(row(2), Text{padded(" Apple")});
      CHECK_EQ(row(3), Text{padded(" Banana")}); // in front of the field
      CHECK_EQ(row(4), Text{padded(" Cherry")});
      CHECK_EQ(row(5), Text{padded("")});
      CHECK_FALSE(reversed(2));
      CHECK(reversed(3)); // the selected item is highlighted
      CHECK_FALSE(reversed(4));
      SUBCASE("Escape closes without choosing") {
        send("\x1b");
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 1);
        CHECK_EQ(chosen, 0);
        CHECK_EQ(row(3), Text{padded("x")}); // the field is back
      }
      SUBCASE("Enter chooses") {
        send("\x1b[A"); // up
        CHECK(reversed(2));
        CHECK_FALSE(reversed(3));
        send("\x0d");
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 0);
        CHECK_EQ(chosen, 1);
        CHECK_EQ(row(1), Text{closed("Apple")});
        CHECK_EQ(row(3), Text{padded("x")});
      }
      SUBCASE("Space chooses") {
        send("\x1b[B");
        send(" ");
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 2);
        CHECK_EQ(chosen, 1);
      }
      SUBCASE("The highlight stops at the ends") {
        send("\x1b[B");
        send("\x1b[B");
        send("\x1b[B");
        CHECK(reversed(4));
        send("\x1b[H"); // home
        CHECK(reversed(2));
        send("\x1b[A");
        CHECK(reversed(2));
        send("\x1b[F"); // end
        CHECK(reversed(4));
      }
      SUBCASE("Other keys are not for the list") {
        send("X");
        CHECK(drop.isOpen());
        CHECK_EQ(field.lines()[0].size(), 1);
      }
      SUBCASE("Choosing the selected item is a choice too") {
        send("\x0d");
        CHECK_EQ(drop.selected(), 1);
        CHECK_EQ(chosen, 1);
      }
    }
    SUBCASE("Down opens") {
      send("\x1b[B");
      CHECK(drop.isOpen());
    }
    SUBCASE("Other keys do nothing when closed") {
      send("X");
      send("\x1b[A");
      CHECK_FALSE(drop.isOpen());
      CHECK_EQ(field.lines()[0].size(), 1);
    }
    SUBCASE("Mouse") {
      SUBCASE("Click opens, click on an item chooses") {
        send("\x1b[<0;4;2M"); // display (3, 1): the drop down
        CHECK(drop.isOpen());
        send("\x1b[<0;4;2m"); // released over it: stays open
        CHECK(drop.isOpen());
        send("\x1b[<0;4;5M"); // display (3, 4): "Cherry"
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 2);
        CHECK_EQ(chosen, 1);
        send("\x1b[<0;4;5m"); // the release goes nowhere
        CHECK_EQ(chosen, 1);
        CHECK_EQ(row(1), Text{closed("Cherry")});
        CHECK_EQ(field.lines()[0].size(), 1); // nothing has been typed into the field
      }
      SUBCASE("Clicking the drop down again closes") {
        send("\x1b[<0;4;2M");
        send("\x1b[<0;4;2m");
        send("\x1b[<0;4;2M");
        send("\x1b[<0;4;2m");
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(chosen, 0);
      }
      SUBCASE("Press, move to an item and release") {
        send("\x1b[<0;4;2M");
        send("\x1b[<32;4;3M"); // display (3, 2): "Apple"
        CHECK(reversed(2));
        CHECK_FALSE(reversed(3));
        send("\x1b[<32;4;5M"); // "Cherry"
        CHECK(reversed(4));
        send("\x1b[<0;4;5m");
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 2);
        CHECK_EQ(chosen, 1);
      }
      SUBCASE("Press and release elsewhere closes") {
        send("\x1b[<0;4;2M");
        send("\x1b[<32;11;9M");
        send("\x1b[<0;11;9m"); // display (10, 8)
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 1);
        CHECK_EQ(chosen, 0);
      }
      SUBCASE("Motion over the open list highlights") {
        send(" ");
        send("\x1b[<35;4;3M"); // motion without a button over "Apple"
        CHECK(reversed(2));
        CHECK_FALSE(reversed(3));
        send("\x1b[<35;4;2M"); // over the drop down itself: nothing changes
        CHECK(reversed(2));
      }
      SUBCASE("Wheel") {
        send(" ");
        send("\x1b[<65;4;3M"); // wheel down over the list
        CHECK(reversed(4));
        send("\x1b[<64;4;3M"); // wheel up
        CHECK(reversed(3));
        send("\x1b[<64;4;3M");
        CHECK(reversed(2));
        CHECK(drop.isOpen());
        CHECK_EQ(chosen, 0);
      }
      SUBCASE("Wheel does not open or click") {
        send("\x1b[<64;4;2M");
        send("\x1b[<65;4;2M");
        CHECK_FALSE(drop.isOpen());
      }
      SUBCASE("The other buttons do not do anything") {
        send("\x1b[<2;4;2M");
        send("\x1b[<2;4;2m");
        CHECK_FALSE(drop.isOpen());
      }
      SUBCASE("Clicking the frame closes but keeps the focus") {
        send(" ");
        send("\x1b[<0;1;1M"); // display (0, 0)
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(w1.focus(), &drop);
        CHECK_EQ(row(3), Text{padded("x")});
      }
      SUBCASE("Clicking another widget closes and moves the focus") {
        send(" ");
        send("\x1b[<0;4;7M"); // display (3, 6): field2
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(w1.focus(), &field2);
        CHECK_EQ(drop.selected(), 1);
        CHECK_EQ(chosen, 0);
        send("Z");
        CHECK_EQ(field2.lines()[0].size(), 2);
      }
    }
    SUBCASE("Scrolling") {
      std::vector<Text> many;
      for (auto i = 0; i < 12; ++i) {
        many.emplace_back("Item" + std::to_string(i));
      }
      drop.items(many);
      drop.maxRows(3);
      drop.select(0);
      CHECK_EQ(drop.maxRows(), 3);
      send(" ");
      CHECK_EQ(row(2), Text{padded(" Item0")});
      CHECK_EQ(row(4), Text{padded(" Item2")});
      CHECK_EQ(row(5), Text{padded("")}); // only three rows
      send("\x1b[F");
      CHECK_EQ(row(2), Text{padded(" Item9")});
      CHECK_EQ(row(4), Text{padded(" Item11")});
      CHECK(reversed(4));
      send("\x1b[5~"); // page up
      CHECK_EQ(row(2), Text{padded(" Item8")});
      CHECK(reversed(2));
      send("\x1b[<0;4;4M"); // display (3, 3): the middle row, "Item9"
      CHECK_EQ(drop.selected(), 9);
    }
    SUBCASE("The list closes") {
      send(" ");
      REQUIRE(drop.isOpen());
      SUBCASE("When the window loses the focus") {
        auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{22, 3, 38, 8}, Text{"Other"})};
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(row(3), Text{padded("x")});
      }
      SUBCASE("When the focus moves to another widget") {
        w1.focus(&field);
        CHECK_FALSE(drop.isOpen());
      }
      SUBCASE("When the drop down is moved") {
        drop.move(Rectangle{2, 1, 18, 2});
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.bounds(), Rectangle{2, 1, 18, 2});
        CHECK_EQ(row(3), Text{padded("x")});
      }
      SUBCASE("When the items are replaced") {
        drop.items({Text{"Only"}});
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(drop.selected(), 0);
        CHECK_EQ(row(1), Text{closed("Only")});
      }
      SUBCASE("When the window comes back after another was in front") {
        auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{22, 3, 38, 8}, Text{"Other"})};
        send("\x1b[<0;4;2M"); // display (3, 1): back to w1
        CHECK_EQ(term.focus(), &w1);
        CHECK(drop.isOpen()); // this click opened it again
      }
    }
    SUBCASE("Destroyed while open") {
      constexpr jwezel::ui::UiStyle windowPopup{.popupPlacement = jwezel::ui::PopupPlacement::window};
      w1.style(&windowPopup);
      {
        auto temp{jwezel::ui::DropDown(w1, Rectangle{0, 7, 18, 8}, fruit)};
        w1.focus(&temp);
        temp.open();
        CHECK(temp.isOpen());
        CHECK_EQ(row(9), Text{padded(" Apple")});
      }
      CHECK_EQ(w1.focus(), nullptr);
      CHECK_EQ(row(9), Text{padded("")});
      CHECK_EQ(row(8), Text{padded("")});
      send("\x1b[<0;4;10M"); // where the popup was: nothing
      send("\x1b[<0;4;10m");
    }
    SUBCASE("No items") {
      drop.items({});
      CHECK_EQ(drop.selected(), -1);
      CHECK_EQ(row(1), Text{closed("")});
      send(" ");
      CHECK_FALSE(drop.isOpen());
    }
    SUBCASE("Selecting") {
      drop.select(2);
      CHECK_EQ(row(1), Text{closed("Cherry")});
      drop.select(7);
      CHECK_EQ(drop.selected(), 2);
      drop.select(-4);
      CHECK_EQ(drop.selected(), 0);
      CHECK_EQ(chosen, 0); // programmatic selection is not a choice
    }
    SUBCASE("In a box") {
      constexpr jwezel::ui::UiStyle windowPopup{.popupPlacement = jwezel::ui::PopupPlacement::window};
      w1.style(&windowPopup);
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 7, 18, 10})};
      auto first{jwezel::ui::DropDown(w1, fruit, 0)};
      box.add(first);
      auto second{jwezel::ui::DropDown(w1, fruit, 2)};
      box.add(second);
      CHECK_EQ(first.bounds(), Rectangle{0, 7, 18, 9});
      CHECK_EQ(second.bounds(), Rectangle{0, 9, 18, 10});
      CHECK_EQ(row(8), Text{closed("Apple")});
      CHECK_EQ(row(10), Text{closed("Cherry")});
      w1.focus(&second);
      send(" ");
      CHECK(second.isOpen());
      CHECK_EQ(row(11), Text{padded(" Apple")}); // opens below the second one
    }
    SUBCASE("Inside the window") {
      constexpr jwezel::ui::UiStyle insideStyle{.popupPlacement = jwezel::ui::PopupPlacement::inside};
      w1.style(&insideStyle);
      SUBCASE("Below when there is room") {
        send(" "); // the first drop down at row 0
        CHECK(drop.isOpen());
        CHECK_EQ(row(2), Text{padded(" Apple")});
        CHECK_EQ(row(3), Text{padded(" Banana")});
        CHECK_EQ(row(4), Text{padded(" Cherry")});
        send("\x1b");
      }
      SUBCASE("Flipped above when below runs out") {
        // field2 is at content row 5; there are 10 content rows (0–9), so below has 4 rows, above has 5
        w1.focus(&field2);
        send("\t"); // Tab to get back to the drop down from field2 — but let's just open field2's nothing
        // Actually, let's make a drop-down near the bottom
        auto bottom{jwezel::ui::DropDown(w1, Rectangle{0, 8, 18, 9}, fruit, 0)};
        w1.focus(&bottom);
        send(" ");
        CHECK(bottom.isOpen());
        // Content rows 0–9; control at row 8; below has 1 row (row 9), above has 8 rows
        // The popup flips above: 3 items at rows 5, 6, 7
        CHECK_EQ(row(6), Text{padded(" Apple")});
        CHECK_EQ(row(7), Text{padded(" Banana")});
        CHECK_EQ(row(8), Text{padded(" Cherry")});
        send("\x1b");
        CHECK_FALSE(bottom.isOpen());
      }
    }
  }

  SUBCASE("List box") {
    CHECK_EQ(
      jwezel::ui::defaultUiStyle().itemSelectionStyle,
      jwezel::ui::ItemSelectionStyle::highlight
    );
    jwezel::ui::UiStyle overallStyle;
    overallStyle.itemSelectionStyle = jwezel::ui::ItemSelectionStyle::caret;
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 20, 12}, Text{"Title"}, nullptr, nullptr, &overallStyle)};
    auto cancelled{0};
    jwezel::ui::Action cancel{[&cancelled] {++cancelled;}, {jwezel::Key::Escape}};
    w1.add(cancel);
    const auto source{jwezel::ui::listSource(
      []() -> jwezel::i1 {return 3;},
      [](jwezel::i1 index) {return Text{std::to_string(index)};}
    )};
    auto list{jwezel::ui::ListBox<jwezel::i1>{w1, Rectangle{0, 0, 18, 4}, source}}; // content-relative
    std::vector<std::pair<jwezel::ui::ListIndex, bool>> changes;
    std::vector<jwezel::ui::ListIndex> activated;
    std::vector<bool> mouseMoveCauses;
    list.onSelection(
      [&changes, &mouseMoveCauses](const jwezel::ui::Element &, const jwezel::Event &event) {
        const auto &change{event.as<jwezel::ui::SelectionEvent>()};
        changes.emplace_back(change.index(), change.selected());
        mouseMoveCauses.push_back(change.input().type() == jwezel::MouseMoveEvent::type_);
        return true;
      }
    );
    list.onActivate(
      [&activated](const jwezel::ui::Element &, const jwezel::Event &event) {
        activated.push_back(event.as<jwezel::ui::ActivateEvent>().index());
        return true;
      }
    );
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    w1.focus(&list);
    CHECK_EQ(list.itemSelectionStyle(), jwezel::ui::ItemSelectionStyle::caret);
    CHECK_EQ(term.display().text().data[1][1].utf8(), "🢒");
    CHECK_EQ(term.display().text().data[1][2].utf8(), "0"); // a wide caret leaves room for the item text
    send(" ");
    CHECK(list.selected(0));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, true}});
    send("\x1b[B");
    CHECK_EQ(list.current(), 1);
    CHECK_FALSE(list.selected(1)); // moving the current row does not select it in multiple mode
    send(" ");
    send("\x1b[1;2B"); // Shift-Down extends from the selection anchor
    CHECK_EQ(list.current(), 2);
    CHECK(list.selected(2));
    send("\x1b[1;2A"); // and moving back shrinks the range again
    CHECK_EQ(list.current(), 1);
    CHECK_FALSE(list.selected(2));
    send("\x0d");
    CHECK_EQ(changes.size(), 5);
    CHECK_EQ(changes[1], std::pair<jwezel::ui::ListIndex, bool>{0, false});
    CHECK_EQ(changes[2], std::pair<jwezel::ui::ListIndex, bool>{1, true});
    CHECK_EQ(changes[3], std::pair<jwezel::ui::ListIndex, bool>{2, true});
    CHECK_EQ(changes[4], std::pair<jwezel::ui::ListIndex, bool>{2, false});
    CHECK_EQ(activated, std::vector<jwezel::ui::ListIndex>{1});
    CHECK_NE(term.display().text().data[2][1].attributes.attr & jwezel::bold, 0); // current + selected has its own role

    const auto reversed{[&](int line) {
      return (term.display().text().data[static_cast<size_t>(line)][1].attributes.attr & jwezel::reverse) != 0;
    }};
    list.clearSelection();
    list.addSelection(0);
    list.addSelection(2);
    CHECK(reversed(1)); // every selected row is highlighted, not only the current one
    CHECK_FALSE(reversed(2)); // caret mode does not highlight the unselected current row
    CHECK(reversed(3));
    list.itemSelectionStyle(jwezel::ui::ItemSelectionStyle::highlight);
    CHECK_EQ(list.itemSelectionStyle(), jwezel::ui::ItemSelectionStyle::highlight);
    CHECK(reversed(2)); // the per-list override highlights the current row
    list.useUiItemSelectionStyle();
    CHECK_EQ(list.itemSelectionStyle(), jwezel::ui::ItemSelectionStyle::caret);
    CHECK_FALSE(reversed(2));

    list.clearSelection();
    list.current(0);
    list.anchor(0);
    changes.clear();
    w1.focus(&list);
    send("\x1b[1;2B"); // an initial range includes both the anchor row and the row reached
    CHECK(list.selected(0));
    CHECK(list.selected(1));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, true}, {1, true}});
    CHECK_NE(term.display().text().data[2][1].attributes.attr & jwezel::bold, 0);

    changes.clear();
    send(" "); // Space selects only the current row, like a plain click
    CHECK_FALSE(list.selected(0));
    CHECK(list.selected(1));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, false}});

    changes.clear();
    send(" "); // Selecting the already selected current row keeps it selected
    CHECK(list.selected(1));
    CHECK(changes.empty());

    changes.clear();
    send("\x01"); // Ctrl+A selects all
    CHECK(list.selected(0));
    CHECK(list.selected(1));
    CHECK(list.selected(2));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, true}, {2, true}});

    changes.clear();
    send("\x1b"); // Escape clears a nonempty selection before reaching the window action
    CHECK(list.selection().empty());
    CHECK_EQ(cancelled, 0);
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, false}, {1, false}, {2, false}});
    send("\x1b"); // with nothing selected, Escape remains the window's cancel action
    CHECK_EQ(cancelled, 1);

    // A plain drag replaces the selection, then selects the inclusive range under the pointer.
    list.addSelection(0);
    list.addSelection(2);
    list.current(0);
    list.anchor(0);
    changes.clear();
    mouseMoveCauses.clear();
    send("\x1b[<0;3;3M"); // press on row 1
    send("\x1b[<32;3;4M"); // drag to row 2
    send("\x1b[<0;3;4m"); // release ends the gesture
    CHECK_FALSE(list.selected(0));
    CHECK(list.selected(1));
    CHECK(list.selected(2));
    CHECK_EQ(
      changes,
      std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{0, false}, {1, true}, {2, false}, {2, true}}
    );
    CHECK_EQ(mouseMoveCauses, std::vector<bool>{false, false, false, true});

    // Ctrl-drag extends from this gesture's press row, preserving selection outside its range.
    list.clearSelection();
    list.addSelection(1);
    list.current(0);
    list.anchor(0);
    changes.clear();
    mouseMoveCauses.clear();
    send("\x1b[<16;3;4M"); // Ctrl-press on row 2; prior anchor remains row 0
    send("\x1b[<32;3;3M"); // drag back to row 1; the prior anchor must not extend the range
    send("\x1b[<16;3;3m");
    CHECK_FALSE(list.selected(0)); // the previous anchor is not included
    CHECK(list.selected(1));
    CHECK(list.selected(2));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{2, true}});
    CHECK_EQ(mouseMoveCauses, std::vector<bool>{true});

    changes.clear();
    mouseMoveCauses.clear();
    send("\x1b[<16;3;3M"); // Ctrl-click the unselected row 1
    send("\x1b[<16;3;3m");
    CHECK_FALSE(list.selected(1));
    CHECK(list.selected(2));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{1, false}});
    CHECK_EQ(mouseMoveCauses, std::vector<bool>{false});

    changes.clear();
    mouseMoveCauses.clear();
    send("\x1b[<16;3;3M"); // Ctrl-click the unselected row 1
    send("\x1b[<16;3;3m");
    CHECK(list.selected(1));
    CHECK_EQ(changes, std::vector<std::pair<jwezel::ui::ListIndex, bool>>{{1, true}});
    CHECK_EQ(mouseMoveCauses, std::vector<bool>{false});

    auto single{jwezel::ui::ListBox<jwezel::i1>{
      w1, Rectangle{1, 6, 19, 10}, source, jwezel::ui::SelectionMode::single
    }};
    std::vector<std::pair<jwezel::ui::ListIndex, jwezel::ui::ListIndex>> replacements;
    single.onSelect(
      [&replacements](const jwezel::ui::Element &, const jwezel::Event &event) {
        const auto &selection{event.as<jwezel::ui::SelectEvent>()};
        replacements.emplace_back(selection.index(), selection.previous());
        return true;
      }
    );
    w1.focus(&single);
    send("\x1b[B");
    CHECK_EQ(single.current(), 1);
    CHECK(single.selected(1));
    REQUIRE_EQ(replacements.size(), 1);
    CHECK_EQ(replacements[0], std::pair<jwezel::ui::ListIndex, jwezel::ui::ListIndex>{1, 0});
    single.select(2);
    CHECK_EQ(replacements.size(), 1); // programmatic changes are silent

    auto itemCalls{0};
    const auto lazySource{jwezel::ui::listSource(
      []() -> jwezel::i1 {return 100;},
      [&itemCalls](jwezel::i1) {
        ++itemCalls;
        return Text{"row"};
      }
    )};
    auto lazy{jwezel::ui::ListBox<jwezel::i1>{w1, Rectangle{1, 10, 19, 11}, lazySource}};
    lazy.preferredScanLimit(2);
    itemCalls = 0;
    CHECK_EQ(lazy.preferredSize().y(), 8);
    CHECK_EQ(itemCalls, 2); // preferred width does not scan all 100 rows
  }

  SUBCASE("Menu") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 20, 12}, Text{"Title"})};
    auto invoked{0};
    auto unavailableInvoked{0};
    jwezel::ui::Action run{[&invoked] {++invoked;}};
    jwezel::ui::Action unavailable{[&unavailableInvoked] {++unavailableInvoked;}};
    unavailable.enabled(false);
    auto menu{jwezel::ui::Menu{
      w1, Rectangle{1, 1, 14, 2},
      std::vector<jwezel::ui::MenuItem>{{Text{"Run"}, &run}, {Text{"Unavailable"}, &unavailable}}
    }};
    menu.caption(Text{"Actions"});
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    w1.focus(&menu);
    send(" ");
    CHECK(menu.isOpen());
    send("\x1b[B"); // a disabled item is skipped
    send("\x0d");
    CHECK_FALSE(menu.isOpen());
    CHECK_EQ(invoked, 1);
    CHECK_EQ(unavailableInvoked, 0);
    send(" ");
    send("\x1b");
    CHECK_FALSE(menu.isOpen());
    CHECK_EQ(invoked, 1); // Escape closes without triggering an action
  }

  SUBCASE("Menu items and submenus") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 12}, Text{"Title"})};
    auto runCalls{0}, submenuCalls{0}, hotCalls{0};
    jwezel::ui::Action run{[&runCalls] {++runCalls;}};
    jwezel::ui::Action hot{[&hotCalls] {++hotCalls;}, {'\x11'}}; // Ctrl-Q
    jwezel::ui::Action submenuAction{[&submenuCalls] {++submenuCalls;}};
    auto submenu{jwezel::ui::Menu{
      w1, Rectangle{1, 8, 12, 9},
      std::vector<jwezel::ui::MenuItem>{{Text{"Sub action"}, &submenuAction}}
    }};
    auto menu{jwezel::ui::Menu{
      w1, Rectangle{1, 1, 14, 2},
      std::vector<jwezel::ui::MenuItem>{
        {Text{"Run"}, &run, Text{"F5"}},
        jwezel::ui::MenuItem::rule(),
        {Text{"Unavailable"}, nullptr},
        jwezel::ui::MenuItem::withSubmenu(Text{"More"}, submenu),
        {Text{"Hot"}, &hot}
      }
    }};
    menu.caption(Text{"Actions"});
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto shown{[&] {return std::string(term.display().text());}};
    w1.focus(&menu);
    send(" ");
    CHECK(menu.isOpen());
    CHECK_NE(shown().find("Run"), std::string::npos);
    CHECK_NE(shown().find("F5"), std::string::npos); // the hint is on the item's row
    CHECK_NE(shown().find("──"), std::string::npos); // a rule
    CHECK_NE(shown().find("Ctrl-Q"), std::string::npos); // the shortcut of the action is the hint
    send("\x1b[B"); // a rule and a disabled item are skipped
    send("\x1b[C"); // Right opens the submenu
    CHECK(menu.isOpen());
    CHECK(submenu.isOpen());
    send("\x1b[D"); // Left closes the submenu and stays in the parent
    CHECK(menu.isOpen());
    CHECK_FALSE(submenu.isOpen());
    send("\x1b[C");
    send("\x0d"); // choosing the submenu item closes the whole path
    CHECK_EQ(submenuCalls, 1);
    CHECK_EQ(runCalls, 0);
    CHECK_FALSE(menu.isOpen());
    CHECK_FALSE(submenu.isOpen());
    send("\x11"); // an item's shortcut works while the menu is closed
    CHECK_EQ(hotCalls, 1);
  }

  SUBCASE("Menu bar") {
    auto invoked{0};
    jwezel::ui::Action action{[&invoked] {++invoked;}};
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 12}, Text{"Title"})};
    auto first{jwezel::ui::Menu{w1, Rectangle{1, 1, 8, 2}, std::vector<jwezel::ui::MenuItem>{{Text{"One"}, &action}}}};
    auto second{jwezel::ui::Menu{w1, Rectangle{9, 1, 16, 2}, std::vector<jwezel::ui::MenuItem>{{Text{"Two"}, &action}}}};
    jwezel::ui::MenuBar bar{std::vector<jwezel::ui::Menu *>{&first, &second}};
    first.caption(Text{"First"});
    second.caption(Text{"Second"});
    bar.arrange(Rectangle{1, 1, 20, 2});
    bar.accelerate(jwezel::Key::F10);
    bar.mnemonic(second, jwezel::Key::AltT);
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto outside{jwezel::ui::LineEdit{w1, Rectangle{1, 4, 12, 5}, "x"}};
    w1.focus(&outside);
    send("\x1b[21~"); // F10 puts the focus on the bar, at its first menu
    CHECK_EQ(w1.focus(), &first);
    send(" ");
    CHECK(first.isOpen());
    send("\x1b[C"); // Right moves on to the next menu and opens it
    CHECK_EQ(w1.focus(), &second);
    CHECK(second.isOpen());
    CHECK_FALSE(first.isOpen());
    send("\x1b[D");
    CHECK_EQ(w1.focus(), &first);
    CHECK(first.isOpen());
    send("\x1b"); // Escape closes the menu and leaves the focus in the bar
    CHECK_FALSE(first.isOpen());
    CHECK_EQ(w1.focus(), &first);
    send("\x1b[C"); // Left and Right also move between menus while they are closed
    CHECK_EQ(w1.focus(), &second);
    CHECK_FALSE(second.isOpen());
    send("\x1b[D");
    CHECK_EQ(w1.focus(), &first);
    CHECK_FALSE(first.isOpen());
    send("\x0d"); // Enter reopens it
    CHECK(first.isOpen());
    send("\x1b");
    send("\x1bt"); // Alt+T opens the second menu from anywhere in the window
    CHECK(second.isOpen());
    CHECK_EQ(w1.focus(), &second);
    send("\x0d");
    CHECK_EQ(invoked, 1);
  }

  SUBCASE("Focus group") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 12}, Text{"Title"})};
    auto one{jwezel::ui::Button{w1, Rectangle{1, 1, 6, 2}, Text{"One"}}};
    auto two{jwezel::ui::Button{w1, Rectangle{7, 1, 12, 2}, Text{"Two"}}};
    FocusGroup group{std::vector<jwezel::ui::Widget *>{&one, &two}};
    auto outside{jwezel::ui::LineEdit{w1, Rectangle{1, 4, 12, 5}, "x"}};
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    w1.focus(&one);
    send("\t"); // the group is one stop: Tab leaves it
    CHECK_EQ(w1.focus(), &outside);
    send("\t"); // and comes back in at its first member
    CHECK_EQ(w1.focus(), &one);
    send("\x1b[Z"); // Shift-Tab leaves it at the other side
    CHECK_EQ(w1.focus(), &outside);
    CHECK_EQ(group.next(one), &two);
    CHECK_EQ(group.previous(two), &one);
  }

  SUBCASE("Window frame drag and resize") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{2, 1, 20, 10}, Text{"Move"})};
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    // The title bar drags: display (5,1) -> (10,4)
    send("\x1b[<0;6;2M");
    send("\x1b[<32;11;5M");
    send("\x1b[<0;11;5m");
    CHECK_EQ(w1.area(), Rectangle{7, 4, 25, 13});
    // The right border resizes: display x 24 -> 28
    send("\x1b[<0;25;7M");
    send("\x1b[<32;29;7M");
    send("\x1b[<0;29;7m");
    CHECK_EQ(w1.area(), Rectangle{7, 4, 29, 13});
    // The bottom border resizes: display y 12 -> 16
    send("\x1b[<0;11;13M");
    send("\x1b[<32;11;17M");
    send("\x1b[<0;11;17m");
    CHECK_EQ(w1.area(), Rectangle{7, 4, 29, 17});
    // Resizing never makes the client area disappear
    send("\x1b[<0;29;7M");
    send("\x1b[<32;1;7M");
    send("\x1b[<0;1;7m");
    CHECK_EQ(w1.area().x2(), 10); // 7 + one column of client area + two frame columns
  }

  SUBCASE("Window decoration") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto shown{[&](const Rectangle &area) {return term.display().text()[area];}};
    const Rectangle area1{0, 0, 20, 12}, area2{22, 0, 34, 6};
    SUBCASE("The state follows the focus") {
      Recording recording;
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"One"}, &recording)};
      CHECK_EQ(w1.state(), DecorationState::active); // a new window has the focus
      CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{"One"}));
      auto w2{jwezel::ui::Window(ui_, ' '_C, area2, Text{"Two"})};
      CHECK_EQ(w2.state(), DecorationState::active);
      CHECK_EQ(w1.state(), DecorationState::inactive); // and the one that had it has not anymore
      CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{"One"}, true));
      CHECK_EQ(shown(area2), framed(Vector{12, 6}, Text{"Two"}));
      send("\x1b[<0;1;1M"); // click on the frame of the first
      send("\x1b[<0;1;1m");
      CHECK_EQ(w1.state(), DecorationState::active);
      CHECK_EQ(w2.state(), DecorationState::inactive);
      CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{"One"}));
      CHECK_EQ(shown(area2), framed(Vector{12, 6}, Text{"Two"}, true));
      // Only the changes were drawn: once for creation, once for losing the focus, once for getting it back
      using enum DecorationState;
      CHECK_EQ(recording.states, std::vector<DecorationState>{active, inactive, active});
      send("\x1b[<0;2;2M"); // on the content of the focused window: nothing changes
      send("\x1b[<0;2;2m");
      CHECK_EQ(recording.states.size(), 3);
    }
    SUBCASE("The state is back when a window is destroyed and the focus goes to the desktop") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"One"})};
      {
        auto w2{jwezel::ui::Window(ui_, ' '_C, area2, Text{"Two"})};
        CHECK_EQ(w1.state(), DecorationState::inactive);
      }
      CHECK_EQ(term.focus(), &term.desktop()); // the desktop gets it, not the window below
      CHECK_EQ(w1.state(), DecorationState::inactive);
      send("\x1b[<0;2;2M"); // a click makes it active
      send("\x1b[<0;2;2m");
      CHECK_EQ(w1.state(), DecorationState::active);
    }
    SUBCASE("A decoration without a frame") {
      NoFrame none;
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"One"}, &none)};
      CHECK_EQ(w1.content(), Rectangle{0, 0, 20, 12}); // the content has all the room
      CHECK_EQ(shown(area1), Text{' '_C, Vector{20, 12}});
      auto box{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
      auto label{jwezel::ui::Label(w1, Text{"Hi"})};
      box.add(label);
      CHECK_EQ(label.bounds(), Rectangle{0, 0, 20, 12});
      SUBCASE("It can be changed while the window is there") {
        w1.decoration(nullptr);
        CHECK_EQ(&w1.decoration(), &jwezel::ui::defaultDecoration());
        CHECK_EQ(w1.content(), Rectangle{0, 0, 18, 10}); // the content has made room
        CHECK_EQ(label.bounds(), Rectangle{0, 0, 18, 10});
        auto framedWithLabel{framed(Vector{20, 12}, Text{"One"})};
        framedWithLabel.patch(Text{"Hi"}, Vector{1, 1}); // the label content is part of the window text
        CHECK_EQ(w1.text(), framedWithLabel);
        w1.decoration(&none); // and back, which takes the frame away
        CHECK_EQ(label.bounds(), Rectangle{0, 0, 20, 12});
        auto bareWithLabel{Text{' '_C, Vector{20, 12}}};
        bareWithLabel.patch(Text{"Hi"}, Vector{0, 0});
        CHECK_EQ(w1.text(), bareWithLabel);
        auto top{Text{' '_C, Vector{20, 1}}};
        top.patch(Text{"Hi"}, Vector{0, 0}); // only the label is in the top line now
        CHECK_EQ(shown(area1)[Rectangle{0, 0, 20, 1}], top);
      }
    }
    SUBCASE("A decoration chosen for the window") {
      jwezel::ui::BoxDecoration heavy{jwezel::ui::BorderStyle{2, 0, false}, jwezel::ui::BorderStyle{2, 1, false}};
      auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 8, 4}, Text{"Hi"}, &heavy)};
      CHECK_EQ(std::string(shown(Rectangle{0, 0, 8, 4})), "┏Hi━━━━┓\n┃      ┃\n┃      ┃\n┗━━━━━━┛\n");
      auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{10, 0, 18, 4}, Text{"Yo"}, &heavy)};
      CHECK_EQ(std::string(shown(Rectangle{0, 0, 8, 4})), "┏Hi╍╍╍╍┓\n╏      ╏\n╏      ╏\n┗╍╍╍╍╍╍┛\n");
    }
    SUBCASE("Title") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"A long title"})};
      CHECK_EQ(w1.title(), Text{"A long title"});
      w1.title(Text{"Short"});
      CHECK_EQ(w1.title(), Text{"Short"});
      CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{"Short"})); // nothing remains of the old one
      w1.title(Text{});
      CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{}));
    }
    SUBCASE("Colors") {
      const auto cell{[&](jwezel::Dim x, jwezel::Dim y) {return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];}};
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"One"}, nullptr, &paint)};
      CHECK_EQ(&w1.colors(), &paint);
      CHECK_EQ(cell(0, 0).attributes.fg, jwezel::RgbBlue); // frame
      CHECK_EQ(cell(5, 11).attributes.fg, jwezel::RgbBlue);
      CHECK_EQ(cell(1, 0).attributes.fg, jwezel::RgbYellow); // title
      CHECK_EQ(cell(1, 0).attributes.attr, jwezel::bold);
      CHECK_EQ(cell(5, 0).attributes.attr, 0);
      CHECK_EQ(cell(1, 0).rune, 'O');
      CHECK_EQ(cell(5, 5).attributes.fg, jwezel::RgbNone); // content is not touched
      auto w2{jwezel::ui::Window(ui_, ' '_C, area2, Text{"Two"}, nullptr, &paint)};
      CHECK_EQ(cell(0, 0).attributes.fg, jwezel::RgbGray5); // inactive
      CHECK_EQ(cell(1, 0).attributes.fg, jwezel::RgbGray5);
      CHECK_EQ(cell(1, 0).attributes.attr, jwezel::underline); // the bold is gone
      CHECK_EQ(cell(22, 0).attributes.fg, jwezel::RgbBlue); // the other window
      send("\x1b[<0;1;1M"); // back to the first
      send("\x1b[<0;1;1m");
      CHECK_EQ(cell(0, 0).attributes.fg, jwezel::RgbBlue);
      CHECK_EQ(cell(1, 0).attributes.attr, jwezel::bold);
      CHECK_EQ(cell(22, 0).attributes.fg, jwezel::RgbGray5);
      SUBCASE("The style can be changed") {
        w1.colors(nullptr);
        CHECK_EQ(&w1.colors(), &jwezel::ui::defaultColorStyle());
        CHECK_EQ(cell(0, 0).attributes.fg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 0).attributes.attr, 0);
        CHECK_EQ(shown(area1), framed(Vector{20, 12}, Text{"One"}));
        w1.colors(&paint);
        CHECK_EQ(cell(0, 0).attributes.fg, jwezel::RgbBlue);
      }
      SUBCASE("The background shows through the frame") {
        auto w3{jwezel::ui::Window(ui_, Char{' ', jwezel::RgbNone, jwezel::RgbGray2}, Rectangle{22, 8, 34, 14}, Text{"Bg"}, nullptr, &paint)};
        CHECK_EQ(cell(22, 8).attributes.fg, jwezel::RgbBlue);
        CHECK_EQ(cell(22, 8).attributes.bg, jwezel::RgbGray2);
        CHECK_EQ(cell(23, 8).attributes.bg, jwezel::RgbGray2); // title
        CHECK_EQ(cell(25, 11).attributes.bg, jwezel::RgbGray2); // inside
      }
    }
    SUBCASE("Resizing an inactive window") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"One"})};
      auto w2{jwezel::ui::Window(ui_, ' '_C, area2, Text{"Two"})};
      REQUIRE_EQ(w1.state(), DecorationState::inactive);
      w1.move(Rectangle{0, 0, 16, 9});
      CHECK_EQ(shown(Rectangle{0, 0, 16, 9}), framed(Vector{16, 9}, Text{"One"}, true));
      w1.move(Rectangle{0, 0, 21, 14});
      CHECK_EQ(shown(Rectangle{0, 0, 21, 14}), framed(Vector{21, 14}, Text{"One"}, true));
      CHECK_EQ(w1.text(), framed(Vector{21, 14}, Text{"One"}, true));
    }
    SUBCASE("Decorated windows and frames on the desktop") {
      auto &desktop{ui_.desktop()};
      auto frame{jwezel::ui::Frame(desktop, Rectangle{2, 1, 12, 5}, ' '_C, nullptr, nullptr, Text{"F"})};
      CHECK_EQ(frame.state(), DecorationState::inactive);
      CHECK_EQ(shown(Rectangle{2, 1, 12, 5}), framed(Vector{10, 4}, Text{"F"}, true));
      frame.state(DecorationState::active);
      CHECK_EQ(shown(Rectangle{2, 1, 12, 5}), framed(Vector{10, 4}, Text{"F"}));
      frame.title(Text{"Frame"});
      CHECK_EQ(shown(Rectangle{2, 1, 12, 5}), framed(Vector{10, 4}, Text{"Frame"}));
      frame.move(Rectangle{3, 2, 9, 6}); // resized: nothing of the old frame remains
      CHECK_EQ(shown(Rectangle{3, 2, 9, 6}), framed(Vector{6, 4}, Text{"Fram"})); // the title is clipped
      CHECK_EQ(shown(Rectangle{9, 1, 12, 5}), Text{'.'_C, Vector{3, 4}}); // the desktop is back where the frame was
      NoFrame none;
      auto bare{jwezel::ui::Frame(desktop, Rectangle{14, 1, 20, 5}, 'x'_C, &none)};
      CHECK_EQ(shown(Rectangle{14, 1, 20, 5}), Text{'x'_C, Vector{6, 4}});
    }
  }

  SUBCASE("Widget styles") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto click{
      [&](int x, int y) { // display position
        send(std::format("\x1b[<0;{};{}M", x + 1, y + 1).c_str());
        send(std::format("\x1b[<0;{};{}m", x + 1, y + 1).c_str());
      }
    };
    const auto cell{
      [&](jwezel::Dim x, jwezel::Dim y) {return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];}
    };
    auto shown{[&](const Rectangle &area) {return term.display().text()[area];}};
    const Rectangle area1{0, 0, 24, 14};
    const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}, Text{"Cherry"}};
    SUBCASE("Colors") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"T"}, nullptr, &widgetColors)};
      auto button1{jwezel::ui::Button(w1, Rectangle{0, 0, 8, 1}, Text{"OK"})};
      auto button2{jwezel::ui::Button(w1, Rectangle{0, 2, 8, 3}, Text{"No"})};
      auto input{jwezel::ui::LineEdit(w1, Rectangle{0, 4, 18, 5}, "ab")};
      auto label{jwezel::ui::Label(w1, Rectangle{0, 6, 9, 7}, Text{"Hi"})};
      auto drop{jwezel::ui::DropDown(w1, Rectangle{0, 8, 18, 9}, fruit)};
      REQUIRE_EQ(w1.focus(), &button1);
      CHECK_EQ(&w1.colors(), &widgetColors);
      SUBCASE("Roles of the normal and the focused state") {
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbGreen); // button.focus, on the whole button
        CHECK_EQ(cell(8, 1).attributes.fg, jwezel::RgbGreen);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbBlue); // button
        CHECK_EQ(cell(18, 5).attributes.bg, jwezel::RgbGray2); // input, also where there is nothing
        CHECK_EQ(cell(1, 5).attributes.bg, jwezel::RgbGray2); // and under the content
        CHECK_EQ(cell(1, 5).rune, 'a');
        CHECK_EQ(cell(1, 7).attributes.fg, jwezel::RgbYellow); // label
        CHECK_EQ(cell(2, 7).rune, 'i');
        CHECK_EQ(cell(2, 7).attributes.fg, jwezel::RgbYellow);
        CHECK_EQ(cell(5, 7).attributes.fg, jwezel::RgbYellow); // the whole widget
        CHECK_EQ(cell(1, 9).attributes.fg, jwezel::RgbCyan); // dropdown
        CHECK_EQ(cell(17, 9).attributes.fg, jwezel::RgbCyan);
        CHECK_EQ(cell(12, 12).attributes.fg, jwezel::RgbNone); // no widget there
      }
      SUBCASE("The focus follows") {
        click(2, 3);
        CHECK_EQ(w1.focus(), &button2);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbGreen);
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbBlue);
        click(2, 5);
        CHECK_EQ(cell(18, 5).attributes.bg, jwezel::RgbGray5); // input.focus
        CHECK_EQ(cell(1, 5).attributes.bg, jwezel::RgbGray5);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbBlue);
        send("X");
        CHECK_EQ(cell(3, 5).rune, 'X'); // typed characters are in the field as well
        CHECK_EQ(cell(3, 5).attributes.bg, jwezel::RgbGray5);
        click(2, 3);
        CHECK_EQ(cell(18, 5).attributes.bg, jwezel::RgbGray2);
      }
      SUBCASE("A pressed button is in use") {
        send("\x1b[<0;2;4M"); // down on button2
        CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbRed); // button.active
        CHECK_NE(cell(1, 3).attributes.attr & jwezel::reverse, 0);
        CHECK_EQ(cell(8, 3).attributes.bg, jwezel::RgbRed);
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbBlue); // the focus is on button2 now
        send("\x1b[<0;2;4m"); // up: nothing of the active role is left
        CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 3).attributes.attr, 0);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbGreen); // focused
        send("\x1b[<0;2;4M"); // pressed again, then called off
        CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbRed);
        send("\x1b[<32;15;12M");
        send("\x1b[<0;15;12m");
        CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 3).attributes.attr, 0);
      }
      SUBCASE("A window that has not the focus has no focused widget") {
        auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{26, 0, 38, 6}, Text{"B"})};
        CHECK_EQ(w1.focus(), &button1); // still the focused widget of its window
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbBlue); // but it looks like the others
        click(0, 0); // the frame of w1
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbGreen);
      }
      SUBCASE("The drop down") {
        auto origin = w1.contentOrigin();
        auto clientPos = w1.client().area().position();
        auto hostPos = w1.area().position();
        MESSAGE("DEBUG: origin=", origin.x(), ",", origin.y(),
                " clientPos=", clientPos.x(), ",", clientPos.y(),
                " hostPos=", hostPos.x(), ",", hostPos.y(),
                " drop bounds=", drop.area().x1(), ",", drop.area().y1());
        click(1, 9); // opens it
        REQUIRE(drop.isOpen());
        CHECK_EQ(cell(1, 9).attributes.fg, jwezel::RgbMagenta); // dropdown.active
        CHECK_EQ(cell(10, 11).attributes.bg, jwezel::RgbGray3); // popup
        CHECK_EQ(cell(10, 12).attributes.bg, jwezel::RgbGray3);
        CHECK_EQ(cell(5, 10).attributes.bg, jwezel::RgbBlue5); // popup.highlight, on the highlighted item
        CHECK_EQ(cell(5, 10).attributes.fg, jwezel::RgbWhite);
        CHECK_EQ(cell(5, 10).attributes.attr, jwezel::bold);
        CHECK_EQ(cell(17, 10).attributes.bg, jwezel::RgbBlue5); // across the whole row
        send("\x1b[B"); // the highlight moves
        CHECK_EQ(cell(5, 11).attributes.bg, jwezel::RgbBlue5);
        CHECK_EQ(cell(5, 10).attributes.bg, jwezel::RgbGray3); // and leaves nothing behind
        CHECK_EQ(cell(5, 10).attributes.attr, 0);
        CHECK_EQ(cell(5, 10).attributes.fg, jwezel::RgbNone);
        send("\x1b"); // closed
        CHECK_FALSE(drop.isOpen());
        CHECK_EQ(cell(1, 9).attributes.fg, jwezel::RgbCyan); // "dropdown.focus" is not there: "dropdown"
      }
      SUBCASE("The checkbox") {
        auto check{jwezel::ui::Checkbox(w1, Rectangle{0, 10, 14, 11}, Text{"Check"})};
        CHECK_EQ(cell(1, 11).attributes.fg, jwezel::RgbCyan); // checkbox
        click(1, 11); // display position: content (0, 10)
        CHECK_EQ(w1.focus(), &check);
        CHECK_EQ(cell(1, 11).attributes.fg, jwezel::RgbGreen); // checkbox.focus
        send("\x1b[<0;2;12M"); // press: active
        CHECK_EQ(cell(1, 11).attributes.bg, jwezel::RgbRed);
        send("\x1b[<0;2;12m"); // release
        CHECK_EQ(cell(1, 11).attributes.bg, jwezel::RgbNone);
      }
      SUBCASE("The radio button") {
        auto radio{jwezel::ui::RadioButton(w1, Rectangle{0, 10, 14, 11}, Text{"Choice"})};
        CHECK_EQ(cell(1, 11).attributes.fg, jwezel::RgbCyan); // radio
        click(1, 11); // display position: content (0, 10)
        CHECK_EQ(w1.focus(), &radio);
        CHECK_EQ(cell(1, 11).attributes.fg, jwezel::RgbGreen); // radio.focus
        send("\x1b[<0;2;12M"); // press: active
        CHECK_EQ(cell(1, 11).attributes.bg, jwezel::RgbRed);
        send("\x1b[<0;2;12m"); // release
        CHECK_EQ(cell(1, 11).attributes.bg, jwezel::RgbNone);
      }
      SUBCASE("Changing the color style draws everything again") {
        w1.colors(nullptr);
        CHECK_EQ(&w1.colors(), &jwezel::ui::defaultColorStyle());
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbNone);
        CHECK_EQ(cell(18, 5).attributes.bg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 7).attributes.fg, jwezel::RgbNone);
        CHECK_EQ(cell(1, 9).attributes.fg, jwezel::RgbNone);
        CHECK_EQ(std::string(shown(Rectangle{1, 1, 7, 2})), "< OK >\n"); // the glyphs are not colors
        w1.colors(&widgetColors);
        CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbGreen);
        CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbBlue);
        CHECK_EQ(cell(18, 5).attributes.bg, jwezel::RgbGray2);
      }
    }
    SUBCASE("Nested widgets are drawn again") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"T"})};
      auto outer{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
      auto inner{jwezel::ui::HorizontalBox(outer, jwezel::RectangleDefault)};
      auto button{jwezel::ui::Button(w1, Text{"OK"})};
      inner.add(button);
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbNone);
      w1.colors(&widgetColors);
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbGreen); // it is the focused one
    }
    SUBCASE("The colors of the desktop") {
      auto &desktop{ui_.desktop()};
      auto button{jwezel::ui::Button(desktop, Rectangle{2, 1, 10, 2}, Text{"Go"})};
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbNone);
      desktop.colors(&widgetColors);
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbGreen);
      auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{14, 0, 30, 6}, Text{"T"})}; // has its own colors
      auto inner{jwezel::ui::Button(w1, Rectangle{1, 1, 9, 2}, Text{"In"})};
      CHECK_EQ(cell(15, 1).attributes.fg, jwezel::RgbNone);
      CHECK_EQ(cell(2, 1).attributes.fg, jwezel::RgbBlue); // the desktop has not the focus now
    }
    SUBCASE("Glyphs") {
      auto w1{jwezel::ui::Window(ui_, ' '_C, area1, Text{"T"}, nullptr, &plain, &roundStyle)};
      auto button1{jwezel::ui::Button(w1, Rectangle{0, 0, 8, 1}, Text{"OK"})};
      auto button2{jwezel::ui::Button(w1, Rectangle{0, 2, 8, 3}, Text{"No"})};
      auto drop{jwezel::ui::DropDown(w1, Rectangle{0, 8, 18, 9}, fruit, 1)};
      CHECK_EQ(&w1.style(), &roundStyle);
      CHECK_EQ(shown(Rectangle{1, 1, 7, 2}), Text{"< OK >"}); // by state: focused
      CHECK_EQ(shown(Rectangle{1, 3, 7, 4}), Text{"( No )"}); // normal
      SUBCASE("A pressed button") {
        send("\x1b[<0;3;4M");
        CHECK_EQ(shown(Rectangle{1, 3, 7, 4}), Text{"{ No }"});
        CHECK_EQ(shown(Rectangle{1, 1, 7, 2}), Text{"( OK )"});
        send("\x1b[<0;3;4m");
        CHECK_EQ(shown(Rectangle{1, 3, 7, 4}), Text{"< No >"});
      }
      SUBCASE("The drop down") {
        constexpr jwezel::ui::UiStyle windowRound{
          .button = roundStyle.button, .dropDown = roundStyle.dropDown, .popup = roundStyle.popup,
          .popupPlacement = jwezel::ui::PopupPlacement::window
        };
        w1.style(&windowRound);
        const auto plain{[&](const Rectangle &area) {return std::string(shown(area));}}; // without the highlight
        CHECK_EQ(plain(Rectangle{1, 9, 19, 10}), "( Banana       v )\n");
        click(2, 9);
        REQUIRE(drop.isOpen());
        CHECK_EQ(plain(Rectangle{1, 9, 19, 10}), "( Banana       ^ )\n"); // open
        CHECK_EQ(plain(Rectangle{1, 10, 19, 13}), "|Apple           |\n|Banana          |\n|Cherry          |\n");
        send("\x1b");
        CHECK_EQ(plain(Rectangle{1, 9, 19, 10}), "( Banana       v )\n");
      }
      SUBCASE("The popup is as wide as the glyphs and the items need") {
        constexpr jwezel::ui::UiStyle windowRound{
          .button = roundStyle.button, .dropDown = roundStyle.dropDown, .popup = roundStyle.popup,
          .popupPlacement = jwezel::ui::PopupPlacement::window
        };
        w1.style(&windowRound);
        drop.items({Text{"A very long item of the list"}, Text{"B"}});
        click(2, 9);
        REQUIRE(drop.isOpen());
        CHECK_EQ(std::string(shown(Rectangle{1, 10, 31, 11})), "|A very long item of the list|\n"); // 28 + 2
        CHECK_EQ(std::string(shown(Rectangle{1, 11, 31, 12})), "|B                           |\n");
      }
      SUBCASE("The glyphs of the popup can have any width") {
        constexpr jwezel::ui::UiStyle windowWide{
          .popup = wideStyle.popup,
          .popupPlacement = jwezel::ui::PopupPlacement::window
        };
        w1.style(&windowWide);
        drop.items({Text{"A very long item of the list"}, Text{"B"}});
        click(2, 9);
        REQUIRE(drop.isOpen());
        // 2 + 28 + 3 wide: nothing of the item is cut off, nor is the glyph on the right
        CHECK_EQ(std::string(shown(Rectangle{1, 10, 34, 11})), "<<A very long item of the list>>>\n");
        CHECK_EQ(std::string(shown(Rectangle{1, 11, 34, 12})), "<<B                           >>>\n");
        CHECK_EQ(std::string(shown(Rectangle{1, 9, 19, 10})), "[ B            ▼ ]\n"); // default drop down glyphs
      }
      SUBCASE("The style can be changed") {
        w1.style(nullptr);
        CHECK_EQ(&w1.style(), &jwezel::ui::defaultUiStyle());
        CHECK_EQ(shown(Rectangle{1, 1, 7, 2}), Text{"< OK >"}); // the default glyph of a focused button
        CHECK_EQ(shown(Rectangle{1, 3, 7, 4}), Text{"[ No ]"});
        CHECK_EQ(shown(Rectangle{1, 9, 19, 10}), Text{"[ Banana       ▼ ]"});
        w1.style(&roundStyle);
        CHECK_EQ(shown(Rectangle{1, 1, 7, 2}), Text{"< OK >"});
      }
    }
    SUBCASE("The decoration is part of the style") {
      jwezel::ui::BoxDecoration heavy{jwezel::ui::BorderStyle{2, 0, false}, jwezel::ui::BorderStyle{2, 0, false}};
      NoFrame none;
      const jwezel::ui::UiStyle heavyStyle{.decoration = &heavy};
      const Rectangle area{0, 0, 8, 4};
      auto w1{jwezel::ui::Window(ui_, ' '_C, area, Text{"Hi"}, nullptr, nullptr, &heavyStyle)};
      CHECK_EQ(&w1.decoration(), &heavy);
      CHECK_EQ(std::string(shown(area)), "┏Hi━━━━┓\n┃      ┃\n┃      ┃\n┗━━━━━━┛\n");
      SUBCASE("A decoration of the window itself comes first") {
        w1.decoration(&none);
        CHECK_EQ(&w1.decoration(), &none);
        CHECK_EQ(w1.content(), Rectangle{0, 0, 8, 4});
        w1.decoration(nullptr); // the one of the style again
        CHECK_EQ(&w1.decoration(), &heavy);
      }
      SUBCASE("The style can be changed") {
        auto box{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
        auto label{jwezel::ui::Label(w1, Text{"x"})};
        box.add(label);
        const jwezel::ui::UiStyle noFrameStyle{.decoration = &none};
        w1.style(&noFrameStyle);
        CHECK_EQ(w1.content(), Rectangle{0, 0, 8, 4}); // the content has made room
        CHECK_EQ(label.bounds(), Rectangle{0, 0, 8, 4});
        auto bareWithX{Text{' '_C, Vector{8, 4}}};
        bareWithX.patch(Text{"x"}, Vector{0, 0}); // the label content is part of the window text
        CHECK_EQ(w1.text(), bareWithX);
        w1.style(nullptr);
        CHECK_EQ(&w1.decoration(), &jwezel::ui::defaultDecoration());
        CHECK_EQ(label.bounds(), Rectangle{0, 0, 6, 2});
        auto framedWithX{framed(Vector{8, 4}, Text{"Hi"})};
        framedWithX.patch(Text{"x"}, Vector{1, 1});
        CHECK_EQ(w1.text(), framedWithX);
      }
    }
  }

  SUBCASE("Focus tint") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    const auto cell{
      [&](jwezel::Dim x, jwezel::Dim y) {return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];}
    };
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})}; // the default colors
    auto input1{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 18, 1}, "One")};
    auto input2{jwezel::ui::TextArea(w1, Rectangle{0, 2, 18, 4}, "Two")};
    auto button{jwezel::ui::Button(w1, Rectangle{0, 5, 8, 6}, Text{"OK"})};
    auto drop{jwezel::ui::DropDown(w1, Rectangle{0, 7, 18, 8}, std::vector<Text>{Text{"Apple"}})};
    REQUIRE_EQ(w1.focus(), &input1);
    SUBCASE("The field with the focus is tinted all over") {
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbGray5); // under the text
      CHECK_EQ(cell(1, 1).rune, 'O');
      CHECK_EQ(cell(18, 1).attributes.bg, jwezel::RgbGray5); // and where there is none
      CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbNone); // nothing but the background changes
      CHECK_EQ(cell(1, 1).attributes.attr, 0);
      CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbNone); // other fields are not
      CHECK_EQ(cell(18, 4).attributes.bg, jwezel::RgbNone);
      CHECK_EQ(cell(20, 1).attributes.bg, jwezel::RgbNone); // nor is what is next to it
    }
    SUBCASE("It goes where the focus goes") {
      send("\x1b[<0;3;4M"); // down on the text area
      send("\x1b[<0;3;4m");
      REQUIRE_EQ(w1.focus(), &input2);
      CHECK_EQ(cell(1, 3).attributes.bg, jwezel::RgbGray5);
      CHECK_EQ(cell(18, 4).attributes.bg, jwezel::RgbGray5); // all lines of it
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbNone);
      send("X");
      CHECK_EQ(cell(4, 3).rune, 'X');
      CHECK_EQ(cell(4, 3).attributes.bg, jwezel::RgbGray5); // typed characters are in the tinted field
    }
    SUBCASE("A button shows the focus in its brackets and is tinted as well") {
      CHECK_EQ(cell(1, 6).rune, '['); // not the focused widget
      CHECK_EQ(cell(1, 6).attributes.bg, jwezel::RgbNone);
      send("\x1b[<0;3;7M"); // down on the button
      REQUIRE_EQ(w1.focus(), &button);
      CHECK_EQ(cell(1, 6).rune, '<'); // pressed, which is the focused widget as well
      CHECK_EQ(cell(6, 6).rune, '>');
      CHECK_EQ(cell(1, 6).attributes.bg, jwezel::RgbGray5);
      send("\x1b[<0;3;7m");
      CHECK_EQ(std::string(term.display().text()[Rectangle{1, 6, 7, 7}]), "< OK >\n");
      for (jwezel::Dim x = 1; x < 9; ++x) { // the whole button, and nothing else
        CHECK_EQ(cell(x, 6).attributes.bg, jwezel::RgbGray5);
      }
      CHECK_EQ(cell(9, 6).attributes.bg, jwezel::RgbNone);
      CHECK_EQ(cell(1, 6).attributes.fg, jwezel::RgbNone);
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbNone); // and the field is not anymore
      CHECK_EQ(cell(1, 1).rune, 'O');
      send("\x1b[<0;3;2M"); // the focus goes back to the field
      send("\x1b[<0;3;2m");
      CHECK_EQ(std::string(term.display().text()[Rectangle{1, 6, 7, 7}]), "[ OK ]\n");
      CHECK_EQ(cell(1, 6).attributes.bg, jwezel::RgbNone);
    }
    SUBCASE("A drop down is tinted") {
      send("\x1b[<0;3;9M"); // down on it: opens
      REQUIRE_EQ(w1.focus(), &drop);
      REQUIRE(drop.isOpen());
      CHECK_EQ(cell(1, 8).rune, '['); // there is no other glyph for the focus
      for (jwezel::Dim x = 1; x < 19; ++x) { // also while it is open
        CHECK_EQ(cell(x, 8).attributes.bg, jwezel::RgbGray5);
      }
      CHECK_EQ(cell(10, 9).attributes.bg, jwezel::RgbNone); // but not the list
      send("\x1b[<0;3;9m");
      send("\x1b"); // closed
      REQUIRE_FALSE(drop.isOpen());
      CHECK_EQ(cell(1, 8).attributes.bg, jwezel::RgbGray5);
      CHECK_EQ(cell(18, 8).attributes.bg, jwezel::RgbGray5);
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbNone);
      send("\x1b[<0;3;2M"); // the field has the focus
      send("\x1b[<0;3;2m");
      CHECK_EQ(cell(1, 8).attributes.bg, jwezel::RgbNone);
    }
    SUBCASE("A window without the focus does not advertise one") {
      auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{26, 0, 38, 6}, Text{"B"})};
      REQUIRE_EQ(w1.focus(), &input1); // still the focused field of its window
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbNone);
      CHECK_EQ(cell(18, 1).attributes.bg, jwezel::RgbNone);
      send("\x1b[<0;1;1M"); // back to the first window
      send("\x1b[<0;1;1m");
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbGray5);
    }
    SUBCASE("A theme decides") {
      w1.colors(&plain); // without a role for it
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbNone);
      w1.colors(&widgetColors); // with its own
      CHECK_EQ(cell(1, 1).attributes.bg, jwezel::RgbGray5);
      CHECK_EQ(cell(18, 1).attributes.bg, jwezel::RgbGray5);
    }
  }

  SUBCASE("Focus tint on a window with colors") {
    const auto cell{
      [&](jwezel::Dim x, jwezel::Dim y) {return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];}
    };
    // The tint is mixed into the background: it makes it lighter, it does not replace it
    const Char blue{' ', jwezel::RgbNone, jwezel::RgbBlue5};
    auto w1{jwezel::ui::Window(ui_, blue, Rectangle{0, 0, 24, 8}, Text{"T"})};
    auto input1{jwezel::ui::LineEdit(w1, Rectangle{0, 0, 18, 1}, "One", blue)};
    auto input2{jwezel::ui::LineEdit(w1, Rectangle{0, 2, 18, 3}, "Two", blue)};
    CHECK_EQ(cell(18, 1).attributes.bg, jwezel::Rgb(0.25, 0.25, 0.5)); // between blue and gray
    CHECK_EQ(cell(18, 3).attributes.bg, jwezel::RgbBlue5);
    CHECK_EQ(cell(5, 5).attributes.bg, jwezel::RgbBlue5); // the window
  }

  SUBCASE("Keyboard navigation") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto click{
      [&](int x, int y) {
        send(std::format("\x1b[<0;{};{}M", x + 1, y + 1).c_str());
        send(std::format("\x1b[<0;{};{}m", x + 1, y + 1).c_str());
      }
    };
    const std::string tab{"\t"}, shiftTab{"\x1b[Z"}, enter{"\r"}, escape{"\x1b"};
    const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}};
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 34, 14}, Text{"T"}, nullptr, &plain)};
    auto label{jwezel::ui::Label(w1, Rectangle{0, 0, 9, 1}, Text{"Name"})};
    auto entry{jwezel::ui::LineEdit(w1, Rectangle{0, 1, 19, 2}, "a")};
    auto button1{jwezel::ui::Button(w1, Rectangle{0, 3, 7, 4}, Text{"OK"})};
    auto area{jwezel::ui::TextArea(w1, Rectangle{0, 5, 19, 7}, "x")};
    auto drop{jwezel::ui::DropDown(w1, Rectangle{0, 8, 19, 9}, fruit)};
    auto label2{jwezel::ui::Label(w1, Rectangle{21, 0, 29, 1}, Text{"Hi"})};
    auto button2{jwezel::ui::Button(w1, Rectangle{21, 3, 29, 4}, Text{"No"})};
    using jwezel::ui::FocusPolicy;
    using jwezel::ui::Widget;
    SUBCASE("The first widget that can have the focus has it") {
      CHECK_EQ(w1.focus(), &entry); // not the label that was created before it
      CHECK_EQ(label.focusPolicy(), FocusPolicy::none);
      CHECK_EQ(entry.focusPolicy(), FocusPolicy::strong);
      CHECK_EQ(w1.tabChain(), std::vector<Widget *>{&label, &entry, &button1, &area, &drop, &label2, &button2});
    }
    SUBCASE("Tab goes through the widgets in the order they were created") {
      for (Widget *expected: std::vector<Widget *>{&button1, &area, &drop, &button2, &entry, &button1}) { // wraps around
        send(tab.c_str());
        CHECK_EQ(w1.focus(), expected);
      }
    }
    SUBCASE("Shift-Tab goes the other way") {
      for (Widget *expected: std::vector<Widget *>{&button2, &drop, &area, &button1, &entry, &button2}) {
        send(shiftTab.c_str());
        CHECK_EQ(w1.focus(), expected);
      }
    }
    SUBCASE("Tab is not used up by the widgets that have text") {
      send(tab.c_str()); // button
      send(tab.c_str()); // the text area
      REQUIRE_EQ(w1.focus(), &area);
      send(tab.c_str());
      CHECK_EQ(w1.focus(), &drop);
      CHECK_EQ(area.lines()[0].size(), 1); // no Tab character was typed
      CHECK_EQ(entry.lines()[0].size(), 1);
    }
    SUBCASE("Moving the focus closes the list of a drop down") {
      click(2, 9);
      REQUIRE(drop.isOpen());
      send(tab.c_str());
      CHECK_FALSE(drop.isOpen());
      CHECK_EQ(w1.focus(), &button2);
    }
    SUBCASE("Labels do not get the focus by a click either") {
      click(2, 1);
      CHECK_EQ(w1.focus(), &entry);
      click(23, 4); // a button does
      CHECK_EQ(w1.focus(), &button2);
      click(2, 1);
      CHECK_EQ(w1.focus(), &button2);
      CHECK_EQ(term.focus(), &w1); // the window has it anyway
    }
    SUBCASE("Focus policy") {
      SUBCASE("Click only") {
        button1.focusPolicy(FocusPolicy::click);
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &area); // skipped
        click(2, 4);
        CHECK_EQ(w1.focus(), &button1); // but a click gets there
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &area);
      }
      SUBCASE("Tab only") {
        area.focusPolicy(FocusPolicy::tab);
        click(2, 6);
        CHECK_EQ(w1.focus(), &entry); // a click does not
        send(tab.c_str());
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &area); // Tab does
      }
      SUBCASE("None") {
        area.focusPolicy(FocusPolicy::none);
        click(2, 6);
        CHECK_EQ(w1.focus(), &entry); // a click does not give it the focus
        for (Widget *expected: std::vector<Widget *>{&button1, &drop, &button2, &entry}) { // and Tab skips it
          send(tab.c_str());
          CHECK_EQ(w1.focus(), expected);
        }
      }
      SUBCASE("The policy is about the focus, a widget can still be clicked") {
        drop.focusPolicy(FocusPolicy::none);
        click(2, 9);
        CHECK_EQ(w1.focus(), &entry);
        CHECK(drop.isOpen());
        send(tab.c_str()); // the focus moves on, and the list stays: nothing tells the drop down
        CHECK_EQ(w1.focus(), &button1);
      }
      SUBCASE("A widget that cannot have the focus anymore loses it") {
        entry.focusPolicy(FocusPolicy::none);
        CHECK_EQ(w1.focus(), nullptr);
        send(tab.c_str()); // from nowhere to the first
        CHECK_EQ(w1.focus(), &button1);
        entry.focusPolicy(FocusPolicy::strong); // does not take the focus away
        CHECK_EQ(w1.focus(), &button1);
      }
      SUBCASE("A widget that can have the focus gets it if there is none") {
        entry.focusPolicy(FocusPolicy::none);
        REQUIRE_EQ(w1.focus(), nullptr);
        entry.focusPolicy(FocusPolicy::tab);
        CHECK_EQ(w1.focus(), &entry);
      }
      SUBCASE("Nothing that can have the focus") {
        for (Widget *widget: std::vector<Widget *>{&entry, &button1, &area, &drop, &button2}) {
          widget->focusPolicy(FocusPolicy::none);
        }
        CHECK_EQ(w1.focus(), nullptr);
        send(tab.c_str()); // nothing to do, and nothing breaks
        send(shiftTab.c_str());
        CHECK_EQ(w1.focus(), nullptr);
      }
    }
    SUBCASE("Order") {
      SUBCASE("Two widgets") {
        w1.tabOrder(button2, entry); // the entry comes after the second button now
        CHECK_EQ(w1.tabChain(), std::vector<Widget *>{&label, &button1, &area, &drop, &label2, &button2, &entry});
        send(tab.c_str()); // from the entry, which is last now, to the first
        CHECK_EQ(w1.focus(), &button1);
        send(shiftTab.c_str());
        send(shiftTab.c_str());
        CHECK_EQ(w1.focus(), &button2);
      }
      SUBCASE("A sequence is chained like in Qt") {
        w1.tabOrder({&button2, &drop, &area});
        // the first stays where it is, the others come right after it, one after the other
        CHECK_EQ(w1.tabChain(), std::vector<Widget *>{&label, &entry, &button1, &label2, &button2, &drop, &area});
        send(tab.c_str());
        for (Widget *expected: std::vector<Widget *>{&button1, &button2, &drop, &area, &entry}) {
          CHECK_EQ(w1.focus(), expected);
          send(tab.c_str());
        }
      }
      SUBCASE("It stays as it is") {
        w1.tabOrder(entry, entry);
        w1.tabOrder(button1, button1);
        w1.tabOrder({});
        w1.tabOrder({&entry});
        CHECK_EQ(w1.tabChain(), std::vector<Widget *>{&label, &entry, &button1, &area, &drop, &label2, &button2});
      }
      SUBCASE("Only widgets of this window") {
        auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{36, 0, 50, 6}, Text{"B"}, nullptr, &plain)};
        auto stranger{jwezel::ui::Button(w2, Rectangle{1, 1, 8, 2}, Text{"x"})};
        CHECK_THROWS_AS(w1.tabOrder(entry, stranger), std::invalid_argument);
        CHECK_THROWS_AS(w1.tabOrder(stranger, entry), std::invalid_argument);
        CHECK_THROWS_AS(w1.tabOrder({&entry, &stranger}), std::invalid_argument);
        CHECK_EQ(w1.tabChain().size(), 7);
      }
      SUBCASE("Widgets in boxes are where they were created") {
        auto box{jwezel::ui::VerticalBox(w1, Rectangle{22, 6, 33, 12})};
        auto in1{jwezel::ui::Button(w1, Text{"in1"})};
        box.add(in1);
        auto in2{jwezel::ui::Button(w1, Text{"in2"})};
        box.add(in2);
        CHECK_EQ(w1.tabChain().size(), 9);
        CHECK_EQ(w1.tabChain()[7], &in1);
        CHECK_EQ(w1.tabChain()[8], &in2);
        w1.focus(&button2);
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &in1);
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &in2);
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &entry);
      }
      SUBCASE("A widget that is destroyed is not in it anymore") {
        {
          auto temporary{jwezel::ui::Button(w1, Rectangle{22, 6, 30, 7}, Text{"tmp"})};
          CHECK_EQ(w1.tabChain().size(), 8);
          w1.focus(&temporary);
        }
        CHECK_EQ(w1.tabChain().size(), 7);
        CHECK_EQ(w1.focus(), nullptr);
        send(tab.c_str());
        CHECK_EQ(w1.focus(), &entry);
      }
    }
    SUBCASE("A widget that is covered completely is skipped") {
      Window cover{&term, Rectangle{1, 9, 20, 10}, '#'_C}; // over the drop down
      term.focus(&w1);
      REQUIRE_FALSE(drop.tabbable());
      w1.focus(&area);
      send(tab.c_str());
      CHECK_EQ(w1.focus(), &button2);
      send(shiftTab.c_str());
      CHECK_EQ(w1.focus(), &area);
    }
    SUBCASE("A widget that is covered in part is not") {
      Window cover{&term, Rectangle{10, 9, 20, 10}, '#'_C};
      term.focus(&w1);
      w1.focus(&area);
      send(tab.c_str());
      CHECK_EQ(w1.focus(), &drop);
    }
    SUBCASE("Enter and Space press the focused button") {
      auto pressed{0};
      button1.onPress([&pressed](const jwezel::ui::Element &, const jwezel::Event &) {++pressed; return true;});
      send(tab.c_str());
      REQUIRE_EQ(w1.focus(), &button1);
      send(enter.c_str());
      CHECK_EQ(pressed, 1);
      send(" ");
      CHECK_EQ(pressed, 2);
      send("x");
      send(escape.c_str());
      CHECK_EQ(pressed, 2);
    }
  }

  SUBCASE("Actions") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto click{
      [&](int x, int y) {
        send(std::format("\x1b[<0;{};{}M", x + 1, y + 1).c_str());
        send(std::format("\x1b[<0;{};{}m", x + 1, y + 1).c_str());
      }
    };
    using jwezel::Key;
    using jwezel::ui::Action;
    const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}};
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 34, 12}, Text{"T"}, nullptr, &plain)};
    auto entry{jwezel::ui::LineEdit(w1, Rectangle{1, 1, 20, 2}, "a")};
    auto area{jwezel::ui::TextArea(w1, Rectangle{1, 3, 20, 5}, "x")};
    auto button{jwezel::ui::Button(w1, Rectangle{1, 6, 8, 7}, Text{"OK"})};
    auto drop{jwezel::ui::DropDown(w1, Rectangle{1, 8, 20, 9}, fruit)};
    std::string log;
    Action accept{[&log] {log += "accept;";}, {Key::Enter}};
    Action cancel{[&log] {log += "cancel;";}, {Key::Escape}};
    SUBCASE("A hidden action of the window: a default action and a cancel action") {
      w1.add(accept);
      w1.add(cancel);
      REQUIRE_EQ(w1.focus(), &entry);
      send("\r"); // an entry that does nothing with Enter lets the window have it
      CHECK_EQ(log, "accept;");
      send("\x1b");
      CHECK_EQ(log, "accept;cancel;");
      CHECK_EQ(entry.lines()[0].size(), 1); // nothing was typed
    }
    SUBCASE("From any widget that does not use the key") {
      w1.add(accept);
      w1.add(cancel);
      w1.focus(&button);
      send("\x1b");
      CHECK_EQ(log, "cancel;");
      w1.focus(&drop);
      send("\x1b[A"); // up in a closed drop down: nothing, and no action either
      CHECK_EQ(log, "cancel;");
    }
    SUBCASE("What the widget has made use of is not for the window") {
      w1.add(accept);
      w1.add(cancel);
      w1.focus(&drop);
      send("\r"); // opens the list
      REQUIRE(drop.isOpen());
      send("\x1b"); // closes it
      CHECK_FALSE(drop.isOpen());
      CHECK_EQ(log, "");
      send("\x1b"); // nothing is open anymore
      CHECK_EQ(log, "cancel;");
      w1.focus(&area);
      send("\r"); // a new line
      CHECK_EQ(area.lines().size(), 2);
      CHECK_EQ(log, "cancel;");
    }
    SUBCASE("An accept handler of an entry that is for it") {
      w1.add(accept);
      auto handled{true};
      entry.onAccept([&log, &handled](const jwezel::ui::Element &, const jwezel::Event &) {log += "entry;"; return handled;});
      send("\r");
      CHECK_EQ(log, "entry;"); // used up
      handled = false;
      send("\r");
      CHECK_EQ(log, "entry;entry;accept;"); // it did not take care of it, so the window does as well
    }
    SUBCASE("Actions of the widget while it has the focus") {
      Action local{[&log] {log += "local;";}, {Key::F5}};
      Action everywhere{[&log] {log += "window;";}, {Key::F5, Key::F6}};
      entry.add(local);
      w1.add(everywhere);
      send("\x1b[15~"); // F5, in the entry
      CHECK_EQ(log, "local;"); // the widget comes first
      send("\x1b[17~"); // F6
      CHECK_EQ(log, "local;window;");
      w1.focus(&button);
      send("\x1b[15~");
      CHECK_EQ(log, "local;window;window;"); // not in the button
    }
    SUBCASE("A disabled action is passed over") {
      Action second{[&log] {log += "second;";}, {Key::Enter}};
      w1.add(accept);
      w1.add(second);
      accept.enabled(false);
      send("\r");
      CHECK_EQ(log, "second;");
      second.enabled(false);
      send("\r");
      CHECK_EQ(log, "second;");
    }
    SUBCASE("The window can have Tab") {
      Action own{[&log] {log += "tab;";}, {Key::Tab}};
      w1.add(own);
      send("\t");
      CHECK_EQ(log, "tab;");
      CHECK_EQ(w1.focus(), &entry); // it is not for the focus then
      own.enabled(false);
      send("\t");
      CHECK_EQ(w1.focus(), &area);
    }
    SUBCASE("A button triggers its actions when it is pressed") {
      Action press{[&log] {log += "press;";}};
      button.add(press);
      click(2, 7);
      CHECK_EQ(log, "press;");
      send("\r"); // the button has the focus now
      CHECK_EQ(log, "press;press;"); // once for the key, not twice
      send(" ");
      CHECK_EQ(log, "press;press;press;");
      press.enabled(false);
      send("\r");
      CHECK_EQ(log, "press;press;press;");
    }
    SUBCASE("A button and a key are the same action") {
      w1.add(accept);
      button.add(accept);
      click(2, 7);
      CHECK_EQ(log, "accept;");
      w1.focus(&entry);
      send("\r");
      CHECK_EQ(log, "accept;accept;");
    }
    SUBCASE("An action that is destroyed is gone") {
      {
        Action temporary{[&log] {log += "temporary;";}, {Key::F5}};
        w1.add(temporary);
        send("\x1b[15~");
        CHECK_EQ(log, "temporary;");
      }
      send("\x1b[15~"); // nothing there anymore, and nothing breaks
      CHECK_EQ(log, "temporary;");
    }
    SUBCASE("A window that is destroyed lets go of its actions") {
      {
        auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{36, 0, 50, 6}, Text{"B"}, nullptr, &plain)};
        w2.add(accept);
        CHECK_EQ(accept.trigger(), true);
      }
      CHECK(accept.trigger()); // fine
      CHECK_EQ(log, "accept;accept;");
    }
    SUBCASE("The desktop is a window like any other") {
      // nothing has the focus on a desktop without widgets, and the actions are there all the same
      auto &desktop{ui_.desktop()};
      Action quit{[&log] {log += "quit;";}, {'\x03'}};
      desktop.add(quit);
      term.focus(&term.desktop());
      REQUIRE_EQ(term.focus(), &term.desktop());
      send("\x03");
      CHECK_EQ(log, "quit;");
    }
  }

  SUBCASE("Text of input widgets") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    const auto cell{
      [&](jwezel::Dim x, jwezel::Dim y) {return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];}
    };
    const auto shown{[&](const Rectangle &area) {return std::string(term.display().text()[area]);}};
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"}, nullptr, &plain)};
    SUBCASE("The text is the model, in UTF-8") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "caf\xc3\xa9 \xe2\x82\xac\nsecond")};
      CHECK_EQ(area.contents(), "caf\xc3\xa9 \xe2\x82\xac\nsecond");
      CHECK_EQ(area.lines().size(), 2);
      CHECK_EQ(area.lines()[0].size(), 6); // characters, not bytes
      CHECK_EQ(area.lines()[0][3], U'\u00e9');
      CHECK_EQ(area.cursor(), Vector{6, 1}); // behind the text
      CHECK_EQ(cell(5, 2).rune, U'\u00e9'); // what is on the display is made from it
      CHECK_EQ(cell(7, 2).rune, U'\u20ac');
      send("\x1b[A"); // up, to the first line
      send("\x1b[F"); // End
      CHECK_EQ(area.cursor(), Vector{6, 0}); // one step for a character that is more than one byte
      send("\x7f"); // Backspace
      CHECK_EQ(area.contents(), "caf\xc3\xa9 \nsecond"); // the euro sign is gone, as a whole
      send("\x1b[D");
      send("\x1b[D");
      send("\x7f"); // before the é: the f
      CHECK_EQ(area.contents(), "ca\xc3\xa9 \nsecond");
    }
    SUBCASE("Editing changes the text, and it is the text that is edited") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "ab")};
      send("X");
      CHECK_EQ(area.contents(), "abX");
      send("\r");
      CHECK_EQ(area.contents(), "abX\n");
      CHECK_EQ(area.lines().size(), 2);
      send("y");
      CHECK_EQ(area.contents(), "abX\ny");
      send("\x1b[H"); // Home
      send("\x7f"); // Backspace at the beginning: the lines are one again
      CHECK_EQ(area.contents(), "abXy");
      CHECK_EQ(area.cursor(), Vector{3, 0});
      send("\x1b[3~"); // Delete
      CHECK_EQ(area.contents(), "abX");
      send("\r");
      send("\r");
      send("\x1b[A");
      send("\x1b[3~"); // at the end of a line, the next is joined
      CHECK_EQ(area.contents(), "abX\n");
    }
    SUBCASE("Nothing is read from what is shown: the text does not have to fit") {
      auto input{jwezel::ui::LineEdit(w1, Rectangle{1, 1, 7, 2}, "HelloWorld")}; // 6 wide
      CHECK_EQ(input.contents(), "HelloWorld");
      CHECK_EQ(std::string(input.text()), "World \n"); // the inherited one: what is shown
      CHECK_EQ(input.lines()[0].size(), 10);
      CHECK_EQ(shown(Rectangle{2, 2, 8, 3}), "World \n"); // the end, with room for the cursor
      CHECK_EQ(input.scroll(), Vector{5, 0});
      send("\x1b[H");
      CHECK_EQ(shown(Rectangle{2, 2, 8, 3}), "HelloW\n");
      CHECK_EQ(input.contents(), "HelloWorld");
    }
    SUBCASE("Replacing the text") {
      auto input{jwezel::ui::LineEdit(w1, Rectangle{1, 1, 7, 2}, "HelloWorld")};
      input.contents("Hi");
      CHECK_EQ(input.contents(), "Hi");
      CHECK_EQ(input.cursor(), Vector{2, 0}); // behind it
      CHECK_EQ(input.scroll(), Vector{0, 0}); // and the widget has been scrolled back
      CHECK_EQ(shown(Rectangle{2, 2, 8, 3}), "Hi    \n"); // nothing of the old text is left
      input.contents("");
      CHECK_EQ(input.lines().size(), 1);
      CHECK_EQ(shown(Rectangle{2, 2, 8, 3}), "      \n");
      CHECK_EQ(term.display().caret(), Vector{2, 2});
      send("x");
      CHECK_EQ(input.contents(), "x");
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 3, 19, 5}, "a")};
      area.contents("one\ntwo\nthree\nfour"); // more lines than there are rows
      CHECK_EQ(area.cursor(), Vector{4, 3});
      CHECK_EQ(area.scroll(), Vector{0, 2});
      CHECK_EQ(shown(Rectangle{2, 4, 20, 6}), "three            │\nfour             █\n");
    }
    SUBCASE("A zero-width layout area does not scroll text off the left edge") {
      auto box{jwezel::ui::VerticalBox(w1, Rectangle{1, 1, 1, 4})};
      auto input{jwezel::ui::LineEdit(w1)};
      box.add(input);
      CHECK_EQ(input.scroll(), Vector{0, 0});
      box.move(Rectangle{1, 1, 20, 4});
      send("x");
      CHECK_EQ(input.contents(), "x");
      CHECK_EQ(cell(2, 2).rune, U'x');
    }
    SUBCASE("Page Up and Page Down") {
      std::string document;
      for (auto i = 0; i < 20; ++i) {
        document += (i? "\n": "") + std::format("line {:02}", i) + (i % 5 == 0? " and a longer tail": "");
      }
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, document)}; // 4 rows, 20 lines
      auto rows{
        [&] { // the content lines that are shown; the last row is the horizontal scrollbar
          std::vector<std::string> result;
          for (jwezel::Dim row = 2; row < 5; ++row) {
            result.push_back(shown(Rectangle{2, row, 9, jwezel::toDim(row + 1)}));
          }
          return result;
        }
      };
      using Rows = std::vector<std::string>;
      const std::string pageUp{"\x1b[5~"}, pageDown{"\x1b[6~"};
      // The long line needs a horizontal bar, so the viewport is 17 columns and 3 rows; a page is 3 lines
      CHECK_EQ(area.cursor(), Vector{7, 19}); // at the end of the text
      CHECK_EQ(area.scroll().x(), 0);
      CHECK_EQ(area.scroll().y(), 17);
      CHECK_EQ(rows(), Rows{"line 17\n", "line 18\n", "line 19\n"});
      send(pageUp.c_str());
      CHECK_EQ(area.cursor(), Vector{7, 16}); // a page up: it stays in the bottom row of the area
      CHECK_EQ(area.scroll(), Vector{0, 14});
      CHECK_EQ(rows(), Rows{"line 14\n", "line 15\n", "line 16\n"});
      CHECK_EQ(term.display().caret(), Vector{9, 4});
      for (auto i = 0; i < 4; ++i) {
        send(pageUp.c_str());
      }
      CHECK_EQ(area.cursor(), Vector{7, 4});
      CHECK_EQ(area.scroll(), Vector{0, 2});
      CHECK_EQ(rows(), Rows{"line 02\n", "line 03\n", "line 04\n"});
      send(pageUp.c_str());
      CHECK_EQ(area.cursor(), Vector{7, 1});
      CHECK_EQ(area.scroll(), Vector{0, 0});
      CHECK_EQ(rows(), Rows{"line 00\n", "line 01\n", "line 02\n"});
      send(pageUp.c_str()); // not beyond the beginning
      CHECK_EQ(area.cursor(), Vector{7, 0});
      CHECK_EQ(area.scroll(), Vector{0, 0});
      send(pageDown.c_str());
      CHECK_EQ(area.cursor(), Vector{7, 3});
      CHECK_EQ(area.scroll(), Vector{0, 3}); // the cursor is in the first row, as it was
      CHECK_EQ(rows(), Rows{"line 03\n", "line 04\n", "line 05\n"});
      for (auto i = 0; i < 3; ++i) {
        send(pageDown.c_str());
      }
      CHECK_EQ(area.cursor(), Vector{7, 12});
      CHECK_EQ(area.scroll(), Vector{0, 12});
      for (auto i = 0; i < 2; ++i) {
        send(pageDown.c_str());
      }
      CHECK_EQ(area.cursor(), Vector{7, 18});
      CHECK_EQ(area.scroll(), Vector{0, 17});
      send(pageDown.c_str()); // the last page: to the last line, and the area shows the last lines
      CHECK_EQ(area.cursor(), Vector{7, 19});
      CHECK_EQ(area.scroll(), Vector{0, 17});
      CHECK_EQ(rows(), Rows{"line 17\n", "line 18\n", "line 19\n"});
      send(pageDown.c_str());
      CHECK_EQ(area.cursor(), Vector{7, 19});
      CHECK_EQ(area.contents().substr(0, 7), "line 00"); // nothing was typed or deleted by all that
      CHECK_EQ(area.lines().size(), 20);
    }
    SUBCASE("The column does not go beyond the end of the line") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 3}, "a long first line\nb\nlong again, the third\nd")};
      send("\x1b[A"); // the third line
      send("\x1b[F"); // its end
      CHECK_EQ(area.cursor(), Vector{21, 2});
      send("\x1b[5~"); // a page is one line here: the first horizontal scrollbar takes a row
      CHECK_EQ(area.cursor(), Vector{1, 1});
      CHECK_EQ(area.scroll().y(), 1);
      send("\x1b[6~"); // and back to a longer one: the column stays where it was
      CHECK_EQ(area.cursor(), Vector{1, 2});
      send("\x1b[B"); // the last line is "d"
      send("\x1b[6~");
      CHECK_EQ(area.cursor(), Vector{1, 3});
    }
    SUBCASE("A text that is shorter than a page") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "one\ntwo\nthree")};
      send("\x1b[5~");
      CHECK_EQ(area.cursor().y(), 0);
      CHECK_EQ(area.scroll(), Vector{0, 0});
      send("\x1b[6~");
      CHECK_EQ(area.cursor().y(), 2);
      CHECK_EQ(area.scroll(), Vector{0, 0}); // all of it is shown anyway
      CHECK_EQ(shown(Rectangle{2, 2, 7, 3}), "one  \n");
    }
    SUBCASE("An area with a single row") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 2}, "a\nb\nc")};
      send("\x1b[5~"); // a page is one line
      CHECK_EQ(area.cursor().y(), 1);
      CHECK_EQ(area.scroll().y(), 1);
      send("\x1b[5~");
      CHECK_EQ(area.cursor().y(), 0);
      CHECK_EQ(area.scroll().y(), 0);
    }
    SUBCASE("A line has no pages, so the window can have the keys") {
      using jwezel::Key;
      auto count{0};
      jwezel::ui::Action paging{[&count] {++count;}, {Key::PageUp, Key::PageDown}};
      w1.add(paging);
      auto input{jwezel::ui::LineEdit(w1, Rectangle{1, 1, 19, 2}, "single line")};
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 3, 19, 5}, "a\nb\nc\nd")};
      send("\x1b[5~");
      send("\x1b[6~");
      CHECK_EQ(count, 2); // the line did not use them
      CHECK_EQ(input.cursor(), Vector{11, 0});
      w1.focus(&area);
      send("\x1b[5~");
      CHECK_EQ(count, 2); // the text area did
      CHECK_EQ(area.cursor().y(), 1);
    }
  }

  SUBCASE("Typed events") {
    using jwezel::Key, jwezel::KeyEvent, jwezel::MouseAction, jwezel::MouseButtonEvent, jwezel::MouseMoveEvent;
    using jwezel::ui::AcceptEvent, jwezel::ui::PressEvent, jwezel::ui::SelectEvent, jwezel::ui::UiEvent;
    using jwezel::ui::Element;
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"}, nullptr, &plain)};
    const std::vector<Text> fruit{Text{"Apple"}, Text{"Banana"}, Text{"Cherry"}};
    SUBCASE("Press") {
      auto button{jwezel::ui::Button(w1, Rectangle{1, 1, 10, 2}, Text{"OK"})};
      std::vector<const Element *> sources;
      std::vector<const UiEvent::Cause *> causes;
      std::vector<std::string> kinds;
      std::vector<jwezel::Unicode> keys;
      std::vector<jwezel::Vector> positions;
      button.onPress(
        [&](const Element &element, const jwezel::Event &event) {
          const auto &press{event.as<PressEvent>()};
          sources.push_back(&element);
          kinds.emplace_back(press.input().typeName());
          if (const auto *key{std::get_if<KeyEvent>(&press.cause())}; key) {
            keys.push_back(key->key());
          }
          if (const auto *mouse{std::get_if<MouseButtonEvent>(&press.cause())}; mouse) {
            positions.push_back(mouse->position());
            CHECK(mouse->action() == MouseAction::Up); // a click is the release
          }
          return true;
        }
      );
      SUBCASE("By key") {
        send(" ");
        send("\x0d");
        CHECK_EQ(kinds, std::vector<std::string>{"KeyEvent", "KeyEvent"});
        CHECK_EQ(keys, std::vector<jwezel::Unicode>{' ', Key::Enter});
        CHECK(positions.empty());
        CHECK_EQ(sources, std::vector<const Element *>{&button, &button});
      }
      SUBCASE("By mouse") {
        send("\x1b[<0;3;3M");
        CHECK(kinds.empty()); // the press is not what is reported
        send("\x1b[<0;3;3m");
        CHECK_EQ(kinds, std::vector<std::string>{"MouseButtonEvent"});
        CHECK_EQ(positions, std::vector<jwezel::Vector>{Vector{1, 1}}); // relative to the content of the window
        CHECK(keys.empty());
      }
      SUBCASE("The event is a value, which stays valid") {
        std::vector<PressEvent> kept;
        button.onPress(
          [&kept](const Element &, const jwezel::Event &event) {
            kept.push_back(event.as<PressEvent>()); // a copy
            return false;
          }
        );
        send("x");
        send(" ");
        REQUIRE_EQ(kept.size(), 1);
        const auto *key{std::get_if<KeyEvent>(&kept[0].cause())};
        REQUIRE_NE(key, nullptr);
        CHECK_EQ(key->key(), ' ');
      }
      SUBCASE("All handlers are told, whatever they return") {
        std::string order;
        button.onPress([&order](const Element &, const jwezel::Event &) {order += "b"; return false;});
        button.onPress([&order](const Element &, const jwezel::Event &) {order += "c"; return true;});
        button.onPress([&order](const Element &, const jwezel::Event &) {order += "d"; return false;});
        send(" ");
        CHECK_EQ(order, "bcd");
        CHECK_EQ(keys.size(), 1); // and the first one
      }
      SUBCASE("A handler that is added while the event is told does not get it") {
        auto late{0};
        auto added{false};
        button.onPress(
          [&](const Element &, const jwezel::Event &) {
            if (not added) {
              added = true;
              button.onPress([&late](const Element &, const jwezel::Event &) {++late; return false;});
            }
            return false;
          }
        );
        send(" ");
        CHECK_EQ(late, 0);
        send(" ");
        CHECK_EQ(late, 1);
      }
      SUBCASE("Handlers are told about their kind of event only") {
        auto accepted{0};
        auto selected{0};
        auto entry{jwezel::ui::LineEdit(w1, Rectangle{1, 3, 19, 4}, "text")};
        auto drop{jwezel::ui::DropDown(w1, Rectangle{1, 5, 19, 6}, fruit)};
        entry.onAccept([&accepted](const Element &, const jwezel::Event &) {++accepted; return true;});
        drop.onSelect([&selected](const Element &, const jwezel::Event &) {++selected; return true;});
        send(" "); // the button has the focus
        CHECK_EQ(kinds.size(), 1);
        CHECK_EQ(accepted, 0);
        CHECK_EQ(selected, 0);
      }
    }
    SUBCASE("Select") {
      auto drop{jwezel::ui::DropDown(w1, Rectangle{1, 1, 19, 2}, fruit, 1)};
      std::vector<SelectEvent> chosen;
      std::vector<jwezel::ui::ListIndex> selectedWhenTold;
      drop.onSelect(
        [&](const Element &, const jwezel::Event &event) {
          chosen.push_back(event.as<SelectEvent>());
          selectedWhenTold.push_back(drop.selected());
          return true;
        }
      );
      SUBCASE("By key") {
        send(" ");
        send("\x1b[A");
        send("\x0d");
        REQUIRE_EQ(chosen.size(), 1);
        CHECK_EQ(chosen[0].index(), 0);
        CHECK_EQ(chosen[0].previous(), 1);
        CHECK_EQ(std::string(chosen[0].item()), "Apple\n");
        CHECK(chosen[0].changed());
        CHECK_EQ(selectedWhenTold[0], 0); // the drop down has selected it already
        const auto *key{std::get_if<KeyEvent>(&chosen[0].cause())};
        REQUIRE_NE(key, nullptr);
        CHECK_EQ(key->key(), Key::Enter);
        CHECK_EQ(std::string(chosen[0].input().typeName()), "KeyEvent");
      }
      SUBCASE("The same item again is not a change") {
        send(" ");
        send("\x0d");
        REQUIRE_EQ(chosen.size(), 1);
        CHECK_EQ(chosen[0].index(), 1);
        CHECK_EQ(chosen[0].previous(), 1);
        CHECK_EQ(std::string(chosen[0].item()), "Banana\n");
        CHECK_FALSE(chosen[0].changed());
      }
      SUBCASE("By mouse") {
        send("\x1b[<0;3;3M"); // opens the list
        CHECK(chosen.empty());
        send("\x1b[<0;3;6M"); // the third item: Cherry
        REQUIRE_EQ(chosen.size(), 1);
        CHECK_EQ(chosen[0].index(), 2);
        CHECK_EQ(chosen[0].previous(), 1);
        CHECK_EQ(std::string(chosen[0].item()), "Cherry\n");
        const auto *mouse{std::get_if<MouseButtonEvent>(&chosen[0].cause())};
        REQUIRE_NE(mouse, nullptr);
        CHECK_EQ(mouse->position(), Vector{1, 4});
      }
      SUBCASE("Escape chooses nothing") {
        send(" ");
        send("\x1b");
        CHECK(chosen.empty());
      }
      SUBCASE("Select without the user does not tell") {
        drop.select(2);
        CHECK(chosen.empty());
      }
    }
    SUBCASE("Accept") {
      auto entry{jwezel::ui::LineEdit(w1, Rectangle{1, 1, 19, 2}, "caf\xc3\xa9")};
      std::vector<AcceptEvent> accepted;
      entry.onAccept(
        [&accepted](const Element &, const jwezel::Event &event) {
          accepted.push_back(event.as<AcceptEvent>());
          return true;
        }
      );
      send("!");
      send("\x0d");
      REQUIRE_EQ(accepted.size(), 1);
      CHECK_EQ(accepted[0].text(), "caf\xc3\xa9!"); // what it was then
      const auto *key{std::get_if<KeyEvent>(&accepted[0].cause())};
      REQUIRE_NE(key, nullptr);
      CHECK_EQ(key->key(), Key::Enter);
      send("?");
      CHECK_EQ(accepted[0].text(), "caf\xc3\xa9!"); // and it is still that
      send("\x0d");
      REQUIRE_EQ(accepted.size(), 2);
      CHECK_EQ(accepted[1].text(), "caf\xc3\xa9!?");
      SUBCASE("A text area does not accept") {
        auto area{jwezel::ui::TextArea(w1, Rectangle{1, 3, 19, 6}, "a")};
        area.onAccept([&accepted](const Element &, const jwezel::Event &event) {accepted.push_back(event.as<AcceptEvent>()); return true;});
        w1.focus(&area);
        send("\x0d");
        CHECK_EQ(accepted.size(), 2); // a new line was inserted instead
        CHECK_EQ(area.contents(), "a\n");
      }
    }
    SUBCASE("The kinds") {
      CHECK_NE(PressEvent::type_, AcceptEvent::type_);
      CHECK_NE(PressEvent::type_, SelectEvent::type_);
      CHECK_NE(AcceptEvent::type_, SelectEvent::type_);
      CHECK_NE(PressEvent::type_, UiEvent::type_);
      CHECK_EQ(std::string{SelectEvent::typeName_}, "SelectEvent");
      const jwezel::Event press{new PressEvent{UiEvent::Cause{KeyEvent{'a'}}}};
      CHECK(press.is<PressEvent>());
      CHECK(press.is<UiEvent>()); // all of them are
      CHECK_FALSE(press.is<SelectEvent>());
      CHECK_THROWS_AS((void)press.as<SelectEvent>(), std::logic_error);
      CHECK_EQ(std::string(press.typeName()), "PressEvent");
    }
    SUBCASE("Key and mouse input have a cause") {
      CHECK_NOTHROW((void)UiEvent::causeOf(jwezel::Event{new KeyEvent{'a'}}));
      CHECK_NOTHROW(
        (void)UiEvent::causeOf(
          jwezel::Event{
            new MouseButtonEvent{
              jwezel::MouseButton::Button1,
              jwezel::MouseModifiers{},
              Vector{1, 1},
              jwezel::MouseAction::Down
            }
          }
        )
      );
      CHECK_NOTHROW((void)UiEvent::causeOf(jwezel::Event{new MouseMoveEvent{Vector{1, 1}}}));
      CHECK_THROWS_AS((void)UiEvent::causeOf(jwezel::Event{}), std::logic_error);
    }
    SUBCASE("The generic registration is the one of the input events") {
      auto button{jwezel::ui::Button(w1, Rectangle{1, 1, 10, 2}, Text{"OK"})};
      auto keys{0};
      button.on<KeyEvent>([&keys](const Element &, const jwezel::Event &event) {keys += event.is<KeyEvent>(); return false;});
      send("a");
      CHECK_EQ(keys, 1);
    }
  }

  SUBCASE("Scrollbars") {
    auto send{
      [&](const char *input) {
        REQUIRE_NE(fputs(input, inputWrite), EOF);
        REQUIRE_FALSE(fflush(inputWrite));
        term.runEvent();
      }
    };
    const auto glyph{
      [&](jwezel::Dim x, jwezel::Dim y) {
        return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)].rune;
      }
    };
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"}, nullptr, &plain)};

    SUBCASE("Standalone bar") {
      auto bar{jwezel::ui::ScrollBar(w1, Rectangle{2, 1, 3, 9})};
      std::vector<Dim> offsets;
      bar.onScroll(
        [&offsets](const jwezel::ui::Element &, const jwezel::Event &event) {
          offsets.push_back(event.as<jwezel::ui::ScrollEvent>().offset());
          return true;
        }
      );
      bar.set(20, 4, 0);
      CHECK_EQ(glyph(3, 2), U'█'); // 8 rows, 4 of 20 visible: thumb 2 at the top
      CHECK_EQ(glyph(3, 3), U'█');
      CHECK_EQ(glyph(3, 4), U'│');
      send("\x1b[<65;4;3M"); // wheel down over the bar
      CHECK_EQ(bar.offset(), 1);
      REQUIRE_EQ(offsets.size(), 1);
      CHECK_EQ(offsets.back(), 1);
      send("\x1b[<0;4;4M"); // press on the thumb at row 1
      send("\x1b[<32;4;8M"); // drag it down to row 5
      CHECK_EQ(bar.offset(), 12);
      send("\x1b[<0;4;8m");
      REQUIRE_EQ(offsets.size(), 2);
      CHECK_EQ(offsets.back(), 12);
      send("\x1b[<0;4;3M"); // click the track before the thumb
      send("\x1b[<0;4;3m");
      CHECK_EQ(bar.offset(), 8); // one page (4 rows) back
      CHECK_EQ(offsets.back(), 8);
      bar.set(20, 0, 99); // nothing visible, offset clamped
      CHECK_EQ(bar.offset(), 20);
    }

    SUBCASE("List box") {
      std::vector<Text> items;
      for (int i = 0; i < 10; ++i) {
        items.emplace_back(std::format("Item {}", i));
      }
      auto list{jwezel::ui::ListBox(w1, Rectangle{1, 1, 15, 5}, jwezel::ui::listSource(items))};
      CHECK_EQ(list.current(), 0);
      CHECK_EQ(glyph(15, 2), U'█'); // 4 rows, 4 of 10 visible: thumb 2 at the top
      CHECK_EQ(glyph(15, 3), U'█');
      CHECK_EQ(glyph(15, 4), U'│');
      send("\x1b[<0;16;5M"); // click the track after the thumb
      send("\x1b[<0;16;5m");
      CHECK_EQ(list.first(), 4); // one page (4 rows)
      CHECK_EQ(list.current(), 0); // the bar does not move the current item
      CHECK(list.selection().empty());
      send("\x1b[<0;16;4M"); // press the thumb at its row 1
      send("\x1b[<32;16;2M"); // drag above the widget: to the top
      send("\x1b[<0;16;2m");
      CHECK_EQ(list.first(), 0);
      CHECK_EQ(list.current(), 0);
      CHECK_EQ(list.preferredSize(), (Vector{9, 8})); // the bar column is part of the width for overflowing content
    }

    SUBCASE("Drop down popup") {
      std::vector<Text> items;
      for (int i = 0; i < 10; ++i) {
        items.emplace_back(std::format("Item {}", i));
      }
      auto drop{jwezel::ui::DropDown(w1, Rectangle{1, 1, 13, 2}, items)};
      drop.maxRows(5);
      w1.focus(&drop);
      send("\x1b[B"); // open with Down
      REQUIRE(drop.isOpen());
      // popup is 12 + 1 columns wide, 5 rows at content (1, 2): bar at display x 14, rows 3..7
      CHECK_EQ(glyph(14, 3), U'█');
      CHECK_EQ(glyph(14, 5), U'█');
      CHECK_EQ(glyph(14, 6), U'│');
      CHECK_EQ(glyph(8, 3), U'0'); // item "Item 0" is not covered
      send("\x1b[<0;15;7M"); // click the track after the thumb
      send("\x1b[<0;15;7m");
      CHECK_EQ(glyph(8, 3), U'5'); // the popup scrolled to "Item 5"
      CHECK_EQ(drop.selected(), 0);
      send("\x1b"); // close
      CHECK_FALSE(drop.isOpen());
    }

    SUBCASE("Menu popup") {
      std::vector<jwezel::ui::MenuItem> items(10);
      for (int i = 0; i < 10; ++i) {
        items[static_cast<size_t>(i)].text = Text{std::format("Item {}", i)};
      }
      auto menu{jwezel::ui::Menu(w1, Rectangle{1, 1, 11, 2}, items)};
      menu.maxRows(4);
      menu.open();
      REQUIRE(menu.isOpen());
      CHECK_EQ(glyph(12, 3), U'█'); // 4 rows, 4 of 10 visible: thumb 2 at the top
      CHECK_EQ(glyph(12, 4), U'█');
      CHECK_EQ(glyph(12, 5), U'│');
    }

    SUBCASE("Text area") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "one\ntwo\nthree\nfour\nfive\nsix")};
      CHECK_EQ(area.scroll(), (Vector{0, 2})); // the caret is at the end, visible
      CHECK_EQ(glyph(19, 2), U'│'); // 4 rows, 4 of 6 visible: thumb 3 at offset 2
      CHECK_EQ(glyph(19, 5), U'█');
      send("\x1b[<64;3;3M"); // wheel up over the text area
      CHECK_EQ(area.scroll(), (Vector{0, 1}));
      CHECK_EQ(area.cursor(), (Vector{3, 5}));
      CHECK_FALSE(term.display().caret()); // the caret is scrolled out of view
      send("\x1b[<64;3;3M");
      CHECK_EQ(area.scroll(), (Vector{0, 0}));
      CHECK_EQ(glyph(2, 2), U'o');
      send("\x1b[<0;20;4M"); // press on the thumb at row 1
      send("\x1b[<32;20;5M"); // drag to row 2: the end
      CHECK_EQ(area.scroll(), (Vector{0, 2}));
      CHECK_EQ(area.cursor(), (Vector{3, 5}));
      send("\x1b[<0;20;5m");
      send("X"); // a key pulls the caret back into view and edits there
      CHECK_EQ(area.contents(), "one\ntwo\nthree\nfour\nfive\nsixX");
      CHECK_EQ(area.cursor(), (Vector{4, 5}));
    }

    SUBCASE("Text area horizontal bar") {
      auto area{
        jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "a very long line that does not fit\nshort")
      };
      CHECK_EQ(area.scroll(), (Vector{0, 0}));
      // the 2 lines fit in 4 rows, but the long line needs a horizontal bar in row 3
      CHECK_EQ(glyph(2, 5), U'█');  // 18 columns, 18 of 35 visible: thumb 9 at the left
      CHECK_EQ(glyph(10, 5), U'█');
      CHECK_EQ(glyph(11, 5), U'─');
      send("\x1b[<0;7;6M"); // press the thumb at column 4
      send("\x1b[<32;16;6M"); // drag to column 13
      CHECK_EQ(area.scroll().x(), 17); // the end
      CHECK_EQ(area.cursor(), (Vector{5, 1}));
      send("\x1b[<0;16;6m");
      CHECK_EQ(glyph(11, 5), U'█'); // thumb 9 at the right
      CHECK_EQ(glyph(2, 5), U'─');
    }

    SUBCASE("Text area exact width") {
      auto area{jwezel::ui::TextArea(w1, Rectangle{1, 1, 11, 3}, "abcdefghij")}; // 10 columns, 2 rows
      CHECK_EQ(area.scroll().y(), 0);
      CHECK_EQ(glyph(11, 2), U' '); // the line fits the viewport exactly: no vertical bar
      CHECK_EQ(glyph(2, 3), U' '); // and no horizontal bar in the last row
    }

    SUBCASE("Text area with both bars") {
      auto area{
        jwezel::ui::TextArea(w1, Rectangle{1, 1, 19, 5}, "one\ntwo\nthree\nfour\nfive\nsix and a long tail")
      };
      // 18x4, six lines and a 19-column line: the viewport is 17x3
      CHECK_EQ(area.scroll(), (Vector{3, 3}));
      CHECK_EQ(glyph(19, 2), U'│'); // vertical: thumb 2 of 6 at offset 3 starts at row 1
      CHECK_EQ(glyph(19, 3), U'█');
      CHECK_EQ(glyph(19, 4), U'█');
      CHECK_EQ(glyph(2, 5), U'─');  // horizontal: thumb 14 of 20 at offset 3 starts at column 3
      CHECK_EQ(glyph(5, 5), U'█');
      CHECK_EQ(glyph(18, 5), U'█');
      CHECK_EQ(glyph(19, 5), U' '); // the corner below the vertical bar is not painted
    }

    SUBCASE("Clipped inside popup") {
      auto w2{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 14, 8}, Text{"S"}, nullptr, &plain)};
      std::vector<Text> items;
      for (int i = 0; i < 4; ++i) {
        items.emplace_back(std::format("Item {}", i));
      }
      auto drop{jwezel::ui::DropDown(w2, Rectangle{1, 2, 12, 3}, items)};
      w2.focus(&drop);
      term.focus(&w2);
      send("\x1b[B");
      REQUIRE(drop.isOpen());
      // The 12x6 content shows a popup of 3 rows: it needs a bar even though all 4 items fit into maxRows
      CHECK_EQ(glyph(13, 4), U'█');
      CHECK_EQ(glyph(13, 5), U'█');
      CHECK_EQ(glyph(13, 6), U'│');
      CHECK_EQ(glyph(12, 4), U' '); // the right glyph of the item is not covered by the bar
      send("\x1b");
    }
  }

  SUBCASE("Widgets attach directly to the host surface") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{2, 1, 22, 13}, Text{"T"})};
    auto outer{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
    auto inner{jwezel::ui::HorizontalBox(outer, jwezel::RectangleDefault)};
    auto label{jwezel::ui::Label(w1, Text{"A"})};
    inner.add(label);
    auto entry{jwezel::ui::LineEdit(w1, "x")};
    inner.add(entry);
    auto direct{jwezel::ui::Label(w1, Rectangle{0, 1, 5, 2}, Text{"D"})};
    CHECK_EQ(label.root(), &w1);
    CHECK_EQ(label.surface(), &w1.client().content());
    CHECK_EQ(label.layoutParent(), &inner);
    CHECK_EQ(entry.layoutParent(), &inner);
    CHECK_EQ(entry.surface(), &w1.client().content());
    CHECK_EQ(direct.layoutParent(), nullptr);
    CHECK_EQ(direct.surface(), &w1.client().content());
    CHECK_EQ(direct.bounds(), (Rectangle{0, 1, 5, 2}));
    CHECK_EQ(w1.tabChain().size(), 3);
    direct.move(Rectangle{1, 2, 6, 3});
    CHECK_EQ(direct.bounds(), (Rectangle{1, 2, 6, 3}));
    {
      auto temporary{jwezel::ui::Button(w1, Rectangle{0, 3, 4, 4}, Text{"B"})};
      CHECK_EQ(w1.tabChain().size(), 4);
    }
    CHECK_EQ(w1.tabChain().size(), 3);
  }

  SUBCASE("Root restyle reaches direct and layout-hosted widgets") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})};
    auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 2, 10, 4})};
    auto direct{jwezel::ui::Label(w1, Rectangle{0, 0, 6, 1}, Text{"D"})};
    auto nested{jwezel::ui::Label(w1, Text{"N"})};
    box.add(nested);
    const auto cell{
      [&](jwezel::Dim x, jwezel::Dim y) -> Char {
        return term.display().text().data[static_cast<size_t>(y)][static_cast<size_t>(x)];
      }
    };
    CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbNone);
    CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbNone);
    w1.colors(&widgetColors);
    CHECK_EQ(cell(1, 1).attributes.fg, jwezel::RgbYellow);
    CHECK_EQ(cell(1, 3).attributes.fg, jwezel::RgbYellow);
  }

  SUBCASE("A root-level layout box detaches from host geometry when destroyed") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{2, 1, 22, 13}, Text{"T"})};
    {
      auto box{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
      auto label{jwezel::ui::Label(w1, Text{"A"})};
      box.add(label);
      CHECK_EQ(box.bounds(), w1.content());
      w1.move(Rectangle{2, 1, 32, 16});
      CHECK_EQ(box.bounds(), w1.content());
      CHECK_EQ(label.bounds(), w1.content());
    }
    w1.move(Rectangle{2, 1, 12, 8});
    CHECK_EQ(w1.content(), Rectangle{0, 0, 8, 5});
    CHECK_EQ(w1.focus(), nullptr);
  }

  SUBCASE("A host-created box added to another layout keeps its parent-assigned area") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})};
    auto outer{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 10, 4})};
    auto nested{jwezel::ui::VerticalBox(w1, jwezel::RectangleDefault)};
    outer.add(nested);
    auto label{jwezel::ui::Label(w1, Text{"A"})};
    nested.add(label);
    CHECK_EQ(nested.bounds(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(label.bounds(), (Rectangle{0, 0, 10, 4}));
    const auto items{std::vector<Text>{Text{"Apple"}, Text{"Pear"}}};
    auto drop{jwezel::ui::DropDown(w1, Rectangle{12, 1, 18, 2}, items)};
    drop.open();
    REQUIRE(drop.isOpen());
    CHECK_EQ(nested.bounds(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(label.bounds(), (Rectangle{0, 0, 10, 4}));
  }

  SUBCASE("Box layout does not move a child whose area did not change") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})};
    auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 10, 4})};
    auto child{CountingElement(Rectangle{0, 0, 0, 0})};
    box.add(child);
    const auto movesAfterAdd{child.moves};
    box.layout();
    box.layout();
    CHECK_EQ(child.moves, movesAfterAdd);
  }

  SUBCASE("Grid root-level follows host geometry and detaches") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{2, 1, 22, 13}, Text{"T"})};
    {
      auto grid{jwezel::ui::Grid(w1, jwezel::RectangleDefault, jwezel::ui::GridLayout{.columns = 2})};
      auto child{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
      grid.add(child);
      CHECK_EQ(grid.bounds(), w1.content());
      CHECK_EQ(child.bounds(), (Rectangle{0, 0, 9, 10}));
      w1.move(Rectangle{2, 1, 32, 16});
      CHECK_EQ(grid.bounds(), w1.content());
      CHECK_EQ(child.bounds(), (Rectangle{0, 0, 14, 13}));
    }
    w1.move(Rectangle{2, 1, 12, 8});
    CHECK_EQ(w1.content(), (Rectangle{0, 0, 8, 5}));
  }

  SUBCASE("Grid nested and adopted layouts keep parent-managed areas") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})};
    auto box{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 10, 4})};
    auto nested{jwezel::ui::Grid(box, jwezel::RectangleDefault, jwezel::ui::GridLayout{.columns = 2})};
    auto nestedLeft{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
    auto nestedRight{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
    nested.add(nestedLeft);
    nested.add(nestedRight);
    CHECK_EQ(nested.bounds(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(nestedLeft.bounds(), (Rectangle{0, 0, 5, 4}));
    CHECK_EQ(nestedRight.bounds(), (Rectangle{5, 0, 10, 4}));

    auto adoptedBox{jwezel::ui::VerticalBox(w1, Rectangle{0, 0, 10, 4})};
    auto adopted{jwezel::ui::Grid(w1, jwezel::RectangleDefault, jwezel::ui::GridLayout{.columns = 2})};
    adoptedBox.add(adopted);
    auto adoptedChild{jwezel::ui::Widget(jwezel::RectangleDefault, ' '_C, w1)};
    adopted.add(adoptedChild);
    CHECK_EQ(adopted.bounds(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(adoptedChild.bounds(), (Rectangle{0, 0, 5, 4}));
    w1.root()->layout(); // host geometry notification must not reset the adopted grid
    CHECK_EQ(adopted.bounds(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(adoptedChild.bounds(), (Rectangle{0, 0, 5, 4}));
  }

  SUBCASE("Grid layout changes propagate to a parent box") {
    auto w1{jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 24, 12}, Text{"T"})};
    auto parent{
      jwezel::ui::VerticalBox(
        w1, Rectangle{0, 0, 18, 10},
        jwezel::ui::BoxLayout{.weights = {}, .sizes = {jwezel::ui::LayoutSize::fit}, .alignments = {}}
      )
    };
    auto grid{jwezel::ui::Grid(parent, jwezel::RectangleDefault, jwezel::ui::GridLayout{.columns = 1})};
    auto label{jwezel::ui::Label(w1, Text{"A"})};
    grid.add(label);
    label.content(Text{"A\nB"});
    CHECK_EQ(grid.bounds(), (Rectangle{0, 0, 18, 2}));
    CHECK_EQ(label.bounds(), (Rectangle{0, 0, 18, 2}));
  }

  SUBCASE("Posted work presents updates at the end of its turn") {
    bool presented{false};
    ui_.post([&] {
      term.display().update(Vector{0, 0}, Text{"a"});
    });
    ui_.post([&] {
      std::ifstream written{outputFilename};
      const std::string output_{std::istreambuf_iterator<char>{written}, {}};
      presented = output_.find('a') != std::string::npos;
      ui_.stop();
    });
    REQUIRE_NE(fputs("x", inputWrite), EOF);
    REQUIRE_FALSE(fflush(inputWrite));
    ui_.run();
    CHECK(presented);
  }

  REQUIRE_FALSE(fclose(inputRead));
  REQUIRE_FALSE(fclose(inputWrite));
}

// NOLINTEND(misc-use-anonymous-namespace)
// NOLINTEND(readability-magic-numbers)
// NOLINTEND(cppcoreguidelines-avoid-magic-numbers)
// NOLINTEND(cppcoreguidelines-pro-bounds-array-to-pointer-decay)
// NOLINTEND(cppcoreguidelines-avoid-c-arrays)
// NOLINTEND(modernize-avoid-c-arrays)
// NOLINTEND(hicpp-no-array-decay)
// NOLINTEND(hicpp-avoid-c-arrays)
// NOLINTEND(hicpp-no-assembler)
// NOLINTEND(readability-function-cognitive-complexity)
// NOLINTEND(cppcoreguidelines-avoid-non-const-global-variables)
