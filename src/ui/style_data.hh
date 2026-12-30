#pragma once

#include "color_style.hh"
#include "ui_style.hh"

#include <term/text.hh>

#include <array>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

namespace jwezel::ui {

/// Serialized form of a bracket pair
struct BracketsData {
  std::string left;  ///< Glyphs displayed before the widget's content.
  std::string right; ///< Glyphs displayed after the widget's content.

  [[nodiscard]] auto operator==(const BracketsData &) const -> bool = default;
};

/// Serialized form of scrollbar glyphs
struct ScrollBarGlyphsData {
  std::string track; ///< Glyph drawn on the track.
  std::string thumb; ///< Glyph drawn on the thumb.

  [[nodiscard]] auto operator==(const ScrollBarGlyphsData &) const -> bool = default;
};

/// Serialized form of toggle-button glyphs
struct ToggleGlyphsData {
  std::string unchecked{"[ ]"}; ///< Glyph when unchecked.
  std::string checked{"[✓]"};   ///< Glyph when checked.

  [[nodiscard]] auto operator==(const ToggleGlyphsData &) const -> bool = default;
};

/// Serialized form of tree-table outline glyphs
struct TreeGlyphsData {
  std::string branch{"├─"};    ///< Connector for a node followed by a sibling.
  std::string last{"└─"};      ///< Connector for the last sibling.
  std::string vertical{"│ "};  ///< Continuation of an ancestor that has a following sibling.
  std::string blank{"  "};     ///< Indentation below an ancestor without a following sibling.
  std::string expanded{"▾ "};  ///< Marker for an expanded branch.
  std::string collapsed{"▸ "}; ///< Marker for a collapsed branch.
  std::string leaf{"  "};      ///< Marker slot for a leaf.

  [[nodiscard]] auto operator==(const TreeGlyphsData &) const -> bool = default;
};

/// Serialized form of border line style
struct BorderStyleData {
  int strength{1};       ///< 1 for a light line, 2 for a heavy one.
  int dash{0};           ///< 0 for a solid line, 1 or 2 for dashed.
  bool rounded{false};   ///< Rounded corners (only for light lines).

  [[nodiscard]] auto operator==(const BorderStyleData &) const -> bool = default;
};

/// Serialized form of a box decoration
struct BoxDecorationData {
  BorderStyleData active;  ///< Border style of the active state.
  BorderStyleData inactive{1, 1, false}; ///< Border style of the inactive state.
  Alignment titleAlignment{Alignment::left}; ///< Where the title is in the top line.
  int titlePadding{0}; ///< Spaces on each side of the title.

  [[nodiscard]] auto operator==(const BoxDecorationData &) const -> bool = default;
};

/// Kind of a built-in window decoration
enum class DecorationKind: u1 {
  defaultStyle, ///< The default decoration.
  box,          ///< A box decoration with configurable borders.
  titleLine,    ///< A title line without a frame.
  none          ///< No frame.
};

/// Serialized form of a window decoration
struct DecorationData {
  DecorationKind kind{DecorationKind::defaultStyle}; ///< Which built-in decoration to use.
  std::optional<BoxDecorationData> box; ///< Box decoration settings when `kind` is `box`.

  [[nodiscard]] auto operator==(const DecorationData &) const -> bool = default;
};

/// Serialized form of the UI style
struct UiStyleData {
  std::array<BracketsData, WidgetStates> button{ ///< Button glyphs for normal, focus, and active states.
    BracketsData{"[ ", " ]"}, BracketsData{"< ", " >"}, BracketsData{"< ", " >"}
  };
  std::array<BracketsData, WidgetStates> dropDown{ ///< Drop-down glyphs by state.
    BracketsData{"[ ", " ▼ ]"}, BracketsData{"[ ", " ▼ ]"}, BracketsData{"[ ", " ▼ ]"}
  };
  std::array<BracketsData, WidgetStates> menu{ ///< Menu-button glyphs by state.
    BracketsData{"[ ", " ]"}, BracketsData{"< ", " >"}, BracketsData{"< ", " >"}
  };
  std::array<BracketsData, WidgetStates> tab{ ///< Tab glyphs for normal, focus, and active.
    BracketsData{" ", " "}, BracketsData{"<", ">"}, BracketsData{"[", "]"}
  };
  BracketsData popup{" ", " "}; ///< Glyphs surrounding each item in a drop-down popup.
  BracketsData list{" ", " "}; ///< Glyphs surrounding each item in a list box.
  std::string listMarker{"🢒"}; ///< Marker shown before the current item in caret mode.
  ItemSelectionStyle itemSelectionStyle{ItemSelectionStyle::highlight}; ///< Current-item style for list boxes.
  std::string labelSuffix{}; ///< Suffix shown after the text of a label that has a buddy.
  std::string menuCheck{"✓"}; ///< Mark in front of a checked menu item.
  std::string menuSubmenu{"▸"}; ///< Mark after a menu item that opens a submenu.
  PopupPlacement popupPlacement{PopupPlacement::inside}; ///< Where a popup opens.
  ScrollBarGlyphsData scrollBarVertical{"│", "█"}; ///< Glyphs of a vertical scrollbar.
  ScrollBarGlyphsData scrollBarHorizontal{"─", "█"}; ///< Glyphs of a horizontal scrollbar.
  ToggleGlyphsData checkbox{}; ///< Checkbox glyphs.
  ToggleGlyphsData radioButton{"( )", "(•)"}; ///< Radio-button glyphs.
  TreeGlyphsData tree{}; ///< Tree-table hierarchy outline glyphs.
  DecorationData decoration{}; ///< Window decoration configuration.

