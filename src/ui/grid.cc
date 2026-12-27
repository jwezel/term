#include "grid.hh"

#include "layout_weights.hh"
#include "surface_host.hh"

#include <algorithm>
#include <stdexcept>
#include <vector>

namespace jwezel::ui {

namespace {

void validateLayout(const GridLayout &layout) {
  if (layout.columns < 1) {
    throw std::invalid_argument("A grid needs at least one column");
  }
}

} // namespace

Grid::Grid(SurfaceHost &host, const Rectangle &area, const GridLayout &layout):
Container{nullptr},
area_{area},
layout_{layout},
host_{&host}
{
  validateLayout(layout_);
  layoutManaged(area == RectangleDefault);
  if (layoutManaged()) {
    const auto content{host.contentArea()};
    if (content.width() > 0 and content.height() > 0) {
      area_ = content;
    }
  }
  geometryListener_ = host.addGeometryListener([this] {
    // A grid added to another layout is positioned by that parent; host geometry must not reset it.
    if (layoutParent() != nullptr or host_ == nullptr) {
      return;
    }
    if (layoutManaged()) {
      const auto content{host_->contentArea()};
      if (content.width() > 0 and content.height() > 0) {
        area_ = content;
      }
    }
    this->layout();
  });
}

Grid::Grid(Container &parent, const Rectangle &area, const GridLayout &layout):
Container{nullptr},
area_{area},
layout_{layout}
{
  validateLayout(layout_);
  layoutManaged(area == RectangleDefault);
  parent.add(*this);
}

Grid::~Grid() {
  if (host_ != nullptr) {
    host_->removeGeometryListener(geometryListener_);
  }
}

auto Grid::add(ui::Element &child) -> Container & {
  Container::add(child);
  ordered_.push_back(&child);
  layout();
  return *this;
}

void Grid::remove(ui::Element &child) {
  Container::remove(child);
  std::erase(ordered_, &child);
  layout();
}

void Grid::move(const Rectangle &area) {
  area_ = area;
  layout();
}

auto Grid::rowCount() const -> Dim {
  const auto count{static_cast<Dim>(ordered_.size())};
  if (count == 0) {
    return 0;
  }
  return toDim((count + layout_.columns - 1) / layout_.columns);
}

auto Grid::cell(Dim index, Dim rows) const -> Vector {
  if (layout_.order == GridOrder::columnMajor) {
    return Vector{toDim(index / rows), toDim(index % rows)};
  }
  return Vector{toDim(index % layout_.columns), toDim(index / layout_.columns)};
}

void Grid::layout() {
  const auto count{static_cast<Dim>(ordered_.size())};
  if (count == 0 or layout_.columns < 1) {
    return;
  }
  const auto rows{rowCount()};
  const auto content{layout_.padding > 0? area_ - static_cast<Dim>(layout_.padding): area_};
  const auto availableWidth{
    toDim(content.width() - static_cast<Dim>(layout_.columnSpacing) * (layout_.columns - 1))
  };
  const auto availableHeight{
    toDim(content.height() - static_cast<Dim>(layout_.rowSpacing) * (rows - 1))
  };
  if (availableWidth <= 0 or availableHeight <= 0) {
    return; // like Box, no room leaves existing child areas untouched
  }
  const auto widths{weightedLengths(layout_.columnWeights, layout_.columns, availableWidth)};
  const auto heights{weightedLengths(layout_.rowWeights, rows, availableHeight)};
  std::vector<Dim> x(static_cast<std::size_t>(layout_.columns), 0);
  auto offset{content.x1()};
  for (Dim col{0}; col < layout_.columns; ++col) {
    x[static_cast<std::size_t>(col)] = offset;
    offset = toDim(offset + widths[static_cast<std::size_t>(col)] + static_cast<Dim>(layout_.columnSpacing));
  }
  std::vector<Dim> y(static_cast<std::size_t>(rows), 0);
  offset = content.y1();
  for (Dim row{0}; row < rows; ++row) {
    y[static_cast<std::size_t>(row)] = offset;
    offset = toDim(offset + heights[static_cast<std::size_t>(row)] + static_cast<Dim>(layout_.rowSpacing));
  }
  for (Dim index{0}; index < count; ++index) {
    const auto position{cell(index, rows)};
    const auto col{static_cast<std::size_t>(position.x())};
    const auto row{static_cast<std::size_t>(position.y())};
    const auto x1{x[col]};
    const auto y1{y[row]};
    const Rectangle childArea{
      x1, y1, toDim(x1 + widths[col]), toDim(y1 + heights[row])
    };
    if (ordered_[static_cast<std::size_t>(index)]->bounds() != childArea) {
      ordered_[static_cast<std::size_t>(index)]->move(childArea);
    }
  }
}

auto Grid::preferredSize() -> Vector {
  const auto count{static_cast<Dim>(ordered_.size())};
  const auto rows{rowCount()};
  if (count == 0) {
    const auto padding{toDim(2 * static_cast<Dim>(layout_.padding))};
    return Vector{padding, padding};
  }
  std::vector<Dim> widths(static_cast<std::size_t>(layout_.columns), 0);
  std::vector<Dim> heights(static_cast<std::size_t>(rows), 0);
  for (Dim index{0}; index < count; ++index) {
    const auto preferred{ordered_[static_cast<std::size_t>(index)]->preferredSize()};
    const auto position{cell(index, rows)};
    const auto col{static_cast<std::size_t>(position.x())};
    const auto row{static_cast<std::size_t>(position.y())};
    widths[col] = std::max(widths[col], preferred.x());
    heights[row] = std::max(heights[row], preferred.y());
  }
  auto width{Dim{0}};
  for (const auto value: widths) {
    width = toDim(width + value);
  }
  auto height{Dim{0}};
  for (const auto value: heights) {
    height = toDim(height + value);
  }
  if (layout_.columns > 1) {
    width = toDim(width + static_cast<Dim>(layout_.columnSpacing) * (layout_.columns - 1));
  }
  if (rows > 1) {
    height = toDim(height + static_cast<Dim>(layout_.rowSpacing) * (rows - 1));
  }
  const auto padding{toDim(2 * static_cast<Dim>(layout_.padding))};
  return Vector{toDim(width + padding), toDim(height + padding)};
}

void Grid::layoutChanged() {
  layout();
  Container::layoutChanged();
}

} // namespace jwezel::ui
