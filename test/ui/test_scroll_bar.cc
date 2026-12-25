#include "ui/color_style.hh"
#include "ui/scroll_bar.hh"
#include "ui/ui_style.hh"

#include <doctest/doctest.h>

#include <string>

using jwezel::Char;
using jwezel::Rectangle;
using jwezel::Text;
using jwezel::Vector;
using jwezel::operator""_C;
using jwezel::ui::ColorStyle;
using jwezel::ui::ScrollBarGeometry;
using jwezel::ui::ScrollBarHit;
using jwezel::ui::ScrollOrientation;
using jwezel::ui::UiStyle;

TEST_CASE("Scrollbar geometry") {
  CHECK_EQ(jwezel::ui::scrollBarGeometry(0, 10, 5, 0), (ScrollBarGeometry{0, 0}));
  CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 5, 5, 0), (ScrollBarGeometry{0, 0}));
  CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 4, 5, 0), (ScrollBarGeometry{0, 0}));
  CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 0, 5, 0), (ScrollBarGeometry{0, 0}));
  CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 10, 0, 0), (ScrollBarGeometry{0, 0}));

  SUBCASE("Thumb length") {
    // 10 rows of content in a 5-row viewport of a 10-cell track: half the track
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 10, 5, 0), (ScrollBarGeometry{0, 5}));
    // one item of viewport in 1000 items still gets one cell
    CHECK_EQ(jwezel::ui::scrollBarGeometry(5, 1000, 1, 0), (ScrollBarGeometry{0, 1}));
    // the thumb is never smaller than one cell
    CHECK_EQ(jwezel::ui::scrollBarGeometry(3, 100, 2, 0), (ScrollBarGeometry{0, 1}));
    // a one-cell track is all thumb
    CHECK_EQ(jwezel::ui::scrollBarGeometry(1, 10, 5, 0), (ScrollBarGeometry{0, 1}));
  }

  SUBCASE("Thumb position") {
    // 20 rows in a 10-row viewport of a 10-cell track: thumb 5, travel 5, 10 offsets
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 20, 10, 0), (ScrollBarGeometry{0, 5}));
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 20, 10, 5), (ScrollBarGeometry{3, 5}));
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 20, 10, 10), (ScrollBarGeometry{5, 5}));
    // offsets beyond the range are clamped
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 20, 10, 99), (ScrollBarGeometry{5, 5}));
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 20, 10, -5), (ScrollBarGeometry{0, 5}));
    // 100 rows in a 10-row viewport of a 10-cell track: thumb 1, travel 9, 90 offsets
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 100, 10, 0), (ScrollBarGeometry{0, 1}));
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 100, 10, 45), (ScrollBarGeometry{5, 1}));
    CHECK_EQ(jwezel::ui::scrollBarGeometry(10, 100, 10, 90), (ScrollBarGeometry{9, 1}));
  }

  SUBCASE("Hit testing") {
    // 20 rows, 10-row viewport, 10-cell track: thumb 5 at offset 0 and at offset 10
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 0, -1), ScrollBarHit::none);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 0, 10), ScrollBarHit::none);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 0, 0), ScrollBarHit::thumb);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 0, 4), ScrollBarHit::thumb);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 0, 5), ScrollBarHit::trackAfter);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 10, 4), ScrollBarHit::trackBefore);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 10, 5), ScrollBarHit::thumb);
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 20, 10, 10, 9), ScrollBarHit::thumb);
    // nothing to scroll: no hit
    CHECK_EQ(jwezel::ui::scrollBarHit(10, 5, 5, 0, 3), ScrollBarHit::none);
  }

  SUBCASE("Dragging the thumb") {
    // 20 rows, 10-row viewport, 10-cell track: thumb 5, travel 5, 10 offsets
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 0, 0, 0), 0);
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 0, 0, 2), 4);
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 0, 0, 5), 10);
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 0, 0, 50), 10);
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 0, 0, -5), 0);
    // dragging up from the end
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 20, 10, 10, 9, 7), 6);
    // a track that is all thumb has no travel: the offset stays
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(5, 10, 10, 0, 0, 5), 0);
    // nothing to scroll
    CHECK_EQ(jwezel::ui::scrollBarDragOffset(10, 5, 5, 3, 0, 5), 0);
  }

  SUBCASE("Clicking the track pages") {
    // 20 rows, 10-row viewport, 10-cell track: a page is 10 rows
    CHECK_EQ(jwezel::ui::scrollBarPageOffset(10, 20, 10, 0, 7), 10);
    CHECK_EQ(jwezel::ui::scrollBarPageOffset(10, 20, 10, 10, 0), 0);
    CHECK_EQ(jwezel::ui::scrollBarPageOffset(10, 20, 10, 0, 2), 0);    // on the thumb
    CHECK_EQ(jwezel::ui::scrollBarPageOffset(10, 20, 10, 10, 7), 10);  // at the end
  }
}

