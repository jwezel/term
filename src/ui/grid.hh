#pragma once

#include "container.hh"

#include <vector>

#include <term/geometry.hh>

namespace jwezel::ui {

struct SurfaceHost;

/// Child placement order for a `Grid`
enum class GridOrder: u1 {
  rowMajor,   ///< Fill left to right across each row; the final row may be incomplete
  columnMajor ///< Fill top to bottom down each column; the final column may be incomplete or empty
};

///
/// Layout policy for a `Grid`
///
/// The layout is supplied to the grid constructor and fixed for its lifetime. A grid has a fixed number of columns;
/// children fill it in insertion order according to `order`, and the final row (row-major) or column (column-major)
/// may be incomplete. The row count is always `ceil(childCount / columns)`. Columns and rows share the available area
/// by their weights; missing weights default to 1. Spacing reserves empty cells between adjacent tracks, and padding
/// insets the whole grid.
struct GridLayout {
  Dim columns{1}; ///< Number of columns; must be at least 1
  std::vector<double> columnWeights{}; ///< Relative width share per column; missing entries default to 1
  std::vector<double> rowWeights{}; ///< Relative height share per row; missing entries default to 1
  int columnSpacing{0}; ///< Empty columns between adjacent columns
  int rowSpacing{0}; ///< Empty rows between adjacent rows
  int padding{0}; ///< Inset on all sides between the grid bounds and its content area
  GridOrder order{GridOrder::rowMajor}; ///< Fill rows left-to-right or columns top-to-bottom
};

///
/// Optional layout container that arranges children in a grid
///
/// A Grid never hosts widgets or provides a Surface/root context: widgets are constructed with their SurfaceHost and
/// added with `add()`. Children are placed in insertion order according to `GridLayout::order`: row-major fills rows
/// left to right and leaves the last row incomplete; column-major fills columns top to bottom and leaves the last
/// column incomplete or, when the row count leaves no child for it, empty. Columns share the content width and rows
/// share the content height according to their weights.
/// Cells fill the full column width and row height. All widgets and nested layouts added to a root-level grid must be
/// attached to the same SurfaceHost; a grid assigns areas in that host's coordinate space and does not translate
/// between hosts.
struct Grid: Container {
  /// Create a root-level optional layout helper; it subscribes to the host's geometry while it has no layout parent
  /// and never becomes a widget host.
  /// @param host Surface host whose content area and geometry drive this grid; it must outlive this grid.
  /// @param area The grid area relative to the host content, or `RectangleDefault` to fill the host content.
  /// @param layout Grid columns, weights, spacing, and padding.
  Grid(SurfaceHost &host, const Rectangle &area, const GridLayout &layout = {});

  /// Create a nested grid managed by another layout container.
  /// @param parent Parent layout container; it must outlive this grid.
  /// @param area The grid area, usually `RectangleDefault` for parent-managed sizing.
  /// @param layout Grid columns, weights, spacing, and padding.
  Grid(Container &parent, const Rectangle &area, const GridLayout &layout = {});

  Grid(const Grid &) = delete;

  Grid(Grid &&) = delete;

  auto operator=(const Grid &) -> Grid & = delete;

  auto operator=(Grid &&) -> Grid & = delete;

  ~Grid() override;

  /// Add a child in the next cell in insertion order and lay out the grid again
  ///
  /// @param      child  The child; it must be destroyed before the grid
  ///
  /// @return     This grid
  auto add(ui::Element &child) -> Container & override;

  /// Remove a child and lay out the remaining children again
  void remove(ui::Element &child) override;

  /// Move the grid to a new area and lay out all children again
  /// @param[in]  area  The new area
  void move(const Rectangle &area) override;

  /// Recompute the position and size of every child from the current bounds and layout policy.
  void layout();

  /// The size the grid would like to have: the maximum child preferred size per column and row, plus spacing and padding
  [[nodiscard]] auto preferredSize() -> Vector override;

  /// Re-layout children after a child's preferred size changes, then notify the parent.
  void layoutChanged() override;

  /// Get the grid's assigned area relative to its root.
  [[nodiscard]] auto bounds() -> Rectangle override {return area_;}

  private:
  [[nodiscard]] auto rowCount() const -> Dim;

  [[nodiscard]] auto cell(Dim index, Dim rows) const -> Vector;

  Rectangle area_;
  GridLayout layout_;
  SurfaceHost *host_{}; // weak reference; null for nested grids
  int geometryListener_{0};
  std::vector<ui::Element *> ordered_; // weak references, in insertion order
};

} // namespace jwezel::ui
