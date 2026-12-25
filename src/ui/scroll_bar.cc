#include "scroll_bar.hh"

#include <algorithm>
#include <cstdint>
#include <string>
#include <term/event.hh>

namespace jwezel::ui {

namespace {

// Divide two 64-bit numbers, rounding to the nearest integer
auto roundedDivide(std::int64_t numerator, std::int64_t denominator) -> std::int64_t {
  if (denominator <= 0) {
    return 0;
  }
  const auto sign{numerator < 0? -1: 1};
  const auto magnitude{numerator < 0? -numerator: numerator};
  return sign * ((magnitude + denominator / 2) / denominator);
}

auto contains(const Rectangle &area, const Vector &position) -> bool {
  return position.x() >= area.x1() and position.x() < area.x2() and
         position.y() >= area.y1() and position.y() < area.y2();
}

} // namespace

auto scrollBarGeometry(Dim track, Dim content, Dim viewport, Dim offset) -> ScrollBarGeometry {
  if (track <= 0 or viewport <= 0 or content <= viewport) {
    return {};
  }
  const auto maximumOffset{static_cast<std::int64_t>(content) - viewport};
  const auto clampedOffset{std::clamp<std::int64_t>(offset, 0, maximumOffset)};
  const auto length{roundedDivide(static_cast<std::int64_t>(viewport) * track, content)};
  const auto thumbLength{static_cast<Dim>(std::clamp<std::int64_t>(length, 1, track))};
  const auto travel{track - thumbLength};
  const auto thumbStart{travel > 0?
    static_cast<Dim>(roundedDivide(clampedOffset * travel, maximumOffset)):
    Dim{0}
  };
  return ScrollBarGeometry{thumbStart, thumbLength};
}

auto scrollBarHit(Dim track, Dim content, Dim viewport, Dim offset, Dim position) -> ScrollBarHit {
  const auto geometry{scrollBarGeometry(track, content, viewport, offset)};
  if (geometry.thumbLength <= 0 or track <= 0 or position < 0 or position >= track) {
    return ScrollBarHit::none;
  }
  if (position < geometry.thumbStart) {
    return ScrollBarHit::trackBefore;
  }
  if (position >= geometry.thumbStart + geometry.thumbLength) {
    return ScrollBarHit::trackAfter;
  }
  return ScrollBarHit::thumb;
}

auto scrollBarDragOffset(Dim track, Dim content, Dim viewport, Dim startOffset, Dim pressPosition, Dim position) -> Dim {
  const auto maximumOffset{std::max<std::int64_t>(0, static_cast<std::int64_t>(content) - viewport)};
  if (maximumOffset <= 0) {
    return 0;
  }
  const auto geometry{scrollBarGeometry(track, content, viewport, startOffset)};
  const auto travel{static_cast<std::int64_t>(track) - geometry.thumbLength};
  if (travel <= 0) {
    return static_cast<Dim>(std::clamp<std::int64_t>(startOffset, 0, maximumOffset));
  }
  const auto delta{static_cast<std::int64_t>(position) - pressPosition};
  const auto target{static_cast<std::int64_t>(startOffset) + roundedDivide(delta * maximumOffset, travel)};
  return static_cast<Dim>(std::clamp(target, std::int64_t{0}, maximumOffset));
}

auto scrollBarPageOffset(Dim track, Dim content, Dim viewport, Dim offset, Dim position) -> Dim {
  const auto maximumOffset{std::max<std::int64_t>(0, static_cast<std::int64_t>(content) - viewport)};
  const auto current{std::clamp<std::int64_t>(offset, 0, maximumOffset)};
  const auto hit{scrollBarHit(track, content, viewport, offset, position)};
  const auto page{std::max<std::int64_t>(1, viewport)};
  switch (hit) {
    case ScrollBarHit::trackBefore:
    return static_cast<Dim>(std::max<std::int64_t>(0, current - page));

    case ScrollBarHit::trackAfter:
    return static_cast<Dim>(std::min(maximumOffset, current + page));

    case ScrollBarHit::thumb:
    return static_cast<Dim>(current);

    case ScrollBarHit::none:
    default:
    return static_cast<Dim>(current);
  }
}

void paintScrollBar(
  Text &canvas,
  const Rectangle &trackArea,
  ScrollOrientation orientation,
  Dim content,
  Dim viewport,
  Dim offset,
  bool active,
  const UiStyle &style,
  const ColorStyle &colors
) {
  const auto &glyphs{orientation == ScrollOrientation::vertical? style.scrollBarVertical: style.scrollBarHorizontal};
  const Text track{std::string{glyphs.track}};
  const Text thumb{std::string{glyphs.thumb}};
  if (track.width() < 1 or thumb.width() < 1) {
    return;
  }
  const auto vertical{orientation == ScrollOrientation::vertical};
  const auto trackLength{vertical? trackArea.height(): trackArea.width()};
  if (trackLength <= 0) {
    return;
  }
  const auto canvasArea{Rectangle{0, 0, canvas.width(), canvas.height()}};
  const auto clipped{trackArea & canvasArea};
  if (not clipped) {
    return;
  }
  const auto put{[&canvas](const Text &glyph, Dim x, Dim y) {
    if (x < 0 or y < 0 or x >= canvas.width() or y >= canvas.height()) {
      return;
    }
    auto &cell{canvas.data[static_cast<std::size_t>(y)][static_cast<std::size_t>(x)]};
    const auto attributes{cell.attributes};
    cell = glyph.data[0][0];
    cell.attributes = attributes;
  }};
  canvas.setAttr(colors[scrollBarRole], *clipped, AttributeMode::merge);
  if (vertical) {
    for (auto y{clipped->y1()}; y < clipped->y2(); ++y) {
      put(track, clipped->x1(), y);
    }
  } else {
    for (auto x{clipped->x1()}; x < clipped->x2(); ++x) {
      put(track, x, clipped->y1());
    }
  }
  const auto geometry{scrollBarGeometry(trackLength, content, viewport, offset)};
  if (geometry.thumbLength <= 0) {
    return;
  }
  const auto thumbStart{geometry.thumbStart};
  const auto thumbEnd{static_cast<Dim>(geometry.thumbStart + geometry.thumbLength)};
  const Rectangle thumbArea{
    vertical? Rectangle{trackArea.x1(), toDim(trackArea.y1() + thumbStart), trackArea.x2(), toDim(trackArea.y1() + thumbEnd)}:
      Rectangle{toDim(trackArea.x1() + thumbStart), trackArea.y1(), toDim(trackArea.x1() + thumbEnd), trackArea.y2()}
  };
  if (const auto visibleThumb{thumbArea & canvasArea}; visibleThumb) {
    canvas.setAttr(
      colors[active? scrollBarThumbActiveRole: scrollBarThumbRole],
      *visibleThumb,
      AttributeMode::merge
    );
  }
  for (auto cell{thumbStart}; cell < thumbEnd; ++cell) {
    if (vertical) {
      put(thumb, trackArea.x1(), toDim(trackArea.y1() + cell));
    } else {
      put(thumb, toDim(trackArea.x1() + cell), trackArea.y1());
    }
  }
}

ScrollBar::ScrollBar(
  Container &parent,
  const Rectangle &area,
  ScrollOrientation orientation,
  const Char &background
):
Widget{area, background, parent},
orientation_{orientation}
{
  focusPolicy(FocusPolicy::none);
  registerHandlers();
  render();
}

ScrollBar::ScrollBar(Container &parent, ScrollOrientation orientation, const Char &background):
ScrollBar{parent, RectangleDefault, orientation, background}
{}

void ScrollBar::set(Dim content, Dim viewport, Dim offset) {
  content_ = std::max<Dim>(0, content);
  viewport_ = std::max<Dim>(0, viewport);
  offset_ = std::clamp<Dim>(offset, 0, std::max<Dim>(0, content_ - viewport_));
  render();
}

auto ScrollBar::preferredSize() -> Vector {
  return orientation_ == ScrollOrientation::vertical? Vector{1, 0}: Vector{0, 1};
}

auto ScrollBar::trackSize() const -> Dim {
  const auto size{const_cast<ScrollBar *>(this)->area().size()};
  return orientation_ == ScrollOrientation::vertical? size.y(): size.x();
}

auto ScrollBar::axisPosition(const Vector &position) const -> Dim {
  const auto origin{const_cast<ScrollBar *>(this)->bounds().position()};
  const auto local{position - origin};
  return orientation_ == ScrollOrientation::vertical? local.y(): local.x();
}

void ScrollBar::registerHandlers() {
  onMouseButton([this](const ui::Element &, const Event &event) {return handleMouseButton(event);});
  onMouseMove([this](const ui::Element &, const Event &event) {return handleMouseMove(event);});
}

void ScrollBar::render() {
  const auto size{area().size()};
  if (size.x() <= 0 or size.y() <= 0) {
    return;
  }
  auto visible{canvas(scrollBarRole)};
  paintScrollBar(
    visible,
    Rectangle{0, 0, size.x(), size.y()},
    orientation_,
    content_,
    viewport_,
    offset_,
    dragging_,
    uiStyle(),
    colors()
  );
  write(Vector{0, 0}, visible);
}

void ScrollBar::report(Dim offset, const Event &event) {
  offset_ = offset;
  render();
  emit(ScrollEvent{UiEvent::causeOf(event), offset_});
}

auto ScrollBar::handleMouseButton(const Event &event) -> bool {
  const auto &mouse{event.as<MouseButtonEvent>()};
  const auto maximumOffset{std::max<Dim>(0, content_ - viewport_)};
  if (mouse.modifiers().mod5) {
    if (mouse.action() != MouseAction::Down or maximumOffset <= 0) {
      return false;
    }
    const auto target{std::clamp<Dim>(
      toDim(offset_ + (mouse.button() == MouseButton::Button1? -1: 1)),
      Dim{0},
      maximumOffset
    )};
    if (target != offset_) {
      report(target, event);
    }
    return true;
  }
  if (mouse.button() != MouseButton::Button1) {
    return false;
  }
  if (mouse.action() == MouseAction::Down) {
    if (maximumOffset <= 0 or not contains(bounds(), mouse.position())) {
      return false;
    }
    const auto position{axisPosition(mouse.position())};
    const auto hit{scrollBarHit(trackSize(), content_, viewport_, offset_, position)};
    if (hit == ScrollBarHit::thumb) {
      dragging_ = true;
      dragStartOffset_ = offset_;
      dragStartPosition_ = position;
      render();
      return true;
    }
    if (hit == ScrollBarHit::trackBefore or hit == ScrollBarHit::trackAfter) {
      const auto target{scrollBarPageOffset(trackSize(), content_, viewport_, offset_, position)};
      if (target != offset_) {
        report(target, event);
      }
      return true;
    }
    return false;
  }
  if (mouse.action() == MouseAction::Up and dragging_) {
    dragging_ = false;
    render();
    return true;
  }
  return false;
}

auto ScrollBar::handleMouseMove(const Event &event) -> bool {
  if (not dragging_) {
    return false;
  }
  const auto position{axisPosition(event.as<MouseMoveEvent>().position())};
  const auto target{scrollBarDragOffset(
    trackSize(),
    content_,
    viewport_,
    dragStartOffset_,
    dragStartPosition_,
    position
  )};
  if (target != offset_) {
    report(target, event);
  }
  return true;
}

} // namespace jwezel::ui
