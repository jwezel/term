#include "checkbox.hh"

namespace jwezel::ui {

Checkbox::Checkbox(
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

Checkbox::Checkbox(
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

void Checkbox::activate(const Event &event) {
  setChecked(not checked_);
  emitToggle(UiEvent::causeOf(event), checked_);
  triggerActions();
}

auto Checkbox::indicatorGlyphs() -> const ToggleGlyphs & {
  return uiStyle().checkbox;
}

auto Checkbox::indicatorRoles() const -> const std::array<std::string_view, WidgetStates> & {
  return checkboxRoles;
}

} // namespace jwezel::ui
