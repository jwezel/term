#include <ui/color_style.hh>
#include <ui/decoration.hh>
#include <ui/style_data.hh>
#include <ui/style_json.hh>
#include <ui/style_sheet.hh>
#include <ui/ui_style.hh>

#include <term/text.hh>

#include <doctest/doctest.h>

#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

#include <unistd.h>

using
  jwezel::Alignment,
  jwezel::AttributeMode,
  jwezel::Attributes,
  jwezel::blink,
  jwezel::bold,
  jwezel::CharAttributes,
  jwezel::f4,
  jwezel::reverse,
  jwezel::Rgb,
  jwezel::RgbBlue,
  jwezel::RgbGray9,
  jwezel::RgbNone,
  jwezel::RgbRed,
  jwezel::RgbTransparent,
  jwezel::RgbWhite,
  jwezel::RgbYellow,
  jwezel::underline,
  jwezel::ui::attributesFromColorData,
  jwezel::ui::BorderStyleData,
  jwezel::ui::BoxDecoration,
  jwezel::ui::BoxDecorationData,
  jwezel::ui::colorDataFromAttributes,
  jwezel::ui::ColorData,
  jwezel::ui::ColorRoleMap,
  jwezel::ui::ColorRoles,
  jwezel::ui::ColorStyle,
  jwezel::ui::DecorationData,
  jwezel::ui::DecorationKind,
  jwezel::ui::DecorationState,
  jwezel::ui::defaultColorRoleMap,
  jwezel::ui::defaultColorStyle,
  jwezel::ui::defaultStyleData,
  jwezel::ui::defaultUiStyle,
  jwezel::ui::loadStyleSheet,
  jwezel::ui::NoDecoration,
  jwezel::ui::rgbFromString,
  jwezel::ui::rgbToString,
  jwezel::ui::saveStyleSheet,
  jwezel::ui::StyleData,
  jwezel::ui::StyleSheet,
  jwezel::ui::styleSheetFromJson,
  jwezel::ui::styleSheetToJson,
  jwezel::ui::styleData,
  jwezel::ui::TitleLineDecoration,
  jwezel::ui::uiStyleFromData,
  jwezel::ui::uiStyleToData,
  jwezel::ui::UiStyle,
  jwezel::ui::UiStyleData;

namespace {

constexpr ColorRoles<3> roles{
  {"title", CharAttributes{RgbYellow, RgbNone, bold, AttributeMode::merge}},
  {"frame", CharAttributes{RgbBlue, RgbRed, reverse}},
  {"transparent", CharAttributes{RgbTransparent, RgbNone}},
};

void checkAttributes(const CharAttributes &actual, const CharAttributes &expected) {
  CHECK_EQ(rgbToString(actual.fg), rgbToString(expected.fg));
  CHECK_EQ(rgbToString(actual.bg), rgbToString(expected.bg));
  CHECK_EQ(actual.attr, expected.attr);
  CHECK_EQ(actual.mix, expected.mix);
}

} // namespace

