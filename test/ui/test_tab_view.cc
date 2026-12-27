#include "ui/button.hh"
#include "ui/color_style.hh"
#include "ui/decoration.hh"
#include "ui/drop_down.hh"
#include "ui/expose_event.hh"
#include "ui/focus_group.hh"
#include "ui/label.hh"
#include "ui/list_event.hh"
#include "ui/tab_view.hh"
#include "ui/text_input.hh"
#include "ui/ui.hh"
#include "ui/vertical_box.hh"
#include "ui/viewport.hh"
#include "ui/window.hh"

#include <term/device.hh>
#include <term/event.hh>
#include <term/geometry.hh>
#include <term/keyboard.hh>
#include <term/surface.hh>
#include <term/term.hh>
#include <term/text.hh>
#include <term/window.hh>

#include <cstdio>
#include <cstdlib>
#include <doctest/doctest.h>
#include <optional>
#include <stdexcept>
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

TEST_CASE("View port and tab view") {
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

  SUBCASE("View port hosts a crop and local focus order") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    NoopDevice device;
    Surface staging{&device};
    jwezel::ui::ViewPort viewport{&staging, Rectangle{0, 0, 10, 4}, ' '_C, {}, &w1};
    CHECK_EQ(viewport.contentArea(), (Rectangle{0, 0, 10, 4}));
    CHECK_EQ(viewport.bufferSize(), (Vector{10, 4}));
    auto label{jwezel::ui::Label(viewport, Rectangle{0, 0, 10, 1}, Text{"Hello"})};
    CHECK_EQ(viewport.crop(Rectangle{0, 0, 5, 1}), Text{"Hello"});
    CHECK_EQ(viewport.bufferSize(), (Vector{10, 4}));
    label.move(Rectangle{2, 1, 7, 2});
    CHECK_EQ(viewport.crop(Rectangle{2, 1, 7, 2}), Text{"Hello"});
    CHECK_EQ(viewport.crop(Rectangle{10, 4, 12, 6}).size(), (Vector{2, 2}));
    label.move(Rectangle{12, 5, 18, 6});
    CHECK_EQ(viewport.crop(Rectangle{12, 5, 17, 6}), Text{"Hello"});
    CHECK_EQ(viewport.bufferSize(), (Vector{18, 6}));
    CHECK_FALSE(w1.enrolled(label));
    CHECK_EQ(viewport.first(), nullptr);
    auto first{jwezel::ui::Button(viewport, Rectangle{0, 2, 8, 3}, Text{"One"})};
    auto second{jwezel::ui::Button(viewport, Rectangle{0, 3, 8, 4}, Text{"Two"})};
    CHECK_EQ(viewport.first(), &first);
    CHECK_EQ(viewport.last(), &second);
    CHECK_EQ(viewport.next(first), &second);
    CHECK_EQ(viewport.previous(second), &first);
    CHECK_EQ(viewport.next(second), nullptr);
    CHECK_EQ(viewport.previous(first), nullptr);
    CHECK_FALSE(w1.enrolled(first));
    {
      auto third{jwezel::ui::Button(viewport, Rectangle{0, 0, 8, 1}, Text{"Three"})};
      CHECK_EQ(viewport.last(), &third);
    }
    CHECK_EQ(viewport.last(), &second);
    CHECK_EQ(viewport.previous(second), &first);
  }

  SUBCASE("Root traverses a TabView scope as a subroutine") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 40, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto a{jwezel::ui::Button(w1, Rectangle{0, 0, 8, 1}, Text{"A"})};
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 2, 30, 10})};
    auto &page1{tabs.add(Text{"One"})};
    auto x{jwezel::ui::Button(page1, Rectangle{0, 0, 8, 1}, Text{"X"})};
    auto label{jwezel::ui::Label(page1, Rectangle{0, 1, 8, 2}, Text{"Label"})};
    auto y{jwezel::ui::Button(page1, Rectangle{0, 2, 8, 3}, Text{"Y"})};
    auto &page2{tabs.add(Text{"Two"})};
    auto alpha{jwezel::ui::Button(page2, Rectangle{0, 0, 8, 1}, Text{"Alpha"})};
    auto c{jwezel::ui::Button(w1, Rectangle{0, 10, 8, 11}, Text{"C"})};
    (void)label;

    CHECK_EQ(w1.tabChain().size(), 3);
    CHECK_EQ(w1.focus(), &a);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &tabs);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &x);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &y);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &c);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &a);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &c);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &y);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &x);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &tabs);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &a);

    auto selected{0};
    auto previous{-1};
    auto selectedTitle{Text{}};
    tabs.onSelect(
      [&](const jwezel::ui::Element &, const jwezel::Event &event) {
        const auto &change{event.as<jwezel::ui::SelectEvent>()};
        selected = change.index();
        previous = change.previous();
        selectedTitle = change.item();
        return true;
      }
    );
    auto exposed{0};
    alpha.onExpose([&](const jwezel::ui::Element &, const jwezel::Event &) {
      ++exposed;
      return true;
    });

    w1.focus(&x);
    tabs.select(1);
    CHECK_EQ(tabs.selected(), 1);
    CHECK_EQ(w1.focus(), &tabs);
    CHECK_EQ(w1.tabChain().size(), 3);
    CHECK_EQ(selected, 0);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &alpha);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &c);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &alpha);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &tabs);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &a);

    CHECK_EQ(exposed, 1);
    tabs.select(0);
    CHECK_EQ(exposed, 1);
    tabs.select(1);
    CHECK_EQ(exposed, 2);

    w1.focus(&tabs);
    send(inputWrite, "\x1b[C");
    term.runEvent();
    CHECK_EQ(tabs.selected(), 0);
    CHECK_EQ(selected, 0);
    CHECK_EQ(previous, 1);
    CHECK_EQ(selectedTitle, Text{"One"});
    send(inputWrite, "\x1b[D");
    term.runEvent();
    CHECK_EQ(tabs.selected(), 1);
    CHECK_EQ(selected, 1);
    CHECK_EQ(previous, 0);
    CHECK_EQ(selectedTitle, Text{"Two"});
  }

  SUBCASE("View port visibility and input follow host clipping") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 40, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{10, 2, 30, 10})};
    auto &page{tabs.add(Text{"Edit"})};
    auto input{jwezel::ui::TextInput(page, Rectangle{0, 0, 12, 1})};
    auto hidden{jwezel::ui::Button(page, Rectangle{0, 9, 8, 10}, Text{"Hidden"})};
    auto w2{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 12, 2}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    term.focus(&w1);
    CHECK(w1.visible(input));
    CHECK(input.tabbable());
    CHECK_FALSE(w1.visible(hidden));
    CHECK_FALSE(hidden.tabbable());
    w1.focus(&input);
    CHECK_EQ(w1.focus(), &input);
    send(inputWrite, "ab");
    term.runEvent();
    term.runEvent();
    CHECK_EQ(input.contents(), "ab");
    auto caret{input.caret()};
    REQUIRE(caret.has_value());
    CHECK_EQ(*caret, (Vector{12, 3}));
    CHECK_EQ(term.display().caret(), (Vector{12, 3}));
  }

  SUBCASE("Tab views nest focus scopes inside pages") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 40, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto outer{jwezel::ui::TabView(w1, Rectangle{0, 0, 30, 10})};
    auto &outerPage{outer.add(Text{"Outer"})};
    auto inner{jwezel::ui::TabView(outerPage, Rectangle{0, 1, 20, 6})};
    auto &innerPage{inner.add(Text{"Inner"})};
    auto innerButton{jwezel::ui::Button(innerPage, Rectangle{0, 0, 8, 1}, Text{"In"})};
    auto after{jwezel::ui::Button(outerPage, Rectangle{0, 7, 8, 8}, Text{"After"})};
    auto outside{jwezel::ui::Button(w1, Rectangle{0, 10, 8, 11}, Text{"Outside"})};
    auto &otherPage{outer.add(Text{"Other"})};
    auto other{jwezel::ui::Button(otherPage, Rectangle{0, 0, 8, 1}, Text{"Other"})};

    CHECK_EQ(w1.tabChain().size(), 2);
    CHECK_EQ(w1.focus(), &outer);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &inner);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &innerButton);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &after);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &outside);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &outer);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &outside);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &after);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &innerButton);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &inner);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &outer);

    w1.focus(&other);
    CHECK_EQ(w1.focus(), &outer);
    outer.select(1);
    w1.focus(&other);
    CHECK_EQ(w1.focus(), &other);
    w1.focus(&inner);
    CHECK_EQ(w1.focus(), &other);
  }

  SUBCASE("Tab view reorders scopes with their owners") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto a{jwezel::ui::Button(w1, Rectangle{0, 0, 8, 1}, Text{"A"})};
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 2, 20, 6})};
    auto &page{tabs.add(Text{"One"})};
    auto x{jwezel::ui::Button(page, Rectangle{0, 0, 8, 1}, Text{"X"})};
    auto c{jwezel::ui::Button(w1, Rectangle{0, 7, 8, 8}, Text{"C"})};
    w1.tabOrder(c, tabs);
    CHECK_EQ(w1.tabChain(), (std::vector<jwezel::ui::Widget *>{&a, &c, &tabs}));
    w1.focus(&a);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &c);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &tabs);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &x);
    w1.focusNext();
    CHECK_EQ(w1.focus(), &a);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &x);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &tabs);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &c);
    w1.focusPrevious();
    CHECK_EQ(w1.focus(), &a);
  }

  SUBCASE("Tab view preferred size includes page content and fits a box") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto box{
      jwezel::ui::VerticalBox(
        w1,
        Rectangle{0, 0, 30, 10},
        jwezel::ui::BoxLayout{
          .weights = {},
          .sizes = {jwezel::ui::LayoutSize::fit},
          .alignments = {},
          .spacing = 0,
          .padding = 0
        }
      )
    };
    auto tabs{jwezel::ui::TabView(w1, jwezel::RectangleDefault)};
    auto &page{tabs.add(Text{"One"})};
    auto button{jwezel::ui::Button(page, Text{"B"})};
    (void)button;
    box.add(tabs);
    CHECK_EQ(tabs.bounds(), (Rectangle{0, 0, 30, 2}));
    CHECK_EQ(tabs.contentArea(), (Rectangle{0, 1, 30, 2}));
  }

  SUBCASE("Tab view exposes pages on selection and on reselect") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 0, 20, 6})};
    auto &page1{tabs.add(Text{"One"})};
    auto first{jwezel::ui::Button(page1, Rectangle{0, 0, 8, 1}, Text{"First"})};
    auto &page2{tabs.add(Text{"Two"})};
    auto second{jwezel::ui::Button(page2, Rectangle{0, 0, 8, 1}, Text{"Second"})};
    auto exposedFirst{0};
    auto exposedSecond{0};
    first.onExpose([&](const jwezel::ui::Element &, const jwezel::Event &) {
      ++exposedFirst;
      return true;
    });
    second.onExpose([&](const jwezel::ui::Element &, const jwezel::Event &) {
      ++exposedSecond;
      return true;
    });
    CHECK_EQ(exposedFirst, 0);
    CHECK_EQ(exposedSecond, 0);
    tabs.select(0);
    CHECK_EQ(exposedFirst, 1);
    CHECK_EQ(exposedSecond, 0);
    tabs.select(1);
    CHECK_EQ(exposedFirst, 1);
    CHECK_EQ(exposedSecond, 1);
    tabs.select(0);
    CHECK_EQ(exposedFirst, 2);
    tabs.select(0);
    CHECK_EQ(exposedFirst, 3);
  }

  SUBCASE("Tab view page drop down opens at the control's root position") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 40, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{10, 2, 30, 9})};
    auto &page{tabs.add(Text{"Menu"})};
    auto drop{jwezel::ui::DropDown(page, Rectangle{0, 0, 10, 1}, std::vector<Text>{Text{"Alpha"}, Text{"Beta"}})};
    w1.focus(&drop);
    send(inputWrite, " ");
    term.runEvent();
    CHECK(drop.isOpen());
    CHECK_NE(std::string{term.display().text()[Rectangle{10, 4, 20, 5}]}.find("Alpha"), std::string::npos);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 10, 2}]}.find("Alpha"), std::string::npos);
    send(inputWrite, "\x1b");
    term.runEvent();
    CHECK_FALSE(drop.isOpen());
  }

  SUBCASE("Tab view page drop down opens with a mouse click") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 40, 12}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{10, 2, 30, 9})};
    auto &page{tabs.add(Text{"Menu"})};
    auto drop{jwezel::ui::DropDown(page, Rectangle{0, 0, 10, 1}, std::vector<Text>{Text{"Alpha"}, Text{"Beta"}})};
    send(inputWrite, "\x1b[<0;11;4M"); // page cell (0, 0): display (10, 3), 1-based (11, 4)
    term.runEvent();
    CHECK(drop.isOpen());
    CHECK_EQ(w1.focus(), &drop);
    send(inputWrite, "\x1b[<0;11;4m");
    term.runEvent();
    CHECK(drop.isOpen());
    CHECK_NE(std::string{term.display().text()[Rectangle{10, 4, 20, 5}]}.find("Alpha"), std::string::npos);
  }

  SUBCASE("View port focus order collapses FocusGroups") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    NoopDevice device;
    Surface staging{&device};
    jwezel::ui::ViewPort viewport{&staging, Rectangle{0, 0, 10, 4}, ' '_C, {}, &w1};
    auto before{jwezel::ui::Button(viewport, Rectangle{0, 0, 8, 1}, Text{"Before"})};
    auto groupFirst{jwezel::ui::Button(viewport, Rectangle{0, 1, 8, 2}, Text{"G1"})};
    auto groupLast{jwezel::ui::Button(viewport, Rectangle{0, 2, 8, 3}, Text{"G2"})};
    jwezel::ui::FocusGroup group;
    groupFirst.focusGroup(&group);
    groupLast.focusGroup(&group);
    auto after{jwezel::ui::Button(viewport, Rectangle{0, 3, 8, 4}, Text{"After"})};
    CHECK_EQ(viewport.first(), &before);
    CHECK_EQ(viewport.next(before), &groupFirst);
    CHECK_EQ(viewport.next(groupFirst), &after);
    CHECK_EQ(viewport.previous(after), &groupLast);
    CHECK_EQ(viewport.previous(groupLast), &before);
    CHECK_EQ(viewport.last(), &after);
  }

  SUBCASE("Tab view page widgets receive keyboard input and show the caret") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 0, 20, 6})};
    auto &page{tabs.add(Text{"Edit"})};
    auto input{jwezel::ui::TextInput(page, Rectangle{0, 0, 12, 1})};
    auto other{jwezel::ui::Button(page, Rectangle{0, 2, 8, 3}, Text{"Other"})};
    (void)other;
    w1.focus(&input);
    CHECK(tabs.shows(Vector{0, 1}, &input));
    CHECK_FALSE(tabs.shows(Vector{0, 0}, &input));
    CHECK_FALSE(tabs.shows(Vector{0, 2}, &input));
    auto caret{input.caret()};
    REQUIRE(caret.has_value());
    CHECK_EQ(*caret, (Vector{0, 1}));
    CHECK_EQ(term.display().caret(), (Vector{0, 1}));
    send(inputWrite, "ab");
    term.runEvent();
    term.runEvent();
    CHECK_EQ(input.contents(), "ab");
    caret = input.caret();
    REQUIRE(caret.has_value());
    CHECK_EQ(*caret, (Vector{2, 1}));
    CHECK_EQ(term.display().caret(), (Vector{2, 1}));
    other.focusPolicy(jwezel::ui::FocusPolicy::click);
    w1.focus(&other);
    CHECK_EQ(w1.focus(), &other);
    CHECK_THROWS_AS(tabs.select(-1), std::out_of_range);
    CHECK_THROWS_AS(tabs.select(2), std::out_of_range);
    CHECK_THROWS_AS((void)tabs.viewPort(1), std::out_of_range);
    CHECK_EQ(tabs.preferredSize(), (Vector{12, 4}));
  }

  SUBCASE("Tab view keeps tab positions stable across decoration changes") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 0, 20, 6})};
    auto &page1{tabs.add(Text{"One"})};
    auto button1{jwezel::ui::Button(page1, Rectangle{0, 0, 10, 1}, Text{"Go"})};
    auto &page2{tabs.add(Text{"Two"})};
    auto label2{jwezel::ui::Label(page2, Rectangle{0, 0, 10, 1}, Text{"Page B"})};
    (void)button1;
    (void)label2;
    CHECK_EQ(tabs.tabArea(0), (Rectangle{0, 0, 5, 1}));
    CHECK_EQ(tabs.tabArea(1), (Rectangle{6, 0, 11, 1}));
    CHECK_EQ(term.display().text()[Rectangle{0, 0, 5, 1}], Text{"<One>"});
    CHECK_EQ(term.display().text()[Rectangle{6, 0, 11, 1}], Text{" Two "});
    w1.focus(&button1);
    CHECK_EQ(tabs.tabArea(0), (Rectangle{0, 0, 5, 1}));
    CHECK_EQ(tabs.tabArea(1), (Rectangle{6, 0, 11, 1}));
    CHECK_EQ(term.display().text()[Rectangle{0, 0, 5, 1}], Text{"[One]"});
    CHECK_EQ(term.display().text()[Rectangle{6, 0, 11, 1}], Text{" Two "});
    tabs.select(1);
    CHECK_EQ(tabs.tabArea(0), (Rectangle{0, 0, 5, 1}));
    CHECK_EQ(tabs.tabArea(1), (Rectangle{6, 0, 11, 1}));
    CHECK_EQ(term.display().text()[Rectangle{0, 0, 5, 1}], Text{" One "});
    CHECK_EQ(term.display().text()[Rectangle{6, 0, 11, 1}], Text{"<Two>"});
  }

  SUBCASE("Tab view paints tabs and the selected page and forwards mouse input") {
    auto w1{
      jwezel::ui::Window(ui_, ' '_C, Rectangle{0, 0, 30, 10}, Text{}, &noFrame, &plainColors, &noFrameStyle)
    };
    auto tabs{jwezel::ui::TabView(w1, Rectangle{0, 0, 20, 6})};
    auto &page1{tabs.add(Text{"One"})};
    auto label1{jwezel::ui::Label(page1, Rectangle{0, 0, 10, 1}, Text{"Page A"})};
    auto button1{jwezel::ui::Button(page1, Rectangle{0, 1, 10, 2}, Text{"Go"})};
    auto &page2{tabs.add(Text{"Two"})};
    auto label2{jwezel::ui::Label(page2, Rectangle{0, 0, 10, 1}, Text{"Page B"})};
    (void)label1;
    (void)label2;
    CHECK(tabs.focused());
    CHECK_EQ(tabs.tabArea(0), (Rectangle{0, 0, 5, 1}));
    CHECK_EQ(tabs.tabArea(1), (Rectangle{6, 0, 11, 1}));
    CHECK_EQ(term.display().text()[tabs.tabArea(0)], Text{"<One>"});
    CHECK_EQ(term.display().text()[tabs.tabArea(1)], Text{" Two "});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 10, 2}]}.substr(0, 6), "Page A");
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 10, 2}]}.find("Page B"), std::string::npos);
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 2, 10, 3}]}.find("Go") != std::string::npos, true);

    auto clicks{0};
    button1.onPress([&](const jwezel::ui::Element &, const jwezel::Event &) {
      ++clicks;
      return true;
    });
    send(inputWrite, "\x1b[<0;1;3M"); // page row 1 (display row 3) at button
    term.runEvent();
    send(inputWrite, "\x1b[<0;1;3m");
    term.runEvent();
    CHECK_EQ(clicks, 1);

    send(inputWrite, "\x1b[<0;9;1M"); // second tab header
    term.runEvent();
    send(inputWrite, "\x1b[<0;9;1m");
    term.runEvent();
    CHECK_EQ(tabs.selected(), 1);
    CHECK_EQ(term.display().text()[tabs.tabArea(0)], Text{" One "});
    CHECK_EQ(term.display().text()[tabs.tabArea(1)], Text{"<Two>"});
    CHECK_EQ(std::string{term.display().text()[Rectangle{0, 1, 10, 2}]}.substr(0, 6), "Page B");
  }

  REQUIRE_FALSE(std::fclose(inputRead));
  REQUIRE_FALSE(std::fclose(inputWrite));
}