  [[nodiscard]] auto operator==(const UiStyleData &) const -> bool = default;
};

/// Serialized form of character attributes
struct ColorData {
  std::string fg{"none"};         ///< Foreground color: `none`, `transparent`, or `#rrggbb`.
  std::string bg{"none"};         ///< Background color: `none`, `transparent`, or `#rrggbb`.
  std::vector<std::string> attr;  ///< Attribute names: `bold`, `underline`, `reverse`, `blink`.
  std::string mix{"default"};     ///< Combining mode: `default`, `merge`, `mix`, `replace`, `ignore`.

  [[nodiscard]] auto operator==(const ColorData &) const -> bool = default;
};

/// Serialized form of a complete style sheet
struct StyleData {
  UiStyleData ui; ///< Glyph and decoration style.
  std::map<std::string, ColorData> colors; ///< Color roles by name.

  [[nodiscard]] auto operator==(const StyleData &) const -> bool = default;
};

/// Convert an RGB color to its JSON string representation
///
/// Returns `none`, `transparent`, or `#rrggbb`. Channels must be finite and in `[0, 1]`; they are quantized to 8 bits
/// using the same truncation as terminal output.
///
/// @throws     std::invalid_argument if a channel is not finite or outside `[0, 1]`
auto rgbToString(const Rgb &color) -> std::string;

/// Parse an RGB color from its JSON string representation
///
/// @param[in]  text  `none`, `transparent`, or `#rrggbb` (case-insensitive)
/// @return     The color
/// @throws     std::invalid_argument if the text is not a recognized color
auto rgbFromString(std::string_view text) -> Rgb;

/// Convert character attributes to their serialized form
auto colorDataFromAttributes(const CharAttributes &attributes) -> ColorData;

/// Convert serialized color data to character attributes
///
/// @throws std::invalid_argument if a color, attribute name, or mix mode is invalid
auto attributesFromColorData(const ColorData &data) -> CharAttributes;

/// Convert a UI style to its serialized form
///
/// @throws std::invalid_argument if the style refers to an unsupported custom decoration
auto uiStyleToData(const UiStyle &style) -> UiStyleData;

/// Build a UI style view from serialized data
///
/// Strings in the result refer to `data`; the returned view's decoration is exactly `decoration` (or null, which means
/// the library default decoration). The decoration descriptor in `data` is validated here, but this function does not
/// construct or select a built-in decoration; `StyleSheet` owns that decoration and passes it here.
///
/// @throws std::invalid_argument if decoration data is invalid or `decoration` does not match its kind
auto uiStyleFromData(const UiStyleData &data, const Decoration *decoration = nullptr) -> UiStyle;

/// Convert serialized border style to its border style value
///
/// @throws std::invalid_argument if the strength, dash, or rounded-corner combination is invalid
auto borderStyleFromData(const BorderStyleData &data) -> BorderStyle;

/// Convert a constexpr color-role table to its serialized form
template<std::size_t N>
auto colorRolesData(const ColorRoles<N> &roles) -> std::map<std::string, ColorData> {
  std::map<std::string, ColorData> result;
  for (const auto &[role, attributes]: roles) {
    result.emplace(std::string{role.data(), role.size()}, colorDataFromAttributes(attributes));
  }
  return result;
}

/// Convert an owned runtime color-role map to its serialized form
auto colorRoleMapData(const ColorRoleMap &roles) -> std::map<std::string, ColorData>;

/// Convert a runtime color-role map to its serialized form
auto styleData(const UiStyle &style, const ColorRoleMap &colors) -> StyleData;

/// Convert a constexpr UI style and color-role table to serialized data
template<std::size_t N>
auto styleData(const UiStyle &style, const ColorRoles<N> &colors) -> StyleData {
  return StyleData{uiStyleToData(style), colorRolesData(colors)};
}

/// Get the serialized form of the default style
auto defaultStyleData() -> StyleData;

} // namespace jwezel::ui
