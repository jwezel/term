#include "style_sheet.hh"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace jwezel::ui {

namespace {

auto prepareStyleData(StyleData input) -> StyleData {
  auto result{defaultStyleData()};
  result.ui = std::move(input.ui);
  for (auto &[role, color]: input.colors) {
    result.colors.insert_or_assign(role, std::move(color));
  }
  return result;
}

auto colorRoleMapFromData(const std::map<std::string, ColorData> &data) -> ColorRoleMap {
  ColorRoleMap result;
  for (const auto &[role, color]: data) {
    try {
      result.emplace(role, attributesFromColorData(color));
    } catch (const std::invalid_argument &error) {
      throw std::invalid_argument("color role '" + role + "': " + error.what());
    }
  }
  return result;
}

auto borderStyleFromData(const BorderStyleData &data) -> BorderStyle {
  if (data.strength != 1 and data.strength != 2) {
    throw std::invalid_argument("border strength must be 1 or 2");
  }
  if (data.dash < 0 or data.dash > 2) {
    throw std::invalid_argument("border dash must be 0, 1, or 2");
  }
  if (data.rounded and data.strength != 1) {
    throw std::invalid_argument("rounded corners require a light border");
  }
  return BorderStyle{static_cast<u1>(data.strength), static_cast<u1>(data.dash), data.rounded};
}

} // namespace

struct StyleSheet::Impl {
  StyleData data;
  ColorRoleMap roleMap;
  std::optional<BoxDecoration> boxDecoration;
  std::optional<TitleLineDecoration> titleLineDecoration;
  std::optional<NoDecoration> noDecoration;
  UiStyle ui;
  ColorStyle colors;

  explicit Impl(StyleData input):
  data{prepareStyleData(std::move(input))},
  roleMap{colorRoleMapFromData(data.colors)},
  boxDecoration{},
  titleLineDecoration{},
  noDecoration{},
  ui{uiStyleFromData(data.ui)},
  colors{roleMap}
  {
    const Decoration *decoration{nullptr};
    switch (data.ui.decoration.kind) {
      case DecorationKind::box:
      boxDecoration.emplace(
        borderStyleFromData(data.ui.decoration.box->active),
        borderStyleFromData(data.ui.decoration.box->inactive),
        data.ui.decoration.box->titleAlignment,
        static_cast<Dim>(data.ui.decoration.box->titlePadding)
      );
      decoration = &*boxDecoration;
      break;

      case DecorationKind::titleLine:
      titleLineDecoration.emplace();
      decoration = &*titleLineDecoration;
      break;

      case DecorationKind::none:
      noDecoration.emplace();
      decoration = &*noDecoration;
      break;

      case DecorationKind::defaultStyle:
      break;
    }
    ui.decoration = decoration;
  }
};

StyleSheet::StyleSheet(): StyleSheet{defaultStyleData()} {}

StyleSheet::StyleSheet(StyleData data): impl_{std::make_unique<Impl>(std::move(data))} {}

StyleSheet::StyleSheet(StyleSheet &&) noexcept = default;

auto StyleSheet::operator=(StyleSheet &&) noexcept -> StyleSheet & = default;

StyleSheet::~StyleSheet() = default;

auto StyleSheet::data() const -> const StyleData & {
  return impl_->data;
}

auto StyleSheet::uiStyle() const -> const UiStyle & {
  return impl_->ui;
}

auto StyleSheet::colorStyle() const -> const ColorStyle & {
  return impl_->colors;
}

} // namespace jwezel::ui