TEST_CASE("Style serialization") {
  SUBCASE("Default style round-trips through JSON") {
    const StyleSheet sheet;
    const auto json{styleSheetToJson(sheet)};
    CHECK_NE(json.find("\"ui\""), std::string::npos);
    CHECK_NE(json.find("\"colors\""), std::string::npos);
    const auto loaded{styleSheetFromJson(json)};
    REQUIRE(loaded.has_value());
    CHECK_EQ(loaded->uiStyle().labelSuffix, defaultUiStyle().labelSuffix);
    CHECK_EQ(loaded->uiStyle().tree.branch, defaultUiStyle().tree.branch);
    CHECK_EQ(loaded->uiStyle().checkbox.checked, defaultUiStyle().checkbox.checked);
    CHECK_EQ(loaded->uiStyle().button[0].left, defaultUiStyle().button[0].left);
    CHECK_EQ(loaded->uiStyle().button[2].right, defaultUiStyle().button[2].right);
    for (const auto &[role, attributes]: defaultColorRoleMap()) {
      checkAttributes(loaded->colorStyle()[role], attributes);
    }
    CHECK_EQ(loaded->colorStyle()["unknown.role"], CharAttributes{});

    const auto blank{styleSheetFromJson("{}")};
    REQUIRE(blank.has_value());
    CHECK_EQ(styleSheetToJson(*blank), styleSheetToJson(StyleSheet{}));
    CHECK_EQ(blank->data(), defaultStyleData());
    CHECK_EQ(uiStyleToData(defaultUiStyle()), UiStyleData{});
  }

  SUBCASE("Constexpr styles and color roles serialize and load") {
    constexpr ColorStyle style{roles};
    static_assert(roles.find("title") != roles.end());
    const auto data{styleData(UiStyle{}, roles)};
    CHECK_EQ(data.colors.at("title").fg, "#ffff00");
    CHECK_EQ(data.colors.at("frame").bg, "#ff0000");
    CHECK_EQ(data.colors.at("transparent").fg, "transparent");
    const auto json{rfl::json::write(data)};
    const auto direct{rfl::json::read<StyleData, jwezel::ui::StyleJsonProcessors>(json)};
    REQUIRE(direct.has_value());
    CHECK_EQ(direct->ui.tree.branch, defaultUiStyle().tree.branch);
    const auto sheet{styleSheetFromJson(json)};
    REQUIRE(sheet.has_value());
    CHECK_EQ(sheet->colorStyle()["title"].fg, RgbYellow);
    CHECK_EQ(sheet->colorStyle()["title"].attr, bold);
    CHECK_EQ(sheet->colorStyle()["title"].mix, AttributeMode::merge);
    CHECK_EQ(sheet->colorStyle()["frame"].bg, RgbRed);
    CHECK_EQ(sheet->colorStyle()["transparent"].fg, RgbTransparent);
    CHECK_EQ(style["title"].fg, RgbYellow);
  }

  SUBCASE("Colors and attributes round-trip") {
    CHECK_EQ(rgbToString(RgbNone), "none");
    CHECK_EQ(rgbToString(RgbTransparent), "transparent");
    CHECK_EQ(rgbToString(RgbGray9), "#e5e5e5");
    CHECK_EQ(rgbToString(Rgb{1.0f, 0.0f, 0.5f}), "#ff007f");
    CHECK_EQ(rgbFromString("#ff007f"), (Rgb{1.0f, 0.0f, 127.0f / 255.0f}));
    CHECK_EQ(rgbFromString("#FF007F"), (Rgb{1.0f, 0.0f, 127.0f / 255.0f}));
    CHECK_EQ(rgbFromString("none"), RgbNone);
    CHECK_EQ(rgbFromString("transparent"), RgbTransparent);
    CHECK_THROWS_AS(rgbFromString("#xyzxyz"), std::invalid_argument);
    CHECK_THROWS_AS(rgbFromString("red"), std::invalid_argument);
    CHECK_THROWS_AS(rgbFromString("#fff"), std::invalid_argument);

    const CharAttributes attributes{
      Rgb{0.1f, 0.2f, 0.3f},
      Rgb{0.4f, 0.5f, 0.6f},
      static_cast<Attributes>(bold | underline | reverse),
      AttributeMode::mix
    };
    const auto data{colorDataFromAttributes(attributes)};
    CHECK_EQ(data.attr, (std::vector<std::string>{"bold", "underline", "reverse"}));
    CHECK_EQ(data.mix, "mix");
    const auto restored{attributesFromColorData(data)};
    CHECK_EQ(rgbToString(restored.fg), rgbToString(attributes.fg));
    CHECK_EQ(rgbToString(restored.bg), rgbToString(attributes.bg));
    CHECK_EQ(restored.attr, attributes.attr);
    CHECK_EQ(restored.mix, AttributeMode::mix);

    const auto blinking{colorDataFromAttributes(CharAttributes{RgbNone, RgbNone, blink, AttributeMode::replace})};
    CHECK_EQ(blinking.attr, std::vector<std::string>{"blink"});
    CHECK_EQ(blinking.mix, "replace");
    const auto ignored{attributesFromColorData(ColorData{"none", "none", {}, "ignore"})};
    CHECK_EQ(ignored.attr, Attributes{});
    CHECK_EQ(ignored.mix, AttributeMode::ignore);
    CHECK_THROWS_AS(rgbToString(Rgb{2.0f, 0.0f, 0.0f}), std::invalid_argument);
  }

  SUBCASE("Sparse JSON uses defaults and rejects unknown fields") {
    const auto sparse{styleSheetFromJson(R"({"colors":{"custom":{"fg":"#112233"}}})")};
    REQUIRE(sparse.has_value());
    CHECK_EQ(sparse->uiStyle().labelSuffix, defaultUiStyle().labelSuffix);
    CHECK_EQ(
      sparse->colorStyle()["custom"].fg,
      Rgb{static_cast<f4>(17) / 255.0f, static_cast<f4>(34) / 255.0f, static_cast<f4>(51) / 255.0f}
    );
    CHECK_EQ(sparse->colorStyle()["custom.active"].fg, sparse->colorStyle()["custom"].fg);
    CHECK_EQ(sparse->colorStyle()["title"].fg, defaultColorStyle()["title"].fg);

    const auto custom{
      styleSheetFromJson(
        R"({"ui":{"labelSuffix":":","itemSelectionStyle":"caret","tree":{"branch":"+-"}},)"
        R"("colors":{"table.header":{"fg":"#ff0000","attr":["bold"]}}})"
      )
    };
    REQUIRE(custom.has_value());
    CHECK_EQ(custom->uiStyle().labelSuffix, ":");
    CHECK_EQ(custom->uiStyle().itemSelectionStyle, jwezel::ui::ItemSelectionStyle::caret);
    CHECK_EQ(custom->uiStyle().tree.branch, "+-");
    CHECK_EQ(custom->uiStyle().tree.last, defaultUiStyle().tree.last);
    CHECK_EQ(custom->colorStyle()[jwezel::ui::tableHeaderRole].fg, RgbRed);
    CHECK_EQ(custom->colorStyle()[jwezel::ui::tableHeaderRole].attr, bold);

    CHECK_FALSE(styleSheetFromJson("{").has_value());
    CHECK_FALSE(loadStyleSheet("/nonexistent/term-style-sheet.json").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"unknown":1})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"colors":{"custom":{"fg":"#zzzzzz"}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"colors":{"custom":{"attr":["nope"]}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"colors":{"custom":{"mix":"nope"}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"itemSelectionStyle":"nope"}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"itemSelectionStyle":"1"}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"decoration":{"kind":"box"}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"decoration":{"kind":"none","box":{}}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"decoration":{"kind":"box","box":{"active":{"strength":3}}}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"decoration":{"kind":"box","box":{"titlePadding":-1}}}})").has_value());
    CHECK_FALSE(styleSheetFromJson(R"({"ui":{"decoration":{"kind":"box","box":{"titlePadding":32768}}}})").has_value());
    const auto maxPadding{
      styleSheetFromJson(R"({"ui":{"decoration":{"kind":"box","box":{"titlePadding":32767}}}})")
    };
    REQUIRE(maxPadding.has_value());
    CHECK_EQ(maxPadding->data().ui.decoration.box->titlePadding, 32767);
  }

  SUBCASE("Decoration data builds the corresponding built-in decoration") {
    StyleData data{defaultStyleData()};
    data.ui.decoration = DecorationData{
      DecorationKind::box,
      BoxDecorationData{
        BorderStyleData{2, 0, false},
        BorderStyleData{1, 2, false},
        Alignment::center,
        2
      }
    };
    const StyleSheet sheet{data};
    const auto *box{dynamic_cast<const BoxDecoration *>(sheet.uiStyle().decoration)};
    REQUIRE(box != nullptr);
    CHECK_EQ(box->border(DecorationState::active).strength, 2);
    CHECK_EQ(box->border(DecorationState::inactive).dash, 2);
    CHECK_EQ(box->titleAlignment(), Alignment::center);
    CHECK_EQ(box->titlePadding(), 2);
    const auto serialized{uiStyleToData(sheet.uiStyle())};
    REQUIRE(serialized.decoration.box.has_value());
    CHECK_EQ(serialized.decoration.kind, DecorationKind::box);
    CHECK_EQ(serialized.decoration.box->titleAlignment, Alignment::center);

    StyleData titleData{defaultStyleData()};
    titleData.ui.decoration.kind = DecorationKind::titleLine;
    const StyleSheet titleSheet{titleData};
    CHECK(dynamic_cast<const TitleLineDecoration *>(titleSheet.uiStyle().decoration) != nullptr);

    StyleData noneData{defaultStyleData()};
    noneData.ui.decoration.kind = DecorationKind::none;
    const StyleSheet noneSheet{noneData};
    CHECK(dynamic_cast<const NoDecoration *>(noneSheet.uiStyle().decoration) != nullptr);
    const NoDecoration wrongDecoration;
    CHECK_THROWS_AS((void)uiStyleFromData(data.ui, &wrongDecoration), std::invalid_argument);
  }

  SUBCASE("Style sheet views survive moves") {
    StyleSheet sheet;
    const auto *ui{&sheet.uiStyle()};
    const auto *colors{&sheet.colorStyle()};
    StyleSheet moved{std::move(sheet)};
    CHECK(&moved.uiStyle() == ui);
    CHECK(&moved.colorStyle() == colors);
    CHECK_EQ(moved.uiStyle().labelSuffix, defaultUiStyle().labelSuffix);
  }

  SUBCASE("Style sheet files round-trip") {
    const auto path{
      std::filesystem::temp_directory_path() / ("term-style-serialization-test-" + std::to_string(::getpid()) + ".json")
    };
    const StyleSheet sheet;
    REQUIRE(saveStyleSheet(path.string(), sheet).has_value());
    const auto loaded{loadStyleSheet(path.string())};
    std::error_code ignored;
    std::filesystem::remove(path, ignored);
    REQUIRE(loaded.has_value());
    CHECK_EQ(loaded->uiStyle().tree.last, defaultUiStyle().tree.last);
  }
}
