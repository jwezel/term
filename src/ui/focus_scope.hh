#pragma once

namespace jwezel::ui {

struct Widget;

///
/// A group of widgets that takes part in the root focus order as one pluggable scope
///
/// The scope owns the local focus order (as a weak reference list); the root walks its entries and calls `first()` or
/// `last()` to enter the scope and `next()`/`previous()` while the focus is inside it. A `nullptr` result exits the
/// scope and continues with the next/previous root focus entry. The scope does not own widgets or a surface.
struct FocusScope {
  virtual ~FocusScope() = default;

  /// Get the first focusable widget in the scope, or nullptr if there is none
  [[nodiscard]] virtual auto first() -> Widget * = 0;

  /// Get the last focusable widget in the scope, or nullptr if there is none
  [[nodiscard]] virtual auto last() -> Widget * = 0;

  /// Get the focusable widget after the current one in the scope, or nullptr at the end
  [[nodiscard]] virtual auto next(Widget &current) -> Widget * = 0;

  /// Get the focusable widget before the current one in the scope, or nullptr at the beginning
  [[nodiscard]] virtual auto previous(Widget &current) -> Widget * = 0;

  /// Whether a widget is a member of the scope in any state
  ///
  /// A controller with several pages (TabView) may contain widgets on inactive pages; use `active()` to ask whether
  /// a widget is in the scope's current traversal.
  ///
  /// @param      widget  The widget
  /// @return     Whether the scope contains the widget
  [[nodiscard]] virtual auto contains(const Widget *widget) const -> bool = 0;

  /// Whether a widget is in the scope's current active traversal
  ///
  /// The default is the same as `contains()`; hosts that switch pages override it.
  ///
  /// @param      widget  The widget
  /// @return     Whether the widget is currently traversed by this scope
  [[nodiscard]] virtual auto active(const Widget *widget) const -> bool {return contains(widget);}
};

} // namespace jwezel::ui