TEST_CASE("Scrollbar painting") {
  const jwezel::ui::UiStyle style{};
  const ColorStyle colors{jwezel::ui::defaultColorStyle()};

  SUBCASE("Vertical") {
    auto canvas{Text{' '_C, Vector{3, 5}}};
    jwezel::ui::paintScrollBar(canvas, Rectangle{2, 0, 3, 5}, ScrollOrientation::vertical, 20, 5, 0, false, style, colors);
    // thumb length round(5*5/20) = 1 at offset 0
    CHECK_EQ(canvas[Vector{2, 0}].rune, U'█');
    for (jwezel::Dim row = 1; row < 5; ++row) {
      CHECK_EQ(canvas[Vector{2, row}].rune, U'│');
    }
    CHECK_EQ(canvas[Vector{0, 0}].rune, U' ');
    CHECK_EQ(canvas[Vector{1, 0}].rune, U' ');
  }

  SUBCASE("Vertical at the end") {
    auto canvas{Text{' '_C, Vector{3, 5}}};
    jwezel::ui::paintScrollBar(canvas, Rectangle{2, 0, 3, 5}, ScrollOrientation::vertical, 20, 5, 15, false, style, colors);
    // 5 rows: thumb 1, travel 4, offset 15 is the end
    CHECK_EQ(canvas[Vector{2, 4}].rune, U'█');
    CHECK_EQ(canvas[Vector{2, 0}].rune, U'│');
  }

  SUBCASE("Nothing to scroll draws only the track") {
    auto canvas{Text{' '_C, Vector{3, 5}}};
    jwezel::ui::paintScrollBar(canvas, Rectangle{2, 0, 3, 5}, ScrollOrientation::vertical, 5, 5, 0, false, style, colors);
    for (jwezel::Dim row = 0; row < 5; ++row) {
      CHECK_EQ(canvas[Vector{2, row}].rune, U'│');
    }
  }

  SUBCASE("Horizontal") {
    auto canvas{Text{' '_C, Vector{5, 2}}};
    jwezel::ui::paintScrollBar(canvas, Rectangle{0, 1, 5, 2}, ScrollOrientation::horizontal, 20, 5, 15, false, style, colors);
    // track 5, viewport 5, content 20: thumb 1, travel 4, offset 15 is the end
    CHECK_EQ(canvas[Vector{0, 1}].rune, U'─');
    CHECK_EQ(canvas[Vector{4, 1}].rune, U'█');
    CHECK_EQ(canvas[Vector{0, 0}].rune, U' ');
  }

  SUBCASE("Settings are clipped to the canvas") {
    auto canvas{Text{' '_C, Vector{2, 2}}};
    jwezel::ui::paintScrollBar(canvas, Rectangle{1, 0, 3, 4}, ScrollOrientation::vertical, 20, 4, 0, false, style, colors);
    CHECK_EQ(canvas[Vector{1, 0}].rune, U'█');
    CHECK_EQ(canvas[Vector{1, 1}].rune, U'│');
  }
}
