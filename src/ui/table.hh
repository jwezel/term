#pragma once

#include "list_event.hh"
#include "scroll_bar.hh"
#include "table_delegate.hh"
#include "table_source.hh"
#include "widget.hh"

#include <algorithm>
#include <cstddef>
#include <optional>
#include <string_view>
#include <utility>
#include <vector>

namespace jwezel::ui {

/// Resolve the background cell used by the table delegate
[[nodiscard]] auto tableBackground(const Char &background, SurfaceHost &host) -> Char;

/// Number of columns needed by the headers and the first scanned rows
template<std::signed_integral Index>
auto tableColumnCount(const TableSource<Index> &source, const TableRow &headers, std::size_t scanLimit) -> Dim {
  auto columns{static_cast<Dim>(headers.size())};
  const auto count{std::max<Index>(0, source.size())};
  const auto scan{std::min(static_cast<std::size_t>(count), scanLimit)};
  for (std::size_t position = 0; position < scan; ++position) {
    columns = std::max(columns, static_cast<Dim>(source.row(static_cast<Index>(position)).size()));
  }
  return columns;
}

/// A scrolling table widget with a delegate surface for columns
///
/// The table source is lazy: only visible rows and a bounded number of rows for the preferred width are requested.
/// Header and body rows are painted through one `TableDelegate` whose owned view port is positioned at the upper-left
/// corner of each row. Columns are `jwezel::Surface::Element`s on the delegate surface; default columns are one-line
/// text elements sized to the widest scanned cell or header. The table provides current-row selection, scrolling,
/// keyboard and mouse navigation, and a vertical scrollbar on body-row overflow. Its explicit or inherited background
/// covers the whole widget, including empty space; the `list`/`list.focus` color roles contribute foreground and
/// attributes without replacing that background. Header rows are painted as text, without row-format widgets, and use
/// the `table.header` color role (which may set the header band's own background) to stand out from body rows.
///
/// @tparam     Index  The index type, which is the one the source reports from `size()`
template<std::signed_integral Index = TableIndex>
struct Table: Widget {
  using Handler = jwezel::ui::Element::Handler;

