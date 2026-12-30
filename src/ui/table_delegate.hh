#pragma once

#include "checkbox.hh"
#include "table_source.hh"
#include "viewport.hh"
#include "widget.hh"

#include <term/geometry.hh>
#include <term/surface.hh>
#include <term/text.hh>

#include <algorithm>
#include <deque>
#include <map>
#include <optional>
#include <string_view>
#include <vector>

namespace jwezel::ui {

struct SurfaceHost;

/// Per-column row format widgets, keyed by column number; raw pointers are non-owning weak references
using TableRowFormat = std::map<Dim, Widget *>;

/// Get the number of columns required by a row format
[[nodiscard]] inline auto tableRowFormatColumns(const TableRowFormat &format) -> Dim {
  return format.empty()? Dim{0}: std::max<Dim>(0, toDim(format.rbegin()->first + 1));
}

/// Row painter delegate with its own view port and content surface
///
/// A delegate owns a row view port and a private staging surface. The view port's content surface is the delegate
/// surface where the columns are attached as `jwezel::Surface::Element`s. Table positions the delegate view port at
/// the upper-left corner of the row to paint; the same view port, surface, and column elements render the header and
/// body rows. Default columns are one-line `jwezel::TextElement`s positioned by the column widths; derived delegates
/// may supply widget/box columns hosted on `viewPort()` because it is a `SurfaceHost`.
struct TableDelegate {
  /// Create a table delegate with its own staging surface and row view port
  ///
  /// @param[in]  host         The host Surface and root context
  /// @param[in]  columnCount  The initial number of default columns
  /// @param[in]  widths       Optional initial column widths
  /// @param[in]  background   The background
  TableDelegate(
    SurfaceHost &host,
    Dim columnCount,
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  );

  /// Create a table delegate with a per-column row format
  ///
  /// @param[in]  host         The host Surface and root context
  /// @param[in]  columnCount  The initial number of columns
  /// @param[in]  format       Per-column format widgets, keyed by column number; the widgets must be hosted by
  ///                          `viewPort()` and outlive the delegate
  /// @param[in]  widths       Optional initial column widths
  /// @param[in]  background   The background
  TableDelegate(
    SurfaceHost &host,
    Dim columnCount,
    const TableRowFormat &format,
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  );

  /// Create a table delegate from just a row format map
  ///
  /// Column count is derived from the highest column key.
  ///
  /// @param[in]  host         The host Surface and root context
  /// @param[in]  format       Per-column format widgets, keyed by column number
  /// @param[in]  background   The background
  TableDelegate(
    SurfaceHost &host,
    const TableRowFormat &format,
    const Char &background = InheritBackground
  );

  TableDelegate(const TableDelegate &) = delete;

  TableDelegate(TableDelegate &&) = delete;

  auto operator=(const TableDelegate &) -> TableDelegate & = delete;

  auto operator=(TableDelegate &&) -> TableDelegate & = delete;

  virtual ~TableDelegate();

  /// Get the delegate view port, positioned at the upper-left corner of the current row
  [[nodiscard]] auto viewPort() -> ViewPort & {return viewport_;}

  /// Get the delegate view port (const)
  [[nodiscard]] auto viewPort() const -> const ViewPort & {return viewport_;}

  /// Get the delegate content surface
  [[nodiscard]] auto surface() -> jwezel::Surface & {return viewport_.content();}

  /// Get the column elements, weak references attached to the delegate surface
  [[nodiscard]] auto columns() const -> const std::vector<jwezel::Surface::Element *> & {return columns_;}

  /// Get the number of columns
  [[nodiscard]] auto columnCount() const -> Dim {return static_cast<Dim>(columns_.size());}

  /// Resize the default column elements
  ///
  /// Grows or shrinks the default `TextElement` columns and updates the viewport geometry. Derived delegates that
  /// supply their own columns should not rely on this replacing them.
  void resizeColumns(Dim count);

  /// Get the width of a column
  [[nodiscard]] auto columnWidth(Dim column) const -> Dim;

  /// Whether a column paints the cell's text
  ///
  /// Default text columns and `Label`/`TextInput` format widgets render the cell text; a format widget that replaces
  /// text rendering (for example a `Checkbox`) does not. Derived delegates can override this.
  ///
  /// @param[in]  column  The column number
  [[nodiscard]] virtual auto rendersCellText(Dim column) const -> bool;

  /// Set all column widths
  void columns(const std::vector<Dim> &widths);

