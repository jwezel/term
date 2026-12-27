#pragma once

#include "toggle_button.hh"

#include <term/text.hh>

namespace jwezel::ui {

struct ButtonGroup;

/// A focusable radio button with a caption to its right.
///
/// Space, Enter, or a left mouse click selects the radio button; selecting an already selected radio button does not
/// unselect it. A `ButtonGroup` makes radio buttons mutually exclusive and handles arrow-key navigation. Glyphs and
/// colors come from `UiStyle::radioButton` and `radioButtonRoles`. Programmatic `checked()` changes are silent; user
/// selections emit a `ToggleEvent` and trigger the selected radio button's actions.
struct RadioButton: ToggleButton {
  ///
  /// Create RadioButton with an explicit area
  ///
  /// @param      host        The host Surface and root context
  /// @param      area        The area
  /// @param      caption     The caption shown to the right of the glyph
  /// @param      checked     Whether the radio starts checked
  /// @param      background  The background
  RadioButton(
    SurfaceHost &host,
    const Rectangle &area,
    const Text &caption = {},
    bool checked = false,
    const Char &background = InheritBackground
  );

  ///
  /// Create RadioButton with its area assigned by the parent layout (e.g. a Box)
  ///
  /// @param      host        The host Surface and root context
  /// @param      caption     The caption shown to the right of the glyph
  /// @param      checked     Whether the radio starts checked
  /// @param      background  The background
  explicit RadioButton(
    SurfaceHost &host,
    const Text &caption = {},
    bool checked = false,
    const Char &background = InheritBackground
  );

  RadioButton(const RadioButton &) = delete;

  RadioButton(RadioButton &&) = delete;

  auto operator=(const RadioButton &) -> RadioButton & = delete;

  auto operator=(RadioButton &&) -> RadioButton & = delete;

  ~RadioButton() override;

  using ToggleButton::checked;

  /// Get the weak reference to the button group, or nullptr when the radio is standalone
  [[nodiscard]] auto group() const -> ButtonGroup * {return group_;}

  /// Select or clear the radio button silently through its group when it belongs to one
  ///
  /// @param[in]  checked  Whether the radio should be checked
  void checked(bool checked) override;

  protected:
  void activate(const Event &event) override;

  auto handleKeyEvent(const Event &event) -> bool override;

  [[nodiscard]] auto indicatorGlyphs() -> const ToggleGlyphs & override;

  [[nodiscard]] auto indicatorRoles() const -> const std::array<std::string_view, WidgetStates> & override;

  private:
  ButtonGroup *group_{nullptr}; // weak reference

  friend struct ButtonGroup;
};

} // namespace jwezel::ui
