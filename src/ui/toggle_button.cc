#include "toggle_button.hh"

#include <algorithm>

#include <term/event.hh>
#include <term/keyboard.hh>

namespace jwezel::ui {

namespace {

struct ToggleMetrics {
  Dim markerWidth{0};
  Dim gap{0};
  Vector contentSize{0, 0};
};

auto toggleMetrics(const ToggleGlyphs &glyphs, const Text &caption) -> ToggleMetrics {
  const Text unchecked{glyphs.unchecked};
  const Text checked{glyphs.checked};
  const auto markerWidth{std::max(unchecked.width(), checked.width())};
  const auto markerHeight{std::max(unchecked.height(), checked.height())};
  const auto gap{markerWidth > 0 and caption.width() > 0? Dim{1}: Dim{0}};
  return {
    .markerWidth = markerWidth,
    .gap = gap,
    .contentSize = Vector{
      toDim(markerWidth + gap + caption.width()),
      std::max({Dim{1}, markerHeight, caption.height()})
    }
  };
}

} // namespace

ToggleButton::ToggleButton(
  SurfaceHost &host,
  const Rectangle &area,
  const Text &caption,
  bool checked,
  const Char &background
):
Widget{area, background, host},
caption_{caption},
checked_{checked}
{
  onKey([this](const ui::Element &, const Event &event) {return handleKeyEvent(event);});
  onMouseButton(
    [this](const ui::Element &, const Event &event) {
      const auto &mouse{event.as<MouseButtonEvent>()};
      if (mouse.button() != MouseButton::Button1 or mouse.modifiers().mod5) { // not the left button, or the wheel
        return false;
      }
      const Rectangle pointArea{mouse.position(), mouse.position() + Vector{1, 1}};
      const auto inside{bool{bounds() & pointArea}};
      if (mouse.action() == MouseAction::Down) {
        const auto changed{armed_ != inside};
        armed_ = inside;
        if (changed) {
          render(); // looks pressed while the button is down inside
        }
        return inside;
      }
      const auto fire{armed_ and inside};
      const auto wasArmed{armed_};
      armed_ = false;
      if (wasArmed) {
        render();
      }
      if (fire) {
        activate(event);
      }
      return wasArmed;
    }
  );
  focusPolicy(FocusPolicy::strong);
}

void ToggleButton::checked(bool checked) {
  setChecked(checked);
}

void ToggleButton::setChecked(bool checked) {
  if (checked_ == checked) {
    return;
  }
  checked_ = checked;
  render();
}

void ToggleButton::caption(const Text &caption) {
  caption_ = caption;
  render();
  layoutChanged();
}

auto ToggleButton::onToggle(const Handler &handler) -> int {
  return on<ToggleEvent>(handler);
}

void ToggleButton::emitToggle(const UiEvent::Cause &cause, bool checked) {
  emit(ToggleEvent{cause, checked});
}

auto ToggleButton::preferredSize() -> Vector {
  const auto metrics{toggleMetrics(indicatorGlyphs(), caption_)};
  if (metrics.contentSize.x() <= 0 or metrics.contentSize.y() <= 0) {
    return Vector{0, 0};
  }
  return metrics.contentSize;
}

void ToggleButton::render() {
  const auto size{area().size()};
  if (size.x() <= 0 or size.y() <= 0) {
    return;
  }
  const auto &glyphs{indicatorGlyphs()};
  const auto metrics{toggleMetrics(glyphs, caption_)};
  const Text unchecked{glyphs.unchecked};
  const Text checked{glyphs.checked};
  auto visible{canvas(indicatorRoles()[static_cast<size_t>(widgetState(armed_))])};
  const auto position{contentPosition(metrics.contentSize)};
  if (metrics.markerWidth > 0) {
    overlay(visible, checked_? checked: unchecked, position);
  }
  if (caption_.width() > 0) {
    overlay(visible, caption_, Vector{toDim(position.x() + metrics.markerWidth + metrics.gap), position.y()});
  }
  write(Vector{0, 0}, visible);
}

auto ToggleButton::handleKeyEvent(const Event &event) -> bool {
  if (const auto key{event.as<KeyEvent>().key()}; key == ' ' or key == Key::Enter) {
    activate(event);
    return true;
  }
  return false;
}

} // namespace jwezel::ui
