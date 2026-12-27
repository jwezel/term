#pragma once

#include "ui_event.hh"
#include "ui_style.hh"
#include "widget.hh"

#include <array>
#include <cstddef>
#include <string_view>

namespace jwezel::ui {

struct ButtonGroup;

/// A checkable button was toggled by the user; the cause is the key or mouse input that changed it.
struct ToggleEvent: UiEvent {
  ///
  /// Create ToggleEvent
  ///
  /// @param[in]  cause    The key or mouse input that changed the button
  /// @param[in]  checked  Whether the button is checked after the change
  ToggleEvent(const Cause &cause, bool checked):
  UiEvent{cause},
  checked_{checked}
  {}

  /// Whether the button is checked after the change
  [[nodiscard]] auto checked() const -> bool {return checked_;}

  CLASS_ID(ToggleEvent);

  private:
  bool checked_;
};

/// Shared behavior of checkable buttons such as Checkbox and RadioButton.
///
/// A toggle button has a glyph, a caption to its right, and a checked state. Space, Enter, or a left mouse click
/// activates it only if the mouse button is released inside. Programmatic `checked()` changes are silent; derived
/// classes supply the glyphs and color roles and decide what activation means.
struct ToggleButton: Widget {
  ToggleButton(const ToggleButton &) = delete;

  ToggleButton(ToggleButton &&) = delete;

  auto operator=(const ToggleButton &) -> ToggleButton & = delete;

  auto operator=(ToggleButton &&) -> ToggleButton & = delete;

  ~ToggleButton() override = default;

  /// Get the checked state
  [[nodiscard]] auto checked() const -> bool {return checked_;}

  /// Set the checked state without notifying handlers or triggering actions
  ///
  /// @param[in]  checked  Whether the button is checked
  virtual void checked(bool checked);

  /// Get the caption shown to the right of the glyph
  [[nodiscard]] auto caption() const -> const Text & {return caption_;}

  /// Change the caption and redraw the widget
  ///
  /// @param[in]  caption  The new caption
  void caption(const Text &caption);

  /// Register a toggle handler
  ///
  /// The handler receives a `ToggleEvent`: `event.as<ToggleEvent>()`.
  ///
  /// @param[in]  handler  The handler
  ///
  /// @return     Index of the handler
  auto onToggle(const Handler &handler) -> int;

  /// The width of the widest glyph, a space, and the caption; the height of the tallest content
  [[nodiscard]] auto preferredSize() -> Vector override;

  protected:
  ToggleButton(
    SurfaceHost &host,
    const Rectangle &area,
    const Text &caption,
    bool checked,
    const Char &background
  );

  void render() override;

  /// Set the checked state and redraw, without notification
  void setChecked(bool checked);

  /// Emit a ToggleEvent with the given state; the controlling widget triggers actions
  void emitToggle(const UiEvent::Cause &cause, bool checked);

  /// Handle a key; Space and Enter activate the button
  virtual auto handleKeyEvent(const Event &event) -> bool;

  /// Do the user action of the widget
  virtual void activate(const Event &event) = 0;

  /// The glyphs of the widget, by unchecked and checked state
  [[nodiscard]] virtual auto indicatorGlyphs() -> const ToggleGlyphs & = 0;

  /// The color roles of the widget, in `WidgetState` order
  [[nodiscard]] virtual auto indicatorRoles() const -> const std::array<std::string_view, WidgetStates> & = 0;

  Text caption_;
  bool checked_{false};
  bool armed_{false}; // the left mouse button went down inside the button and is still down

  friend struct ButtonGroup;
};

} // namespace jwezel::ui
