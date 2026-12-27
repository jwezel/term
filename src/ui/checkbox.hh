#pragma once

#include "ui_event.hh"
#include "widget.hh"

#include <term/text.hh>

namespace jwezel::ui {

/// A checkbox was toggled by the user; the cause is the key or mouse input that toggled it.
struct ToggleEvent: UiEvent {
  ///
  /// Create ToggleEvent
  ///
  /// @param[in]  cause    The key or mouse input that toggled the checkbox
  /// @param[in]  checked  The state after the toggle
  ToggleEvent(const Cause &cause, bool checked):
  UiEvent{cause},
  checked_{checked}
  {}

  /// Whether the checkbox is checked after the toggle
  [[nodiscard]] auto checked() const -> bool {return checked_;}

  CLASS_ID(ToggleEvent);

  private:
  bool checked_;
};

/// A focusable checkbox with a caption to its right.
///
/// Space, Enter, or a left mouse click toggles it. A mouse press activates only if released inside the checkbox.
/// Glyphs and colors come from the root's UI and color styles. Programmatic `checked()` changes are silent; user
/// toggles emit a `ToggleEvent` and trigger the checkbox's actions.
struct Checkbox: Widget {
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

  /// Get the checked state
  [[nodiscard]] auto checked() const -> bool {return checked_;}

  /// Set the checked state without notifying handlers or triggering actions
  ///
  /// @param[in]  checked  Whether the checkbox is checked
  void checked(bool checked);

  /// Get the caption shown to the right of the checkbox glyph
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

  /// The width of the widest checkbox glyph, a space, and the caption; the height of the tallest content
  [[nodiscard]] auto preferredSize() -> Vector override;

  protected:
  void render() override;

  private:
  void registerHandlers();
  void toggle(const Event &event);

  Text caption_;
  bool checked_{false};
  bool armed_{false}; // the left mouse button went down inside the checkbox and is still down
};

} // namespace jwezel::ui
