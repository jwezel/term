#include "table_delegate.hh"

#include "label.hh"
#include "text_input.hh"
#include "toggle_button.hh"

#include <algorithm>
#include <stdexcept>

namespace jwezel::ui {

TableDelegate::TableDelegate(
  SurfaceHost &host,
  Dim columnCount,
  const std::vector<Dim> &widths,
  const Char &background
):
TableDelegate{host, columnCount, TableRowFormat{}, widths, background}
{}

TableDelegate::TableDelegate(
  SurfaceHost &host,
  Dim columnCount,
  const TableRowFormat &format,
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
widths_{widths},
format_{format}
{
  if (columnCount < static_cast<Dim>(widths_.size())) {
    columnCount = static_cast<Dim>(widths_.size());
  }
  if (columnCount < tableRowFormatColumns(format_)) {
    columnCount = tableRowFormatColumns(format_);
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

TableDelegate::TableDelegate(
  SurfaceHost &host,
  const TableRowFormat &format,
  const Char &background
):
TableDelegate{host, tableRowFormatColumns(format), format, {}, background}
{}

TableDelegate::~TableDelegate() = default;

auto TableDelegate::columnWidth(Dim column) const -> Dim {
  if (column < 0 or static_cast<std::size_t>(column) >= widths_.size()) {
    return 0;
  }
  return widths_[static_cast<std::size_t>(column)];
}

auto TableDelegate::rendersCellText(Dim column) const -> bool {
  if (column < 0) {
    return false;
  }
  if (const auto entry{format_.find(column)}; entry != format_.end() and entry->second) {
    const auto *widget{entry->second};
    return dynamic_cast<const Label *>(widget) or dynamic_cast<const TextInput *>(widget);
  }
  return column < static_cast<Dim>(columns_.size());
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

void TableDelegate::rowFormat(const TableRowFormat &format) {
  format_ = format;
}

auto TableDelegate::cellSize(Dim column, const TableCell &cell) -> Vector {
  if (const auto entry{format_.find(column)}; entry != format_.end() and entry->second) {
    auto *widget{entry->second};
    const auto preferred{widget->preferredSize()};
    if (cell.isBool() and dynamic_cast<Checkbox *>(widget)) {
      return preferred;
    }
    const auto textSize{cell.text().size()};
    return Vector{std::max(textSize.x(), preferred.x()), std::max(textSize.y(), preferred.y())};
  }
  if (cell.isBool()) {
    return defaultCheckbox(column).preferredSize();
  }
  return cell.text().size();
}

auto TableDelegate::defaultCheckbox(Dim column) -> Checkbox & {
  auto [position, inserted]{defaultCheckboxes_.try_emplace(column)};
  (void)inserted;
  if (not position->second) {
    position->second.emplace(
      viewport_,
      Rectangle{0, 0, 0, 0},
      Text{},
      false,
      background_
    );
    position->second->focusPolicy(FocusPolicy::none);
  }
  return *position->second;
}

void TableDelegate::hideWidget(Widget &widget) {
  const auto area{widget.bounds()};
  if (area.width() > 0 or area.height() > 0) {
    widget.move(Rectangle{});
  }
}

void TableDelegate::bindWidget(Widget &widget, const TableCell &cell) {
  const auto cellText{cell.text()};
  if (auto *toggle{dynamic_cast<ToggleButton *>(&widget)}; toggle) {
    toggle->checked(cell.isBool()? cell.boolean(): cellText == Text{"true"});
  } else if (auto *label{dynamic_cast<Label *>(&widget)}; label) {
    label->content(cellText);
  } else if (auto *input{dynamic_cast<TextInput *>(&widget)}; input) {
    input->contents(static_cast<std::string>(cellText));
  }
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
  drawCells(headers, widths, height, false);
}

void TableDelegate::drawRow(const TableRow &row, const std::vector<Dim> &widths, Dim height) {
  drawCells(row, widths, height, true);
}

void TableDelegate::drawCells(const TableRow &cells, const std::vector<Dim> &widths, Dim height, bool formatted) {
  height = std::max<Dim>(0, height);
  for (const auto &[column, widget]: format_) {
    (void)column;
    if (widget) {
      hideWidget(*widget);
    }
  }
  for (auto &[column, checkbox]: defaultCheckboxes_) {
    (void)column;
    if (checkbox) {
      hideWidget(*checkbox);
    }
  }
  auto x{Dim{0}};
  for (std::size_t index = 0; index < columns_.size(); ++index) {
    const auto column{static_cast<Dim>(index)};
    auto width{column < static_cast<Dim>(widths.size())?
      widths[static_cast<std::size_t>(column)]:
      columnWidth(column)};
    width = std::max<Dim>(0, width);
    auto *element{columns_[index]};
    const auto area{Rectangle{x, 0, toDim(x + width), height}};
    element->move(area);
    auto *textElement{dynamic_cast<jwezel::TextElement *>(element)};
    if (textElement) {
      textElement->fill(background_, RectangleMax);
    }
    const auto cell{tableRowCell(cells, column)};
    if (const auto entry{format_.find(column)}; formatted and entry != format_.end() and entry->second) {
      bindWidget(*entry->second, cell);
      entry->second->move(area);
    } else if (formatted and cell.isBool()) {
      auto &checkbox{defaultCheckbox(column)};
      checkbox.checked(cell.boolean());
      checkbox.move(area);
    } else if (textElement) {
      const auto cellText{cell.text()};
      if (width > 0 and height > 0 and cellText.width() > 0) {
        textElement->write(Vector{0, 0}, cellText);
      }
    }
    x = toDim(x + width + columnSpacing_);
  }
}

} // namespace jwezel::ui
