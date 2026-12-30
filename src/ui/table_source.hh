#pragma once

#include "list_source.hh"

#include <concepts>
#include <format>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <tuple>
#include <type_traits>
#include <utility>
#include <vector>

namespace jwezel::ui {

/// A table cell value
///
/// A cell is either text or a boolean. The row format decides how a boolean cell is rendered; the default row
/// format uses a `Checkbox` widget.
struct TableCell {
  TableCell() = default;

  /// Create a text cell
  TableCell(Text text): text_{std::move(text)} {}

  /// Create a boolean cell
  TableCell(bool value): boolean_{value} {}

  /// Whether this is a boolean cell
  [[nodiscard]] auto isBool() const -> bool {return boolean_.has_value();}

  /// The boolean value of a boolean cell
  [[nodiscard]] auto boolean() const -> bool {return boolean_.value_or(false);}

  /// Get the text representation of the cell
  [[nodiscard]] auto text() const -> Text {
    return boolean_? Text{std::format("{}", *boolean_)}: text_;
  }

  auto operator==(const TableCell &) const -> bool = default;

  private:
  Text text_;
  std::optional<bool> boolean_;
};

/// A row of table cells
using TableRow = std::vector<TableCell>;

/// Default index type of a table source
using TableIndex = ListIndex;

/// Whether a type is a table cell value
template<class T>
concept TableCellLike =
  std::convertible_to<T, TableCell> or
  std::convertible_to<T, Text> or std::formattable<std::remove_cvref_t<T>, char>;

/// Convert a table cell value to a table cell
///
/// Booleans become boolean cells; values convertible to `Text` are used directly and other `std::formattable`
/// values are formatted with `{}`.
template<TableCellLike T>
auto tableCellValue(const T &value) -> TableCell {
  if constexpr (std::same_as<std::remove_cvref_t<T>, TableCell>) {
    return value;
  } else if constexpr (std::same_as<std::remove_cvref_t<T>, bool>) {
    return TableCell{value};
  } else if constexpr (std::convertible_to<T, Text>) {
    return TableCell{Text{value}};
  } else {
    return TableCell{Text{std::format("{}", value)}};
  }
}

/// Whether a type is a row of table cells
template<class R>
concept IndexedTableRowLike =
  requires(const R &row, std::size_t index) {
    { row.size() } -> std::convertible_to<std::size_t>;
    { row[index] } -> TableCellLike;
  };

/// Whether a type is a tuple-like table row
template<class R>
concept TupleTableRowLike =
  requires { std::tuple_size<std::remove_cvref_t<R>>::value; };

/// Whether a type is a row of table cells
template<class R>
concept TableRowLike = IndexedTableRowLike<R> or TupleTableRowLike<R>;

/// Whether a type is a table source
template<class S>
concept TableSourceLike =
  std::signed_integral<SourceIndex<S>> and
  requires(const S &source, SourceIndex<S> index) {
    { source.row(index) } -> TableRowLike;
  };

/// Copy a row-like object into a table row
template<TableRowLike R>
auto toTableRow(R &&row) -> TableRow {
  if constexpr (std::same_as<std::remove_cvref_t<R>, TableRow>) {
    return std::forward<R>(row);
  } else if constexpr (IndexedTableRowLike<R>) {
    TableRow result;
    result.reserve(static_cast<std::size_t>(row.size()));
    for (std::size_t index = 0; index < static_cast<std::size_t>(row.size()); ++index) {
      result.push_back(tableCellValue(row[index]));
    }
    return result;
  } else {
    TableRow result;
    std::apply(
      [&result](const auto &...cells) {
        (result.push_back(tableCellValue(cells)), ...);
      },
      row
    );
    return result;
  }
}

/// Get a cell from a row, returning an empty text cell for a missing cell
[[nodiscard]] inline auto tableRowCell(const TableRow &row, Dim column) -> TableCell {
  if (column < 0 or static_cast<std::size_t>(column) >= row.size()) {
    return {};
  }
  return row[static_cast<std::size_t>(column)];
}

/// Get the text of a cell from a row, returning an empty text for a missing cell
[[nodiscard]] inline auto tableCell(const TableRow &row, Dim column) -> Text {
  return tableRowCell(row, column).text();
}

/// A table source as a value: the two functions a table needs, owned by the widget
///
/// This is the layer `Table` stores. It can be constructed from a duck-typed source, a `TableSourceInterface`, a
/// vector of rows, or two functions. Constructors that take a reference keep a weak reference; the source must
/// outlive the table. A vector lvalue is a non-owning view; a vector rvalue is owned. Use `owned()` to copy an lvalue
/// vector into an owned source.
///
/// @tparam     Index  The index type
template<std::signed_integral Index = TableIndex>
class TableSource {
  public:
  /// Function that reports the number of rows.
  using SizeFunction = std::function<Index()>;

