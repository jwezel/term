@page adr_style_serialization Style sheets serialize with reflect-cpp while constexpr styles stay intact

**Status:** accepted.

## Context

`UiStyle` is a constexpr value of glyphs, enums, and a weak decoration pointer; `ColorStyle` is a constexpr view over
`frozen::unordered_map<frozen::string, CharAttributes, N>`. Both are cheap non-owning views intended for compile-time
style tables. Applications also need to load style sheets from JSON and save style data back to JSON using
reflect-cpp, without giving up constexpr `UiStyle` / `ColorStyle` definitions.

`frozen::string` is non-owning and `frozen::unordered_map` has a compile-time fixed size `N`. Deserializing JSON
directly into those types would create dangling keys or require knowing the role count at compile time. The style
data therefore needs an owning runtime representation at the serialization boundary.

## Decision

Keep the existing constexpr API unchanged:

- `UiStyle` remains an aggregate of `std::string_view` glyphs, arrays, enums, and `const Decoration *`.
- `ColorRoles<N>` remains `frozen::unordered_map<frozen::string, CharAttributes, N>`.
- `ColorStyle` keeps its constexpr frozen-table view and gains a constexpr view over `ColorRoleMap`
  (`std::map<std::string, CharAttributes, std::less<>>`) for loaded styles.

Add owned serializable data in `src/ui/style_data.hh`:

- `UiStyleData` mirrors `UiStyle` with `std::string` fields, `BracketsData` / glyph data structs, arrays of states, and
  a `DecorationData` descriptor (`defaultStyle`, `box` with `BorderStyleData`s / alignment / padding, `titleLine`, or
  `none`).
- `ColorData` stores `fg` and `bg` as `none`, `transparent`, or `#rrggbb`, `attr` as an array of `bold`, `underline`,
  `reverse`, `blink`, and `mix` as `default`, `merge`, `mix`, `replace`, or `ignore`.
- `StyleData` combines `ui` with `std::map<std::string, ColorData> colors`.
- Free conversion functions translate between library types and data:
  `styleData(UiStyle, ColorRoles<N>)`, `colorRolesData`, `colorRoleMapData`,
  `uiStyleToData`/`uiStyleFromData`, `rgbToString`/`rgbFromString`,
  `colorDataFromAttributes`/`attributesFromColorData`, and `defaultStyleData`.
- Frozen tables convert to owned serializable maps for writing; JSON never deserializes directly into frozen types.

Add `src/ui/style_sheet.hh/.cc` and `src/ui/style_json.hh/.cc`:

- `StyleSheet` owns `StyleData`, an owned `ColorRoleMap`, an optional built-in decoration selected by
  `DecorationData`, and cached `UiStyle` / `ColorStyle` views. A pimpl keeps view addresses stable across moves;
  copy is deleted. Supplied colors overlay the default color roles, while supplied `ui` fields are used as given.
- `styleSheetFromJson` / `styleSheetToJson` use reflect-cpp with
  `rfl::Processors<rfl::DefaultIfMissing, rfl::NoExtraFields, rfl::EnumNamesOnly>`, so sparse sheets default missing
  fields, unknown fields fail, and enums must use declared names. `loadStyleSheet` / `saveStyleSheet` wrap file I/O.
- Validation reports invalid colors, attribute names, mix modes, roles, border ranges, and decoration configurations
  as `rfl::Result` errors.
- `StyleData` is directly reflect-cpp serializable with `rfl::json::write` / `rfl::json::read` as well.

Colors serialize as lowercase `#rrggbb` using the terminal's 8-bit truncation (`HighColor * channel`); constexpr
styles keep their exact float channels, while loaded styles have terminal-equivalent 8-bit values. Custom
`Decoration` subclasses cannot be reconstructed from data and are reported as serialization errors; built-in
`BoxDecoration`, `TitleLineDecoration`, and `NoDecoration` round-trip through `DecorationData`.
`BoxDecoration` exposes `border(state)` and `titleAlignment()` accessors for this conversion.

## Consequences

- Constexpr `UiStyle` and `ColorStyle` values remain literal values and continue to work as before; existing style
  tables and aggregate initialization do not change.
- JSON style sheets are owned values; `UiStyle` and `ColorStyle` views obtained from a `StyleSheet` remain valid while
  it lives (and across moves) and must not outlive it.
- reflect-cpp is a Meson dependency. `subprojects/reflect-cpp-0.27.1.wrap` pins `v0.27.1`; the CMake subproject
  fallback is built with position-independent code because `libterm` is a shared library. reflect-cpp includes stay
  behind `style_json.hh`; ordinary widget users do not include its headers.
- Color serialization quantizes to 8-bit hex. Round-trip tests compare serialized hex values for default styles,
  while exact attributes/mix modes and enum/glyph fields compare directly.
- JSON rejects typos and unknown enum values by design; adding a field to the DTO is required before a style sheet can
  use it.
- The direct frozen adaptation limit is documented: write constexpr color tables through `styleData`, and load them
  into the owned runtime color map.
