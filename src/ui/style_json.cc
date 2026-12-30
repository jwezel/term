#include "style_json.hh"

#include <array>
#include <fstream>
#include <stdexcept>
#include <string>
#include <utility>

namespace jwezel::ui {

auto styleSheetFromJson(std::string_view json) -> rfl::Result<StyleSheet> {
  auto parsed{rfl::json::read<StyleData, StyleJsonProcessors>(json)};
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
  std::string json;
  std::array<char, 4096> buffer;
  while (input) {
    input.read(buffer.data(), static_cast<std::streamsize>(buffer.size()));
    json.append(buffer.data(), static_cast<std::size_t>(input.gcount()));
  }
  if (input.bad() or not input.eof()) {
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
    output.flush();
  } catch (const std::exception &error) {
    return rfl::error(error.what());
  }
  if (not output) {
    return rfl::error("could not write style sheet file '" + path + "'");
  }
  return rfl::Nothing{};
}

} // namespace jwezel::ui
