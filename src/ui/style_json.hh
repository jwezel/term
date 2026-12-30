#pragma once

#include "style_sheet.hh"

#include <rfl.hpp>
#include <rfl/json.hpp>

#include <string>
#include <string_view>

namespace jwezel::ui {

/// Processors used when reading JSON style sheets: missing fields use defaults, unknown fields are rejected, and
/// enums must use their declared names.
using StyleJsonProcessors = rfl::Processors<rfl::DefaultIfMissing, rfl::NoExtraFields, rfl::EnumNamesOnly>;

/// Parse a JSON style sheet
///
/// Missing fields use their defaults, unknown fields are rejected, and enums must use their declared names.
///
/// @param[in]  json  The JSON style sheet
/// @return     The loaded style sheet, or an error
auto styleSheetFromJson(std::string_view json) -> rfl::Result<StyleSheet>;

/// Serialize a style sheet to JSON
///
/// @param[in]  sheet   The style sheet
/// @param[in]  pretty  Pretty-print the JSON
/// @return     The JSON representation
/// @throws     std::invalid_argument if the style contains a custom decoration or an invalid color channel
auto styleSheetToJson(const StyleSheet &sheet, bool pretty = false) -> std::string;

/// Load a style sheet from a JSON file
///
/// @param[in]  path  The file path
/// @return     The loaded style sheet, or an error
auto loadStyleSheet(const std::string &path) -> rfl::Result<StyleSheet>;

/// Save a style sheet to a JSON file
///
/// @param[in]  path    The file path
/// @param[in]  sheet   The style sheet
/// @param[in]  pretty  Pretty-print the JSON
/// @return     Nothing, or an error
auto saveStyleSheet(const std::string &path, const StyleSheet &sheet, bool pretty = false) -> rfl::Result<rfl::Nothing>;

} // namespace jwezel::ui
