#pragma once

#include "toggle_button.hh"

#include <term/text.hh>

namespace jwezel::ui {

/// A focusable checkbox with a caption to its right.
///
/// Space, Enter, or a left mouse click toggles it. A mouse press activates only if released inside the checkbox.
/// Glyphs and colors come from the root's UI and color styles. Programmatic `checked()` changes are silent; user
/// toggles emit a `ToggleEvent` and trigger the checkbox's actions.
struct Checkbox: ToggleButton {
  ///
  /// Create Checkbox with an explicit area
  ///
  /// @param      host        The host Surface and root context
  /// @param      area        The area
  /// @param      caption     The caption shown to the right of the glyph
  /// @param      checked     Whether the checkbox starts checked
  /// @param      background  The background
  Checkbox(
    SurfaceHost &host,
    const Rectangle &area,
    const Text &caption = {},
    bool checked = false,
    const Char &background = InheritBackground
  );

  ///
  /// Create Checkbox with its area assigned by the parent layout (e.g. a Box)
  ///
  /// @param      host        The host Surface and root context
  /// @param      caption     The caption shown to the right of the glyph
  /// @param      checked     Whether the checkbox starts checked
  /// @param      background  The background
  explicit Checkbox(
    SurfaceHost &host,
    const Text &caption = {},
    bool checked = false,
    const Char &background = InheritBackground
  );

  Checkbox(const Checkbox &) = delete;

  Checkbox(Checkbox &&) = delete;

  auto operator=(const Checkbox &) -> Checkbox & = delete;

  auto operator=(Checkbox &&) -> Checkbox & = delete;

  ~Checkbox() override = default;

  protected:
  void activate(const Event &event) override;

  [[nodiscard]] auto indicatorGlyphs() -> const ToggleGlyphs & override;

  [[nodiscard]] auto indicatorRoles() const -> const std::array<std::string_view, WidgetStates> & override;
};

} // namespace jwezel::ui
