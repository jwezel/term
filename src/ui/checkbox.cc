#include "checkbox.hh"

#include <algorithm>

#include <term/event.hh>
#include <term/keyboard.hh>

namespace jwezel::ui {

namespace {

struct CheckboxMetrics {
  Dim markerWidth{0};
  Dim gap{0};
  Vector contentSize{0, 0};
};

auto checkboxMetrics(const UiStyle &style, const Text &caption) -> CheckboxMetrics {
  const Text unchecked{style.checkbox.unchecked};
  const Text checked{style.checkbox.checked};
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

Checkbox::Checkbox(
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
  render();
  registerHandlers();
  focusPolicy(FocusPolicy::strong);
  layoutChanged();
}

Checkbox::Checkbox(
  SurfaceHost &host,
  const Text &caption,
  bool checked,
  const Char &background
):
Widget{RectangleDefault, background, host},
caption_{caption},
checked_{checked}
{
  render();
  registerHandlers();
  focusPolicy(FocusPolicy::strong);
  layoutChanged();
}

void Checkbox::registerHandlers() {
  onKey(
    [this](const ui::Element &, const Event &event) {
      if (const auto key{event.as<KeyEvent>().key()}; key == ' ' or key == Key::Enter) {
        toggle(event);
        return true;
      }
      return false;
    }
  );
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
        toggle(event);
      }
      return wasArmed;
    }
  );
}

void Checkbox::checked(bool checked) {
  if (checked_ == checked) {
    return;
  }
  checked_ = checked;
  render();
}

void Checkbox::caption(const Text &caption) {
  caption_ = caption;
  render();
  layoutChanged();
}

auto Checkbox::onToggle(const Handler &handler) -> int {
  return on<ToggleEvent>(handler);
}

auto Checkbox::preferredSize() -> Vector {
  const auto metrics{checkboxMetrics(uiStyle(), caption_)};
  if (metrics.contentSize.x() <= 0 or metrics.contentSize.y() <= 0) {
    return Vector{0, 0};
  }
  return metrics.contentSize;
}

void Checkbox::render() {
  const auto size{area().size()};
  if (size.x() <= 0 or size.y() <= 0) {
    return;
  }
  const auto metrics{checkboxMetrics(uiStyle(), caption_)};
  const auto &glyphs{uiStyle().checkbox};
  const Text unchecked{glyphs.unchecked};
  const Text checked{glyphs.checked};
  auto visible{canvas(checkboxRoles[static_cast<size_t>(widgetState(armed_))])};
  const auto position{contentPosition(metrics.contentSize)};
  if (metrics.markerWidth > 0) {
    overlay(visible, checked_? checked: unchecked, position);
  }
  if (caption_.width() > 0) {
    overlay(visible, caption_, Vector{toDim(position.x() + metrics.markerWidth + metrics.gap), position.y()});
  }
  write(Vector{0, 0}, visible);
}

void Checkbox::toggle(const Event &event) {
  checked_ = not checked_;
  render();
  emit(ToggleEvent{UiEvent::causeOf(event), checked_});
  triggerActions();
}

} // namespace jwezel::ui
