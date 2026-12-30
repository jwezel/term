#include "style_sheet.hh"

#include <optional>
#include <stdexcept>
#include <string>
#include <utility>

namespace jwezel::ui {

namespace {

auto prepareStyleData(StyleData input) -> std::pair<StyleData, ColorRoleMap> {
  auto data{defaultStyleData()};
  auto roleMap{defaultColorRoleMap()};
  data.ui = std::move(input.ui);
  for (auto &[role, color]: input.colors) {
    try {
      roleMap.insert_or_assign(role, attributesFromColorData(color));
    } catch (const std::invalid_argument &error) {
      throw std::invalid_argument("color role '" + role + "': " + error.what());
    }
    data.colors.insert_or_assign(role, std::move(color));
  }
  return {std::move(data), std::move(roleMap)};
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

  Impl(): Impl{defaultStyleData(), defaultColorRoleMap()} {}

  explicit Impl(std::pair<StyleData, ColorRoleMap> prepared):
    Impl{std::move(prepared.first), std::move(prepared.second)} {}

  explicit Impl(StyleData input): Impl{prepareStyleData(std::move(input))} {}

  Impl(StyleData preparedData, ColorRoleMap preparedRoles):
  data{std::move(preparedData)},
  roleMap{std::move(preparedRoles)},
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

StyleSheet::StyleSheet(): impl_{std::make_unique<Impl>()} {}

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
