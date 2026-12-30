#pragma once

#include "style_data.hh"

#include <memory>

namespace jwezel::ui {

/// An owned, validated style sheet with views for widgets
///
/// A style sheet owns its serialized data, the runtime color role map, any built-in decoration selected by the style
/// data, and the `UiStyle` / `ColorStyle` views that refer to them. The views returned by `uiStyle()` and
/// `colorStyle()` remain valid for the lifetime of the owning sheet, including across move construction. Move
/// assignment destroys the target's previous state, invalidating views previously returned by the target.
class StyleSheet {
  public:
  /// Create the default style sheet
  StyleSheet();

  /// Create a style sheet from serialized style data
  ///
  /// Color roles in `data` are overlaid on the default color roles; fields in `data.ui` are used as given.
  ///
  /// @param[in]  data  The style data
  /// @throws std::invalid_argument if the data contains an invalid color, attribute, mix mode, decoration, or role
  explicit StyleSheet(StyleData data);

  StyleSheet(const StyleSheet &) = delete;

  StyleSheet(StyleSheet &&) noexcept;

  auto operator=(const StyleSheet &) -> StyleSheet & = delete;

  auto operator=(StyleSheet &&) noexcept -> StyleSheet &;

  ~StyleSheet();

  /// Get the serialized style data
  [[nodiscard]] auto data() const -> const StyleData &;

  /// Get the UI style view
  [[nodiscard]] auto uiStyle() const -> const UiStyle &;

  /// Get the color style view
  [[nodiscard]] auto colorStyle() const -> const ColorStyle &;

  private:
  struct Impl;
  std::unique_ptr<Impl> impl_;
};

} // namespace jwezel::ui
