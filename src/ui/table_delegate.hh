#pragma once

#include "table_source.hh"
#include "viewport.hh"
#include "widget.hh"

#include <term/geometry.hh>
#include <term/surface.hh>
#include <term/text.hh>

#include <deque>
#include <string_view>
#include <vector>

namespace jwezel::ui {

struct SurfaceHost;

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

  /// Set all column widths
  void columns(const std::vector<Dim> &widths);

  /// Get the gap between adjacent columns
  [[nodiscard]] auto columnSpacing() const -> Dim {return columnSpacing_;}

  /// Set the gap between adjacent columns
  void columnSpacing(Dim spacing);

  /// Position the delegate view port at the upper-left corner of a row
  ///
  /// @param[in]  rowArea  The row area in the owning host's content coordinates
  void place(const Rectangle &rowArea);

  /// Paint a header row into the delegate surface
  ///
  /// @param[in]  headers  The header cells
  /// @param[in]  widths   Column widths; empty uses the configured widths
  /// @param[in]  height   Row height in lines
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
  virtual void drawHeader(const TableRow &headers, const std::vector<Dim> &widths, Dim height);

  /// Paint a body row; derived delegates override to update custom column elements
  virtual void drawRow(const TableRow &row, const std::vector<Dim> &widths, Dim height);

  /// Draw text cells into the default TextElement columns
  void drawCells(const TableRow &cells, const std::vector<Dim> &widths, Dim height);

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

  void layoutColumns();
};

} // namespace jwezel::ui
