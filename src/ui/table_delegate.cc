#include "table_delegate.hh"

#include <algorithm>
#include <stdexcept>

namespace jwezel::ui {

TableDelegate::TableDelegate(
  SurfaceHost &host,
  Dim columnCount,
  const std::vector<Dim> &widths,
  const Char &background
):
background_{background},
viewport_{
  &stagingSurface_,
  Rectangle{Vector{0, 0}, Vector{1, 1}},
  background,
  {},
  &host,
  Vector{0, 0}
},
widths_{widths}
{
  if (columnCount < static_cast<Dim>(widths_.size())) {
    columnCount = static_cast<Dim>(widths_.size());
  }
  if (columnCount < 0) {
    columnCount = 0;
  }
  widths_.resize(static_cast<std::size_t>(columnCount), 0);
  for (Dim index{0}; index < columnCount; ++index) {
    defaultColumns_.emplace_back(
      &viewport_.content(),
      Rectangle{0, 0, 0, 1},
      background_
    );
    columns_.push_back(&defaultColumns_.back());
  }
  layoutColumns();
}

TableDelegate::~TableDelegate() = default;

auto TableDelegate::columnWidth(Dim column) const -> Dim {
  if (column < 0 or static_cast<std::size_t>(column) >= widths_.size()) {
    return 0;
  }
  return widths_[static_cast<std::size_t>(column)];
}

void TableDelegate::columns(const std::vector<Dim> &widths) {
  widths_ = widths;
  if (widths_.size() < columns_.size()) {
    widths_.resize(columns_.size(), 0);
  }
  layoutColumns();
}

void TableDelegate::columnSpacing(Dim spacing) {
  columnSpacing_ = std::max<Dim>(0, spacing);
  layoutColumns();
}

void TableDelegate::resizeColumns(Dim count) {
  count = std::max<Dim>(0, count);
  while (static_cast<Dim>(columns_.size()) > count) {
    columns_.pop_back();
    defaultColumns_.pop_back();
  }
  widths_.resize(static_cast<std::size_t>(count), 0);
  while (static_cast<Dim>(columns_.size()) < count) {
    defaultColumns_.emplace_back(
      &viewport_.content(),
      Rectangle{0, 0, 0, std::max<Dim>(1, viewport_.area().height())},
      background_
    );
    columns_.push_back(&defaultColumns_.back());
  }
  layoutColumns();
}

void TableDelegate::layoutColumns() {
  const auto height{std::max<Dim>(1, viewport_.area().height())};
  auto x{Dim{0}};
  for (std::size_t index = 0; index < columns_.size(); ++index) {
    const auto width{index < widths_.size()? std::max<Dim>(0, widths_[index]): Dim{0}};
    columns_[index]->move(Rectangle{x, 0, toDim(x + width), height});
    if (auto *element{dynamic_cast<jwezel::TextElement *>(columns_[index])}; element) {
      element->fill(background_, RectangleMax);
    }
    x = toDim(x + width + columnSpacing_);
  }
  const auto width{columns_.empty()? Dim{1}: std::max<Dim>(1, toDim(x - columnSpacing_))};
  viewport_.move(Rectangle{Vector{0, 0}, Vector{width, height}});
}

void TableDelegate::place(const Rectangle &rowArea) {
  const auto width{std::max<Dim>(0, rowArea.width())};
  const auto height{std::max<Dim>(0, rowArea.height())};
  viewport_.move(Rectangle{Vector{0, 0}, Vector{width, height}});
  viewport_.displayOrigin(rowArea.position());
}

auto TableDelegate::text() const -> Text {
  const auto size{viewport_.area().size()};
  return viewport_.crop(Rectangle{Vector{0, 0}, size});
}

void TableDelegate::paintHeader(const TableRow &headers, const std::vector<Dim> &widths, Dim height) {
  drawHeader(headers, widths, height);
}

void TableDelegate::paintRow(const TableRow &row, const std::vector<Dim> &widths, Dim height) {
  drawRow(row, widths, height);
}

void TableDelegate::drawHeader(const TableRow &headers, const std::vector<Dim> &widths, Dim height) {
  drawCells(headers, widths, height);
}

void TableDelegate::drawRow(const TableRow &row, const std::vector<Dim> &widths, Dim height) {
  drawCells(row, widths, height);
}

void TableDelegate::drawCells(const TableRow &cells, const std::vector<Dim> &widths, Dim height) {
  height = std::max<Dim>(0, height);
  auto x{Dim{0}};
  for (std::size_t index = 0; index < columns_.size(); ++index) {
    const auto column{static_cast<Dim>(index)};
    auto width{column < static_cast<Dim>(widths.size())?
      widths[static_cast<std::size_t>(column)]:
      columnWidth(column)};
    width = std::max<Dim>(0, width);
    auto *element{columns_[index]};
    element->move(Rectangle{x, 0, toDim(x + width), height});
    if (auto *textElement{dynamic_cast<jwezel::TextElement *>(element)}; textElement) {
      textElement->fill(background_, RectangleMax);
      const auto cellText{tableCell(cells, column)};
      if (width > 0 and height > 0 and cellText.width() > 0) {
        textElement->write(Vector{0, 0}, cellText);
      }
    }
    x = toDim(x + width + columnSpacing_);
  }
}

} // namespace jwezel::ui
