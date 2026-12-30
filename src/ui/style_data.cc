#include "style_data.hh"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <stdexcept>
#include <string>
#include <utility>

namespace jwezel::ui {

namespace {

auto hexDigit(char value) -> int {
  if (value >= '0' and value <= '9') {
    return value - '0';
  }
  if (value >= 'a' and value <= 'f') {
    return value - 'a' + 10;
  }
  if (value >= 'A' and value <= 'F') {
    return value - 'A' + 10;
  }
  throw std::invalid_argument(std::format("invalid hex digit '{}'", value));
}

auto byteChannel(f4 channel) -> int {
  if (not std::isfinite(channel) or channel < 0.0f or channel > 1.0f) {
    throw std::invalid_argument(std::format("color channel {} is outside [0, 1]", channel));
  }
  return std::clamp(static_cast<int>(HighColor * channel), 0, HighColor);
}

struct AttributeEntry {
  std::string_view name;
  Attributes bit;
};

constexpr std::array<AttributeEntry, 4> attributeTable{{
  {"bold", bold},
  {"underline", underline},
  {"reverse", reverse},
  {"blink", blink},
}};

struct MixModeEntry {
  std::string_view name;
  AttributeMode mode;
};

constexpr std::array<MixModeEntry, 5> mixModeTable{{
  {"default", AttributeMode::default_},
  {"merge", AttributeMode::merge},
  {"mix", AttributeMode::mix},
  {"replace", AttributeMode::replace},
  {"ignore", AttributeMode::ignore},
}};

auto attributeName(std::string_view name) -> Attributes {
  for (const auto &entry: attributeTable) {
    if (entry.name == name) {
      return entry.bit;
    }
  }
  throw std::invalid_argument(std::format("unknown attribute '{}'", name));
}

auto attributeNames(Attributes attributes) -> std::vector<std::string> {
  auto known{Attributes{}};
  for (const auto &entry: attributeTable) {
    known = static_cast<Attributes>(known | entry.bit);
  }
  if ((attributes & ~known) != 0) {
    throw std::invalid_argument(std::format("unknown character attributes bitmask {}", attributes));
  }
  std::vector<std::string> names;
  for (const auto &entry: attributeTable) {
    if ((attributes & entry.bit) != 0) {
      names.emplace_back(entry.name);
    }
  }
  return names;
}

auto mixModeName(AttributeMode mode) -> std::string_view {
  for (const auto &entry: mixModeTable) {
    if (entry.mode == mode) {
      return entry.name;
    }
  }
  throw std::invalid_argument("unknown attribute mix mode");
}

auto mixModeFromName(std::string_view name) -> AttributeMode {
  for (const auto &entry: mixModeTable) {
    if (entry.name == name) {
      return entry.mode;
    }
  }
  throw std::invalid_argument(std::format("unknown attribute mix mode '{}'", name));
}

auto bracketsToData(const Brackets &brackets) -> BracketsData {
  return BracketsData{std::string{brackets.left}, std::string{brackets.right}};
}

auto bracketsFromData(const BracketsData &brackets) -> Brackets {
  return Brackets{brackets.left, brackets.right};
}

template<std::size_t N>
auto bracketsArrayToData(const std::array<Brackets, N> &values) -> std::array<BracketsData, N> {
  std::array<BracketsData, N> result;
  for (std::size_t index{0}; index < N; ++index) {
    result[index] = bracketsToData(values[index]);
  }
  return result;
}

template<std::size_t N>
auto bracketsArrayFromData(const std::array<BracketsData, N> &values) -> std::array<Brackets, N> {
  std::array<Brackets, N> result;
  for (std::size_t index{0}; index < N; ++index) {
    result[index] = bracketsFromData(values[index]);
  }
  return result;
}

auto validateAlignment(Alignment alignment) -> Alignment {
  switch (alignment) {
    case Alignment::left:
    case Alignment::center:
    case Alignment::right:
    return alignment;
  }
  throw std::invalid_argument("unknown alignment");
}

auto borderStyleToData(const BorderStyle &style) -> BorderStyleData {
  const auto rounded{style.rounded};
  return BorderStyleData{static_cast<int>(style.strength), static_cast<int>(style.dash), rounded};
}

auto boxDecorationToData(const BoxDecoration &decoration) -> BoxDecorationData {
  return BoxDecorationData{
    borderStyleToData(decoration.border(DecorationState::active)),
    borderStyleToData(decoration.border(DecorationState::inactive)),
    decoration.titleAlignment(),
    static_cast<int>(decoration.titlePadding())
  };
}

void validateDecoration(const DecorationData &data) {
  if (data.kind != DecorationKind::box and data.box.has_value()) {
    throw std::invalid_argument("decoration.box is only valid with kind 'box'");
  }
  if (data.kind == DecorationKind::box) {
    if (not data.box.has_value()) {
      throw std::invalid_argument("decoration kind 'box' requires decoration.box");
    }
    borderStyleFromData(data.box->active);
    borderStyleFromData(data.box->inactive);
    validateAlignment(data.box->titleAlignment);
    constexpr auto maxPadding{std::numeric_limits<Dim>::max()};
    if (data.box->titlePadding < 0 or data.box->titlePadding > maxPadding) {
      throw std::invalid_argument(
        std::format("decoration titlePadding {} must be between 0 and {}", data.box->titlePadding, maxPadding)
      );
    }
  }
}

} // namespace

auto borderStyleFromData(const BorderStyleData &data) -> BorderStyle {
  if (data.strength != 1 and data.strength != 2) {
    throw std::invalid_argument(std::format("border strength {} must be 1 or 2", data.strength));
  }
  if (data.dash < 0 or data.dash > 2) {
    throw std::invalid_argument(std::format("border dash {} must be 0, 1, or 2", data.dash));
  }
  if (data.rounded and data.strength != 1) {
    throw std::invalid_argument("rounded corners require a light border");
  }
  return BorderStyle{static_cast<u1>(data.strength), static_cast<u1>(data.dash), data.rounded};
}

auto rgbToString(const Rgb &color) -> std::string {
  if (color == RgbNone) {
    return "none";
  }
  if (color == RgbTransparent) {
    return "transparent";
  }
  return std::format(
    "#{:02x}{:02x}{:02x}",
    byteChannel(color.r),
    byteChannel(color.g),
    byteChannel(color.b)
  );
}

auto rgbFromString(std::string_view text) -> Rgb {
  if (text == "none") {
    return RgbNone;
  }
  if (text == "transparent") {
    return RgbTransparent;
  }
  if (text.size() != 7 or text[0] != '#') {
    throw std::invalid_argument(std::format("color '{}' must be 'none', 'transparent', or '#rrggbb'", text));
  }
  const auto red{(hexDigit(text[1]) << 4) | hexDigit(text[2])};
  const auto green{(hexDigit(text[3]) << 4) | hexDigit(text[4])};
  const auto blue{(hexDigit(text[5]) << 4) | hexDigit(text[6])};
  const auto scale{static_cast<f4>(HighColor)};
  return Rgb{static_cast<f4>(red) / scale, static_cast<f4>(green) / scale, static_cast<f4>(blue) / scale};
}

auto colorDataFromAttributes(const CharAttributes &attributes) -> ColorData {
  return ColorData{
    rgbToString(attributes.fg),
    rgbToString(attributes.bg),
    attributeNames(attributes.attr),
    std::string{mixModeName(attributes.mix)}
  };
}

auto attributesFromColorData(const ColorData &data) -> CharAttributes {
  auto attributes{Attributes{0}};
  for (const auto &name: data.attr) {
    attributes |= attributeName(name);
  }
  return CharAttributes{rgbFromString(data.fg), rgbFromString(data.bg), attributes, mixModeFromName(data.mix)};
}

auto uiStyleToData(const UiStyle &style) -> UiStyleData {
  UiStyleData data;
  data.button = bracketsArrayToData(style.button);
  data.dropDown = bracketsArrayToData(style.dropDown);
  data.menu = bracketsArrayToData(style.menu);
  data.tab = bracketsArrayToData(style.tab);
  data.popup = bracketsToData(style.popup);
  data.list = bracketsToData(style.list);
  data.listMarker = std::string{style.listMarker};
  data.itemSelectionStyle = style.itemSelectionStyle;
  data.labelSuffix = std::string{style.labelSuffix};
  data.menuCheck = std::string{style.menuCheck};
  data.menuSubmenu = std::string{style.menuSubmenu};
  data.popupPlacement = style.popupPlacement;
  data.scrollBarVertical = ScrollBarGlyphsData{
    std::string{style.scrollBarVertical.track},
    std::string{style.scrollBarVertical.thumb}
  };
  data.scrollBarHorizontal = ScrollBarGlyphsData{
    std::string{style.scrollBarHorizontal.track},
    std::string{style.scrollBarHorizontal.thumb}
  };
  data.checkbox = ToggleGlyphsData{std::string{style.checkbox.unchecked}, std::string{style.checkbox.checked}};
  data.radioButton = ToggleGlyphsData{
    std::string{style.radioButton.unchecked},
    std::string{style.radioButton.checked}
  };
  data.tree = TreeGlyphsData{
    std::string{style.tree.branch},
    std::string{style.tree.last},
    std::string{style.tree.vertical},
    std::string{style.tree.blank},
    std::string{style.tree.expanded},
    std::string{style.tree.collapsed},
    std::string{style.tree.leaf}
  };
  if (style.decoration == nullptr) {
    data.decoration = DecorationData{};
  } else if (const auto *box{dynamic_cast<const BoxDecoration *>(style.decoration)}) {
    data.decoration = DecorationData{DecorationKind::box, boxDecorationToData(*box)};
  } else if (dynamic_cast<const TitleLineDecoration *>(style.decoration)) {
    data.decoration = DecorationData{DecorationKind::titleLine, std::nullopt};
  } else if (dynamic_cast<const NoDecoration *>(style.decoration)) {
    data.decoration = DecorationData{DecorationKind::none, std::nullopt};
  } else {
    throw std::invalid_argument("custom decorations cannot be serialized");
  }
  return data;
}

auto uiStyleFromData(const UiStyleData &data, const Decoration *decoration) -> UiStyle {
  validateDecoration(data.decoration);
  if (decoration != nullptr) {
    const auto matches{
      data.decoration.kind == DecorationKind::defaultStyle or
      (data.decoration.kind == DecorationKind::box and dynamic_cast<const BoxDecoration *>(decoration) != nullptr) or
      (data.decoration.kind == DecorationKind::titleLine and
        dynamic_cast<const TitleLineDecoration *>(decoration) != nullptr) or
      (data.decoration.kind == DecorationKind::none and dynamic_cast<const NoDecoration *>(decoration) != nullptr)
    };
    if (not matches) {
      throw std::invalid_argument("decoration does not match decoration kind");
    }
  }
  UiStyle style;
  style.decoration = decoration;
  style.button = bracketsArrayFromData(data.button);
  style.dropDown = bracketsArrayFromData(data.dropDown);
  style.menu = bracketsArrayFromData(data.menu);
  style.tab = bracketsArrayFromData(data.tab);
  style.popup = bracketsFromData(data.popup);
  style.list = bracketsFromData(data.list);
  style.listMarker = data.listMarker;
  style.itemSelectionStyle = data.itemSelectionStyle;
  style.labelSuffix = data.labelSuffix;
  style.menuCheck = data.menuCheck;
  style.menuSubmenu = data.menuSubmenu;
  style.popupPlacement = data.popupPlacement;
  style.scrollBarVertical = ScrollBarGlyphs{data.scrollBarVertical.track, data.scrollBarVertical.thumb};
  style.scrollBarHorizontal = ScrollBarGlyphs{data.scrollBarHorizontal.track, data.scrollBarHorizontal.thumb};
  style.checkbox = ToggleGlyphs{data.checkbox.unchecked, data.checkbox.checked};
  style.radioButton = ToggleGlyphs{data.radioButton.unchecked, data.radioButton.checked};
  style.tree = TreeGlyphs{
    data.tree.branch,
    data.tree.last,
    data.tree.vertical,
    data.tree.blank,
    data.tree.expanded,
    data.tree.collapsed,
    data.tree.leaf
  };
  return style;
}

auto colorRoleMapData(const ColorRoleMap &roles) -> std::map<std::string, ColorData> {
  std::map<std::string, ColorData> result;
  for (const auto &[role, attributes]: roles) {
    result.emplace(role, colorDataFromAttributes(attributes));
  }
  return result;
}

auto styleData(const UiStyle &style, const ColorRoleMap &colors) -> StyleData {
  return StyleData{uiStyleToData(style), colorRoleMapData(colors)};
}

auto defaultStyleData() -> StyleData {
  static const StyleData defaults{styleData(defaultUiStyle(), defaultColorRoleMap())};
  return defaults;
}

} // namespace jwezel::ui
