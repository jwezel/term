#include "style_json.hh"

#include <fstream>
#include <iterator>
#include <stdexcept>
#include <string>
#include <utility>

namespace jwezel::ui {

auto styleSheetFromJson(std::string_view json) -> rfl::Result<StyleSheet> {
  const auto parsed{
    rfl::json::read<StyleData, rfl::DefaultIfMissing, rfl::NoExtraFields, rfl::EnumNamesOnly>(json)
  };
  if (not parsed.has_value()) {
    return rfl::error(parsed.error().what());
  }
  try {
    return StyleSheet{std::move(*parsed)};
  } catch (const std::exception &error) {
    return rfl::error(error.what());
  }
}

auto styleSheetToJson(const StyleSheet &sheet, bool pretty) -> std::string {
  if (pretty) {
    return rfl::json::write(sheet.data(), rfl::json::pretty);
  }
  return rfl::json::write(sheet.data());
}

auto loadStyleSheet(const std::string &path) -> rfl::Result<StyleSheet> {
  std::ifstream input{path};
  if (not input) {
    return rfl::error("could not open style sheet file '" + path + "'");
  }
  const std::string json{std::istreambuf_iterator<char>{input}, std::istreambuf_iterator<char>{}};
  if (not input.good() and not input.eof()) {
    return rfl::error("could not read style sheet file '" + path + "'");
  }
  return styleSheetFromJson(json);
}

auto saveStyleSheet(const std::string &path, const StyleSheet &sheet, bool pretty) -> rfl::Result<rfl::Nothing> {
  std::ofstream output{path};
  if (not output) {
    return rfl::error("could not open style sheet file '" + path + "' for writing");
  }
  try {
    output << styleSheetToJson(sheet, pretty);
  } catch (const std::exception &error) {
    return rfl::error(error.what());
  }
  if (not output) {
    return rfl::error("could not write style sheet file '" + path + "'");
  }
  return rfl::Nothing{};
}

} // namespace jwezel::ui