  /// Get the gap between adjacent columns
  [[nodiscard]] auto columnSpacing() const -> Dim {return columnSpacing_;}

  /// Set the gap between adjacent columns
  void columnSpacing(Dim spacing);

  /// Set the per-column row format widgets
  ///
  /// Widgets are non-owning weak references and must be hosted by `viewPort()`. Columns without a widget use a
  /// `Checkbox` widget for boolean cells and a `TextElement` otherwise.
  void rowFormat(const TableRowFormat &format);

  /// Get the per-column row format widgets
  [[nodiscard]] auto rowFormat() const -> const TableRowFormat & {return format_;}

  /// Get the dimensions needed to display a cell in a column
  ///
  /// Boolean cells in a column without a format widget use a `Checkbox`; a format widget's preferred size is
  /// included. The table uses this for column widths and row height.
  ///
  /// @param[in]  column  The column number
  /// @param[in]  cell    The cell
  [[nodiscard]] auto cellSize(Dim column, const TableCell &cell) -> Vector;

  /// Position the delegate view port at the upper-left corner of a row
  ///
  /// @param[in]  rowArea  The row area in the owning host's content coordinates
  void place(const Rectangle &rowArea);

  /// Paint a header row into the delegate surface
  ///
  /// Header cells are column labels and are painted as text; row-format widgets apply only to body rows.
  ///
  /// @param[in]  headers  The header cells
  /// @param[in]  widths   Optional column widths; the delegate's widths are used when empty
  /// @param[in]  height   The row height
  void paintHeader(const TableRow &headers, const std::vector<Dim> &widths = {}, Dim height = 1);

  /// Paint a body row into the delegate surface
  ///
  /// @param[in]  row     The row cells
  /// @param[in]  widths  Column widths; empty uses the configured widths
  /// @param[in]  height  Row height in lines
  void paintRow(const TableRow &row, const std::vector<Dim> &widths = {}, Dim height = 1);

  /// Get the rendered text of the current delegate row
  [[nodiscard]] auto text() const -> Text;

  protected:
  /// Paint a header row; derived delegates override to update custom column elements
  ///
  /// The default paints header cells as text without applying row-format widgets.
  ///
  /// @param[in]  headers  The header cells
  /// @param[in]  widths   The column widths
  /// @param[in]  height   The row height
  virtual void drawHeader(const TableRow &headers, const std::vector<Dim> &widths, Dim height);

  /// Paint a body row; derived delegates override to update custom column elements
  virtual void drawRow(const TableRow &row, const std::vector<Dim> &widths, Dim height);

  /// Draw cells into the default TextElement columns or format widget columns
  ///
  /// @param[in]  cells      The cells to draw
  /// @param[in]  widths     Optional column widths; the delegate's widths are used when empty
  /// @param[in]  height     The row height
  /// @param[in]  formatted  Whether row-format widgets apply; headers pass false
  void drawCells(const TableRow &cells, const std::vector<Dim> &widths, Dim height, bool formatted = true);

  /// Get the staging view port host for derived delegates constructing column widgets
  [[nodiscard]] auto rowHost() -> SurfaceHost & {return viewport_;}

  private:
  struct StagingDevice: jwezel::Device {
    void update(const jwezel::Updates &) override {}
  };

  struct StagingBackdrop: jwezel::Surface::Element {
    explicit StagingBackdrop(jwezel::Surface *surface): Element{surface} {surface->addElement(this);}
    [[nodiscard]] auto area() const -> Rectangle override {return Rectangle{Vector{0, 0}, VectorMax};}
    [[nodiscard]] auto text(const Rectangle &) const -> Text override {return Text{};}
    void move(const Rectangle &) override {}
  };

  Char background_;
  StagingDevice stagingDevice_;
  jwezel::Surface stagingSurface_{&stagingDevice_};
  StagingBackdrop stagingBackdrop_{&stagingSurface_};
  ViewPort viewport_;
  std::vector<Dim> widths_;
  Dim columnSpacing_{1};
  std::deque<jwezel::TextElement> defaultColumns_;
  std::vector<jwezel::Surface::Element *> columns_;

  Checkbox &defaultCheckbox(Dim column);
  void hideWidget(Widget &widget);
  void bindWidget(Widget &widget, const TableCell &cell);
  void layoutColumns();

  TableRowFormat format_;
  std::map<Dim, std::optional<Checkbox>> defaultCheckboxes_;
};

} // namespace jwezel::ui