  /// Create Table with an explicit area
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  area        The area in host-content coordinates
  /// @param[in]  source      The rows
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  Table(
    SurfaceHost &host,
    const Rectangle &area,
    TableSource<Index> source,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Widget{area, background, host},
  source_{std::move(source)},
  headers_{std::move(headers)},
  widths_{widths},
  fixedWidths_{not widths.empty()},
  columnCount_{fixedWidths_? static_cast<Dim>(widths.size()):
    tableColumnCount(source_, headers_, preferredScanLimit_)},
  rowHeight_{1},
  headerHeight_{1},
  count_{std::max<Index>(0, source_.size())}
  {
    defaultDelegate_.emplace(host, columnCount_, widths_, tableBackground(background, host));
    delegate_ = &*defaultDelegate_;
    initialize();
  }

  /// Create Table with its area assigned by the parent layout (e.g. a Box)
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  source      The rows
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  Table(
    SurfaceHost &host,
    TableSource<Index> source,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Table{host, RectangleDefault, std::move(source), std::move(headers), widths, background}
  {}

  /// Create Table using an externally owned delegate
  ///
  /// The delegate must outlive the table and be hosted by the same `SurfaceHost`; it is responsible for its columns
  /// and custom painting.
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  area        The area in host-content coordinates
  /// @param[in]  source      The rows
  /// @param[in]  delegate    The row delegate, a weak reference
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  Table(
    SurfaceHost &host,
    const Rectangle &area,
    TableSource<Index> source,
    TableDelegate &delegate,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Widget{area, background, host},
  source_{std::move(source)},
  headers_{std::move(headers)},
  widths_{widths},
  fixedWidths_{not widths.empty()},
  columnCount_{fixedWidths_? static_cast<Dim>(widths.size()):
    tableColumnCount(source_, headers_, preferredScanLimit_)},
  rowHeight_{1},
  headerHeight_{1},
  count_{std::max<Index>(0, source_.size())},
  delegate_{&delegate}
  {
    initialize();
  }

  /// Create a layout-managed Table using an externally owned delegate
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  source      The rows
  /// @param[in]  delegate    The row delegate, a weak reference
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  Table(
    SurfaceHost &host,
    TableSource<Index> source,
    TableDelegate &delegate,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Table{host, RectangleDefault, std::move(source), delegate, std::move(headers), widths, background}
  {}

  Table(const Table &) = delete;

  Table(Table &&) = delete;

  auto operator=(const Table &) -> Table & = delete;

  auto operator=(Table &&) -> Table & = delete;

  ~Table() override = default;

  /// Get the source
  [[nodiscard]] auto source() const -> const TableSource<Index> & {return source_;}

  /// Replace the source; current and scroll position are limited to the new rows
  void source(TableSource<Index> source) {
    source_ = std::move(source);
    refresh();
  }

  /// Get the number of rows
  [[nodiscard]] auto size() const -> Index {return count_;}

  /// Get a row from the source
  ///
  /// @param[in]  index  The row index, in `[0, size())`
  [[nodiscard]] auto row(Index index) const -> TableRow {return source_.row(index);}

  /// Get a row from the source; same as row()
  [[nodiscard]] auto operator[](Index index) const -> TableRow {return row(index);}

  /// Get the header row
  [[nodiscard]] auto headers() const -> const TableRow & {return headers_;}

  /// Replace the header row
  void headers(TableRow headers) {
    headers_ = std::move(headers);
    refresh();
  }

  /// Get the number of columns
  [[nodiscard]] auto columnCount() const -> Dim {return columnCount_;}

  /// Get the current column widths
  [[nodiscard]] auto columnWidths() const -> const std::vector<Dim> & {return widths_;}

  /// Get the current row index, or -1 if empty
  [[nodiscard]] auto current() const -> Index {return count_ > 0? current_: static_cast<Index>(-1);}

  /// Make a row current and scroll it into view
  void current(Index index) {
    if (count_ <= 0) {
      current_ = static_cast<Index>(-1);
      first_ = Index{0};
    } else {
      current_ = std::clamp(index, Index{0}, last());
      scrollToCurrent();
    }
    render();
  }

  /// Select only one row, or none for a negative index
  void select(Index index) {
    if (count_ <= 0 or index < 0 or index >= count_) {
      current_ = static_cast<Index>(-1);
      render();
      return;
    }
    current(index);
  }

  /// Whether a row is selected
  [[nodiscard]] auto selected(Index index) const -> bool {return count_ > 0 and index == current_;}

  /// Get the index of the first visible body row
  [[nodiscard]] auto first() const -> Index {return first_;}

  /// Get the number of visible body rows
  [[nodiscard]] auto rows() const -> Dim {return visibleBodyRows();}

  /// Get the area height reserved for the header
  [[nodiscard]] auto headerRows() const -> Dim {return headers_.empty()? Dim{0}: headerHeight_;}

  /// Get the height of a body row
  [[nodiscard]] auto rowHeight() const -> Dim {return rowHeight_;}

  /// Set the height of a body row; must be at least 1
  void rowHeight(Dim height) {
    height = std::max<Dim>(1, height);
    rowHeightFixed_ = true;
    if (rowHeight_ == height) {
      return;
    }
    rowHeight_ = height;
    clampState();
    layoutChanged();
    render();
  }

  /// Get the height of the header row
  [[nodiscard]] auto headerHeight() const -> Dim {return headerHeight_;}

  /// Set the height of the header row; must be at least 1
  void headerHeight(Dim height) {
    height = std::max<Dim>(1, height);
    headerHeightFixed_ = true;
    if (headerHeight_ == height) {
      return;
    }
    headerHeight_ = height;
    clampState();
    layoutChanged();
    render();
  }

  /// Get the delegate
  [[nodiscard]] auto delegate() -> TableDelegate & {return *delegate_;}

  /// Get the delegate (const)
  [[nodiscard]] auto delegate() const -> const TableDelegate & {return *delegate_;}

  /// Get the per-column row format widgets
  [[nodiscard]] auto rowFormat() const -> const TableRowFormat & {return delegate_->rowFormat();}

  /// Set the per-column row format widgets and refresh sizes
  ///
  /// The widgets are weak references hosted by `delegate().viewPort()`. Columns without a widget render boolean
  /// cells with the default `Checkbox` widget and other cells as text.
  void rowFormat(const TableRowFormat &format) {
    delegate_->rowFormat(format);
    refresh();
  }

  /// Get the row index at a host-content position, or -1
  [[nodiscard]] auto itemAt(const Vector &position) const -> Index {
    const auto boundsArea{const_cast<Table *>(this)->bounds()};
    const Rectangle point{position, position + Vector{1, 1}};
    if (not (boundsArea & point)) {
      return static_cast<Index>(-1);
    }
    if (hasScrollBar() and position.x() == static_cast<Dim>(boundsArea.x2() - 1)) {
      return static_cast<Index>(-1);
    }
    const auto header{headerRows()};
    const auto localY{position.y() - boundsArea.y1() - header};
    if (localY < 0 or rowHeight_ <= 0) {
      return static_cast<Index>(-1);
    }
    const auto rowOffset{localY / rowHeight_};
    if (rowOffset < 0 or rowOffset >= visibleBodyRows()) {
      return static_cast<Index>(-1);
    }
    const auto index{static_cast<i8>(first_) + rowOffset};
    return index >= 0 and index < count_? static_cast<Index>(index): static_cast<Index>(-1);
  }

  /// Get whether the table body shows a vertical scrollbar
  [[nodiscard]] auto hasScrollBar() const -> bool {
    const auto size{const_cast<Table *>(this)->area().size()};
    return count_ > bodyCapacity() and size.x() > 1 and size.y() > headerRows() and bodyCapacity() > 0;
  }

  /// Get the maximum number of rows the preferred size asks for
  [[nodiscard]] auto maxRows() const -> Dim {return maxRows_;}

  /// Set the maximum number of body rows the preferred size asks for
  void maxRows(Dim rows) {
    maxRows_ = std::max<Dim>(1, rows);
    layoutChanged();
  }

  /// Get how many rows the preferred size scans for widths
  [[nodiscard]] auto preferredScanLimit() const -> std::size_t {return preferredScanLimit_;}

  /// Set how many rows the preferred size scans for widths
  void preferredScanLimit(std::size_t limit) {
    preferredScanLimit_ = limit;
    if (not fixedWidths_) {
      columnCount_ = tableColumnCount(source_, headers_, preferredScanLimit_);
    }
    if (defaultDelegate_) {
      defaultDelegate_->resizeColumns(columnCount_);
    }
    if (static_cast<Dim>(widths_.size()) < columnCount_) {
      widths_.resize(static_cast<std::size_t>(columnCount_), 0);
    }
    refreshMetrics();
    delegate_->columns(widths_);
    layoutChanged();
    render();
  }

  /// Read the source again after it has changed
  void refresh() {
    count_ = std::max<Index>(0, source_.size());
    if (not fixedWidths_) {
      columnCount_ = tableColumnCount(source_, headers_, preferredScanLimit_);
    }
    if (defaultDelegate_) {
      defaultDelegate_->resizeColumns(columnCount_);
    }
    if (static_cast<Dim>(widths_.size()) < columnCount_) {
      widths_.resize(static_cast<std::size_t>(columnCount_), 0);
    }
    refreshMetrics();
    clampState();
    delegate_->columns(widths_);
    layoutChanged();
    render();
  }

  /// Scroll the body without moving the current row
  void scroll(Dim rows) {
    if (count_ <= 0) {
      return;
    }
    const auto capacity{bodyCapacity()};
    const auto maximum{std::max<Index>(0, count_ - capacity)};
    const auto offset{std::clamp<i8>(
      static_cast<i8>(first_) + static_cast<i8>(rows),
      i8{0},
      static_cast<i8>(maximum)
    )};
    first_ = static_cast<Index>(offset);
    render();
  }

  /// Preferred size: column widths plus spacing and capped body rows plus optional header
  [[nodiscard]] auto preferredSize() -> Vector override {
    auto width{Dim{0}};
    for (std::size_t index = 0; index < widths_.size(); ++index) {
      if (index > 0) {
        width = toDim(width + delegate_->columnSpacing());
      }
      width = toDim(width + std::max<Dim>(0, widths_[index]));
    }
    if (count_ > maxRows_) {
      width = toDim(width + 1);
    }
    auto height{headerRows()};
    if (count_ > 0) {
      height = toDim(height + std::min(count_, maxRows_) * rowHeight_);
    }
    return Vector{width, height};
  }

  /// Register a handler for a user row selection
  auto onSelect(const Handler &handler) -> int {return this->template on<SelectEvent>(handler);}

  /// Register a handler for an activated row
  auto onActivate(const Handler &handler) -> int {return this->template on<ActivateEvent>(handler);}

  protected:
  void render() override {
    const auto size{area().size()};
    if (size.x() <= 0 or size.y() <= 0) {
      return;
    }
    // The delegate paints rows with the table background; keep that background across empty space too, letting the
    // color role contribute foreground and attributes without replacing the background.
    auto visible{Text{background(), size}};
    const auto &roleColors{colors()[backgroundRole()]};
    visible.setAttr(
      jwezel::CharAttributes{roleColors.fg, jwezel::RgbNone, roleColors.attr},
      RectangleMax,
      AttributeMode::merge
    );
    const auto scrollbar{hasScrollBar()};
    const auto contentWidth{toDim(size.x() - (scrollbar? 1: 0))};
    const auto header{headerRows()};
    const auto hostBounds{bounds()};
    if (not headers_.empty()) {
      delegate_->place(
        Rectangle{
          hostBounds.x1(), hostBounds.y1(),
          toDim(hostBounds.x1() + contentWidth), toDim(hostBounds.y1() + header)
        }
      );
      delegate_->paintHeader(headers_, widths_, headerHeight_);
      overlay(visible, delegate_->text(), Vector{0, 0});
      visible.setAttr(
        colors()[tableHeaderRole],
        Rectangle{0, 0, size.x(), header},
        AttributeMode::replace
      );
    }
    const auto visibleRows{visibleBodyRows()};
    for (Dim rowOffset{0}; rowOffset < visibleRows; ++rowOffset) {
      const auto index{static_cast<Index>(static_cast<i8>(first_) + rowOffset)};
      const auto rowY{toDim(header + rowOffset * rowHeight_)};
      delegate_->place(
        Rectangle{
          hostBounds.x1(), toDim(hostBounds.y1() + rowY),
          toDim(hostBounds.x1() + contentWidth), toDim(hostBounds.y1() + rowY + rowHeight_)
        }
      );
      delegate_->paintRow(row(index), widths_, rowHeight_);
      overlay(visible, delegate_->text(), Vector{0, rowY});
      const Rectangle rowArea{0, rowY, size.x(), toDim(rowY + rowHeight_)};
      if (index == current_) {
        visible.setAttr(colors()[currentRole()], rowArea, AttributeMode::replace);
      }
    }
    if (scrollbar) {
      paintScrollBar(
        visible,
        Rectangle{toDim(size.x() - 1), header, size.x(), toDim(header + bodyCapacity())},
        ScrollOrientation::vertical,
        scrollBarContent(),
        bodyCapacity(),
        scrollBarOffset(),
        scrollBarDragging_,
        uiStyle(),
        colors()
      );
    }
    write(Vector{0, 0}, visible);
  }

  private:
  void initialize() {
    refreshMetrics();
    clampState();
    delegate_->columns(widths_);
    render();
    onKey([this](const jwezel::ui::Element &, const Event &event) {return handleKey(event);});
    onMouseButton([this](const jwezel::ui::Element &, const Event &event) {return handleMouseButton(event);});
    onMouseMove([this](const jwezel::ui::Element &, const Event &event) {return handleMouseMove(event);});
  }

  [[nodiscard]] auto last() const -> Index {return static_cast<Index>(count_ - 1);}

  [[nodiscard]] auto bodyCapacity() const -> Dim {
    const auto height{area().height() - headerRows()};
    return height <= 0 or rowHeight_ <= 0? Dim{0}: toDim(height / rowHeight_);
  }

  [[nodiscard]] auto visibleBodyRows() const -> Dim {
    if (count_ <= 0) {
      return 0;
    }
    const auto remaining{std::max<Index>(0, count_ - first_)};
    return static_cast<Dim>(std::min<Index>(bodyCapacity(), remaining));
  }

  [[nodiscard]] auto backgroundRole() -> std::string_view {
    return focused()? listFocusRole: listRole;
  }

  [[nodiscard]] auto currentRole() -> std::string_view {return listCurrentRole;}

  [[nodiscard]] auto scrollBarContent() const -> Dim {
    return static_cast<Dim>(std::clamp<std::int64_t>(
      static_cast<std::int64_t>(count_), 0, static_cast<std::int64_t>(DimHigh)
    ));
  }

  [[nodiscard]] auto scrollBarOffset() const -> Dim {
    return static_cast<Dim>(std::clamp<std::int64_t>(
      static_cast<std::int64_t>(first_), 0, static_cast<std::int64_t>(DimHigh)
    ));
  }

  void setScrollBarOffset(Dim offset) {
    const auto capacity{std::max<Dim>(1, bodyCapacity())};
    const auto maximum{std::max<Index>(0, count_ - capacity)};
    const auto target{static_cast<Index>(std::clamp<i8>(
      static_cast<i8>(offset), i8{0}, static_cast<i8>(maximum)
    ))};
    if (first_ == target) {
      return;
    }
    first_ = target;
    render();
  }

  auto scrollBarMouseButton(const Event &event, const Vector &position) -> bool {
    const auto &mouse{event.as<MouseButtonEvent>()};
    if (mouse.modifiers().mod5 or mouse.button() != MouseButton::Button1) {
      return false;
    }
    if (mouse.action() == MouseAction::Up and scrollBarDragging_) {
      scrollBarDragging_ = false;
      render();
      return true;
    }
    if (not hasScrollBar()) {
      return false;
    }
    const auto boundsArea{bounds()};
    const auto header{headerRows()};
    const auto track{bodyCapacity()};
    const auto onBar{
      position.x() == static_cast<Dim>(boundsArea.x2() - 1) and
      position.y() >= toDim(boundsArea.y1() + header) and
      position.y() < toDim(boundsArea.y1() + header + track)
    };
    const auto local{position.y() - boundsArea.y1() - header};
    if (mouse.action() == MouseAction::Down) {
      if (not onBar) {
        return false;
      }
      const auto hit{scrollBarHit(track, scrollBarContent(), track, scrollBarOffset(), local)};
      if (hit == ScrollBarHit::thumb) {
        scrollBarDragging_ = true;
        scrollBarDragStartOffset_ = scrollBarOffset();
        scrollBarDragStartPosition_ = local;
        render();
        return true;
      }
      if (hit == ScrollBarHit::trackBefore or hit == ScrollBarHit::trackAfter) {
        setScrollBarOffset(
          scrollBarPageOffset(track, scrollBarContent(), track, scrollBarOffset(), local)
        );
      }
      return true;
    }
    return false;
  }

  auto scrollBarMouseMove(const Vector &position) -> bool {
    if (not scrollBarDragging_) {
      return false;
    }
    if (not hasScrollBar()) {
      scrollBarDragging_ = false;
      return false;
    }
    const auto boundsArea{bounds()};
    const auto local{position.y() - boundsArea.y1() - headerRows()};
    const auto track{bodyCapacity()};
    setScrollBarOffset(scrollBarDragOffset(
      track,
      scrollBarContent(),
      track,
      scrollBarDragStartOffset_,
      scrollBarDragStartPosition_,
      local
    ));
    return true;
  }

  void clampState() {
    if (count_ <= 0) {
      current_ = static_cast<Index>(-1);
      first_ = Index{0};
      return;
    }
    current_ = std::clamp(current_, Index{0}, last());
    first_ = std::clamp(first_, Index{0}, last());
    scrollToCurrent();
  }

  void scrollToCurrent() {
    if (current_ < 0) {
      first_ = Index{0};
      return;
    }
    const auto capacity{std::max<Dim>(1, bodyCapacity())};
    if (current_ < first_) {
      first_ = current_;
    }
    const auto end{static_cast<i8>(first_) + capacity};
    if (current_ >= end) {
      first_ = static_cast<Index>(static_cast<i8>(current_) - capacity + 1);
    }
    first_ = std::max(first_, Index{0});
    first_ = std::min(first_, std::max<Index>(0, count_ - capacity));
  }

  void refreshMetrics() {
    if (static_cast<Dim>(widths_.size()) < columnCount_) {
      widths_.resize(static_cast<std::size_t>(columnCount_), 0);
    }
    auto widths{
      fixedWidths_?
      widths_:
      std::vector<Dim>(static_cast<std::size_t>(std::max<Dim>(0, columnCount_)), 0)
    };
    auto bodyHeight{Dim{1}};
    auto headerMaxHeight{Dim{1}};
    const auto headerColumns{std::min<Dim>(static_cast<Dim>(headers_.size()), columnCount_)};
    for (Dim column{0}; column < headerColumns; ++column) {
      const auto size{delegate_->cellSize(column, tableRowCell(headers_, column))};
      if (not fixedWidths_) {
        widths[static_cast<std::size_t>(column)] = std::max(
          widths[static_cast<std::size_t>(column)],
          toDim(size.x())
        );
      }
      headerMaxHeight = std::max(headerMaxHeight, toDim(size.y()));
    }
    const auto scan{std::min(static_cast<std::size_t>(count_), preferredScanLimit_)};
    for (std::size_t position = 0; position < scan; ++position) {
      const auto sourceRow{source_.row(static_cast<Index>(position))};
      auto rowHeight{Dim{1}};
      for (Dim column{0}; column < columnCount_; ++column) {
        const auto size{delegate_->cellSize(column, tableRowCell(sourceRow, column))};
        if (not fixedWidths_) {
          widths[static_cast<std::size_t>(column)] = std::max(
            widths[static_cast<std::size_t>(column)],
            toDim(size.x())
          );
        }
        rowHeight = std::max(rowHeight, toDim(size.y()));
      }
      bodyHeight = std::max(bodyHeight, rowHeight);
    }
    if (columnCount_ <= 0) {
      widths_.clear();
    } else {
      widths_ = std::move(widths);
    }
    if (not rowHeightFixed_) {
      rowHeight_ = std::max<Dim>(1, bodyHeight);
    }
    if (not headerHeightFixed_) {
      headerHeight_ = std::max<Dim>(1, headerMaxHeight);
    }
  }

  protected:
  /// Move the current row, scroll it into view, and emit a `SelectEvent`
  ///
  /// @param[in]  index  The new visible row
  /// @param[in]  event  The input event that caused the move
  void moveCurrent(Index index, const Event &event) {
    if (index < 0 or index >= count_ or index == current_) {
      return;
    }
    const auto previous{current_};
    current_ = index;
    scrollToCurrent();
    render();
    emit(
      SelectEvent{
        UiEvent::causeOf(event),
        static_cast<ListIndex>(index),
        static_cast<ListIndex>(previous),
        eventItem(index)
      }
    );
  }

  /// Get the item text reported by selection and activation events
  ///
  /// Defaults to the first cell of the row; derived tables can override it to keep a display decoration out of
  /// the event payload.
  [[nodiscard]] virtual auto eventItem(Index index) const -> Text {
    return tableCell(this->row(index), 0);
  }

  virtual auto handleKey(const Event &event) -> bool {
    const auto key{event.as<KeyEvent>().key()};
    const auto currentIndex{current_};
    const auto page{std::max<Dim>(1, bodyCapacity())};
    switch (key) {
      case Key::Up:
      moveCurrent(std::max<Index>(0, static_cast<Index>(currentIndex - 1)), event);
      return true;

      case Key::Down:
      moveCurrent(std::min<Index>(last(), static_cast<Index>(currentIndex + 1)), event);
      return true;

      case Key::Home:
      moveCurrent(0, event);
      return true;

      case Key::End:
      moveCurrent(last(), event);
      return true;

      case Key::PageUp:
      moveCurrent(std::max<Index>(0, static_cast<Index>(currentIndex - page)), event);
      return true;

      case Key::PageDown:
      moveCurrent(std::min<Index>(last(), static_cast<Index>(currentIndex + page)), event);
      return true;

      case Key::Enter:
      if (currentIndex >= 0 and currentIndex < count_) {
        emit(
          ActivateEvent{
            UiEvent::causeOf(event),
            static_cast<ListIndex>(currentIndex),
            eventItem(currentIndex)
          }
        );
      }
      return true;

      default:
      return false;
    }
  }

  virtual auto handleMouseButton(const Event &event) -> bool {
    const auto &mouse{event.as<MouseButtonEvent>()};
    if (mouse.modifiers().mod5) {
      if (mouse.action() == MouseAction::Down) {
        scroll(mouse.button() == MouseButton::Button1? -1: 1);
        return true;
      }
      return false;
    }
    if (scrollBarMouseButton(event, mouse.position())) {
      return true;
    }
    if (mouse.button() != MouseButton::Button1) {
      return false;
    }
    if (mouse.action() == MouseAction::Up) {
      dragging_ = false;
      return true;
    }
    const auto index{itemAt(mouse.position())};
    if (index < 0) {
      return false;
    }
    dragging_ = true;
    moveCurrent(index, event);
    return true;
  }

  virtual auto handleMouseMove(const Event &event) -> bool {
    const auto &mouse{event.as<MouseMoveEvent>()};
    if (scrollBarMouseMove(mouse.position())) {
      return true;
    }
    if (not dragging_) {
      return false;
    }
    const auto index{itemAt(mouse.position())};
    if (index < 0) {
      return true;
    }
    moveCurrent(index, event);
    return true;
  }

  private:
  TableSource<Index> source_;
  TableRow headers_;
  std::size_t preferredScanLimit_{256};
  std::vector<Dim> widths_;
  bool fixedWidths_{false};
  Dim columnCount_{0};
  Dim rowHeight_{1};
  Dim headerHeight_{1};
  bool rowHeightFixed_{false};
  bool headerHeightFixed_{false};
  Dim maxRows_{8};
  Index count_{0};
  Index current_{0};
  Index first_{0};
  bool dragging_{false};
  bool scrollBarDragging_{false};
  Dim scrollBarDragStartOffset_{0};
  Dim scrollBarDragStartPosition_{0};
  std::optional<TableDelegate> defaultDelegate_;
  TableDelegate *delegate_{nullptr};
};

} // namespace jwezel::ui
