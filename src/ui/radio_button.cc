#include "radio_button.hh"

#include "button_group.hh"

#include <term/event.hh>
#include <term/keyboard.hh>

namespace jwezel::ui {

RadioButton::RadioButton(
  SurfaceHost &host,
  const Rectangle &area,
  const Text &caption,
  bool checked,
  const Char &background
):
ToggleButton{host, area, caption, checked, background}
{
  render();
  layoutChanged();
}

RadioButton::RadioButton(
  SurfaceHost &host,
  const Text &caption,
  bool checked,
  const Char &background
):
ToggleButton{host, RectangleDefault, caption, checked, background}
{
  render();
  layoutChanged();
}

RadioButton::~RadioButton() {
  if (group_) {
    group_->forget(*this);
  }
}

void RadioButton::checked(bool checked) {
  if (group_) {
    if (checked) {
      group_->select(*this);
    } else if (group_->selected() == this) {
      group_->clearSelection();
    }
  } else {
    setChecked(checked);
  }
}

void RadioButton::activate(const Event &event) {
  if (checked_) {
    return;
  }
  if (group_) {
    group_->activate(*this, event);
    return;
  }
  setChecked(true);
  emitToggle(UiEvent::causeOf(event), true);
  triggerActions();
}

auto RadioButton::handleKeyEvent(const Event &event) -> bool {
  const auto key{event.as<KeyEvent>().key()};
  if (group_) {
    if (key == Key::Left or key == Key::Up) {
      return group_->move(*this, -1, event);
    }
    if (key == Key::Right or key == Key::Down) {
      return group_->move(*this, 1, event);
    }
  }
  return ToggleButton::handleKeyEvent(event);
}

auto RadioButton::indicatorGlyphs() -> const ToggleGlyphs & {
  return uiStyle().radioButton;
}

auto RadioButton::indicatorRoles() const -> const std::array<std::string_view, WidgetStates> & {
  return radioButtonRoles;
}

} // namespace jwezel::ui