  /// Function that returns one row.
  using RowFunction = std::function<TableRow(Index)>;

  TableSource() = default;

  /// Create TableSource from size and row functions
  ///
  /// The row function may return any table row-like value; it is converted to a `TableRow`.
  ///
  /// @param[in]  size  The function that reports the number of rows
  /// @param[in]  row   The function that returns one row
  template<class Size, class Row>
    requires std::signed_integral<std::invoke_result_t<Size>> and
             std::same_as<std::invoke_result_t<Size>, Index> and
             requires(Row row, Index index) {
               { row(index) } -> TableRowLike;
             }
  TableSource(Size size, Row row):
  size_{[size = std::move(size)] { return size(); }},
  row_{[row = std::move(row)](Index index) { return toTableRow(row(index)); }}
  {}

  /// Create a non-owning source view of a vector of rows
  ///
  /// The vector must outlive the table.
  ///
  /// @param[in]  rows  The rows
  explicit TableSource(const std::vector<TableRow> &rows):
  TableSource{source_detail::vectorViewFunctions<TableRow, Index>(rows)}
  {}

  /// Create a source that owns a vector of rows
  ///
  /// @param[in]  rows  The rows
  explicit TableSource(std::vector<TableRow> &&rows):
  TableSource{source_detail::ownedVectorFunctions<TableRow, Index>(std::move(rows))}
  {}

  /// Create a source that owns a copy of a vector of rows
  ///
  /// @param[in]  rows  The rows
  [[nodiscard]] static auto owned(std::vector<TableRow> rows) -> TableSource {
    return TableSource{std::move(rows)};
  }

  /// Adapt a duck-typed source
  ///
  /// The source must outlive the table. Its `size()` return type must match the index type.
  ///
  /// @param[in]  source  The source
  template<class S>
    requires TableSourceLike<S> and std::same_as<SourceIndex<S>, Index>
  explicit TableSource(const S &source):
  size_{[&source] { return source.size(); }},
  row_{[&source](Index index) { return toTableRow(source.row(index)); }}
  {}

  /// Get the number of rows
  [[nodiscard]] auto size() const -> Index {
    return size_? size_(): Index{0};
  }

  /// Get a row
  ///
  /// The index must be in `[0, size())`; the source defines what happens otherwise.
  [[nodiscard]] auto row(Index index) const -> TableRow {
    return row_? row_(index): TableRow{};
  }

  /// Get a row; the same as `row`
  [[nodiscard]] auto operator[](Index index) const -> TableRow {
    return row(index);
  }

  private:
  /// Create a source from a function pair
  ///
  /// @param[in]  functions  The size and row functions
  explicit TableSource(std::pair<SizeFunction, RowFunction> functions):
  size_{std::move(functions.first)},
  row_{std::move(functions.second)}
  {}

  SizeFunction size_;
  RowFunction row_;
};

/// A table source that is an object with virtual functions, for run-time polymorphism
///
/// Construct `TableSource` from it by reference; the source must outlive the table.
///
/// @tparam     Index  The index type
template<std::signed_integral Index = TableIndex>
struct TableSourceInterface {
  virtual ~TableSourceInterface() = default;

  [[nodiscard]] virtual auto size() const -> Index = 0;

  [[nodiscard]] virtual auto row(Index index) const -> TableRow = 0;
};

/// Deduce the source index type of a duck-typed table source
template<class S>
  requires TableSourceLike<S>
TableSource(const S &) -> TableSource<SourceIndex<S>>;

/// Deduce the default index type for a non-owning vector view
TableSource(const std::vector<TableRow> &) -> TableSource<TableIndex>;

/// Deduce the default index type for an owning vector source
TableSource(std::vector<TableRow> &&) -> TableSource<TableIndex>;

/// Deduce the index type of a size and row function pair
template<class Size, class Row>
  requires std::signed_integral<std::invoke_result_t<Size>> and
           requires(Row row, std::invoke_result_t<Size> index) {
             { row(index) } -> TableRowLike;
           }
TableSource(Size, Row) -> TableSource<std::invoke_result_t<Size>>;

} // namespace jwezel::ui
