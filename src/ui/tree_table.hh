#pragma once

#include "table.hh"
#include "tree_table_event.hh"
#include "tree_table_source.hh"

#include <term/geometry.hh>
#include <term/keyboard.hh>
#include <term/text.hh>

#include <algorithm>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace jwezel::ui {

/// A collapsible hierarchical table
///
/// `TreeTable` derives from `Table` and shows the currently visible part of a tree from a `TreeTableSource`. The
/// visible nodes are flattened into a `TableSource` for the base table, so headers, column widths, row-format
/// widgets, selection, scrolling, and the scrollbar keep the base table's behavior. Each visible row's first text
/// cell is prefixed with a box-drawing outline built from `UiStyle::tree`; branch rows show an expanded/collapsed
/// marker and can be toggled by keyboard or mouse. A boolean first cell keeps its widget behavior and is not
/// prefixed with outline text.
///
/// Inherited `size()`, `current()`, `select()`, and `row()` address currently visible rows. `visibleNode()` maps a
/// visible row to its source node and `visibleIndex()` maps a node back; `nodeRow()` gets an undecorated source row.
/// Programmatic `collapse()`, `expand()`, and `toggle()` are silent; user interaction emits `TreeTableEvent`.
///
/// @tparam     Index  The index type, which is the one the source reports from `size()`
template<std::signed_integral Index = TableIndex>
struct TreeTable: Table<Index> {
  /// Create TreeTable with an explicit area
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  area        The area in host-content coordinates
  /// @param[in]  source      The hierarchy source
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  TreeTable(
    SurfaceHost &host,
    const Rectangle &area,
    TreeTableSource<Index> source,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Table<Index>{host, area, TableSource<Index>{}, std::move(headers), widths, background},
  source_{std::move(source)}
  {
    initializeTree();
  }

  /// Create TreeTable with its area assigned by the parent layout
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  source      The hierarchy source
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  TreeTable(
    SurfaceHost &host,
    TreeTableSource<Index> source,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  TreeTable{host, RectangleDefault, std::move(source), std::move(headers), widths, background}
  {}

  /// Create TreeTable using an externally owned delegate
  ///
  /// The delegate must outlive the table and be hosted by the same `SurfaceHost`; it is responsible for its columns
  /// and custom painting.
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  area        The area in host-content coordinates
  /// @param[in]  source      The hierarchy source
  /// @param[in]  delegate    The row delegate, a weak reference
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  TreeTable(
    SurfaceHost &host,
    const Rectangle &area,
    TreeTableSource<Index> source,
    TableDelegate &delegate,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  Table<Index>{host, area, TableSource<Index>{}, delegate, std::move(headers), widths, background},
  source_{std::move(source)}
  {
    initializeTree();
  }

  /// Create a layout-managed TreeTable using an externally owned delegate
  ///
  /// @param[in]  host        The host Surface and root context
  /// @param[in]  source      The hierarchy source
  /// @param[in]  delegate    The row delegate, a weak reference
  /// @param[in]  headers     Optional header row
  /// @param[in]  widths      Optional explicit column widths
  /// @param[in]  background  The background
  TreeTable(
    SurfaceHost &host,
    TreeTableSource<Index> source,
    TableDelegate &delegate,
    TableRow headers = {},
    const std::vector<Dim> &widths = {},
    const Char &background = InheritBackground
  ):
  TreeTable{host, RectangleDefault, std::move(source), delegate, std::move(headers), widths, background}
  {}

  TreeTable(const TreeTable &) = delete;

  TreeTable(TreeTable &&) = delete;

  auto operator=(const TreeTable &) -> TreeTable & = delete;

  auto operator=(TreeTable &&) -> TreeTable & = delete;

  ~TreeTable() override = default;

  /// Get the hierarchy source
  [[nodiscard]] auto source() const -> const TreeTableSource<Index> & {return source_;}

  /// Replace the hierarchy source; collapsed state is cleared and the current row is clamped
  void source(TreeTableSource<Index> source) {
    source_ = std::move(source);
    collapsed_.clear();
    rebuild(static_cast<Index>(-1), static_cast<Index>(-1));
  }

  /// Read the hierarchy source again after its data or topology changed
  ///
  /// The current node is preserved when it is still visible. Node ids must stay stable for collapsed branches whose
  /// state is to survive a refresh; collapsed ids that no longer exist or no longer have children are pruned.
  void refresh() {
    pruneCollapsed();
    rebuild(currentNode(), static_cast<Index>(-1));
  }

  /// Get the total number of source nodes
  [[nodiscard]] auto nodeCount() const -> Index {
    return std::max<Index>(0, source_.size());
  }

  /// Get an undecorated source row of a node
  ///
  /// An id outside `[0, nodeCount())` returns an empty row.
  ///
  /// @param[in]  node  The node id
  [[nodiscard]] auto nodeRow(Index node) const -> TableRow {
    return validNode(node)? source_.row(node): TableRow{};
  }

  /// Whether a node has children; an invalid node id returns false
  [[nodiscard]] auto hasChildren(Index node) const -> bool {
    return validNode(node) and not source_.children(node).empty();
  }

  /// Whether a node is expanded; leaves and uncollapsed branches are expanded, invalid ids are not
  [[nodiscard]] auto expanded(Index node) const -> bool {
    return validNode(node) and isExpanded(node, hasChildren(node));
  }

  /// Get the node id at a currently visible row, or -1
  [[nodiscard]] auto visibleNode(Index visibleIndex) const -> Index {
    const auto *entry{entryAt(visibleIndex)};
    return entry? entry->node: static_cast<Index>(-1);
  }

  /// Get the currently visible row of a node, or -1 when it is hidden
  [[nodiscard]] auto visibleIndex(Index node) const -> Index {
    if (node < 0) {
      return static_cast<Index>(-1);
    }
    for (std::size_t position{0}; position < visible_.size(); ++position) {
      if (visible_[position].node == node) {
        return static_cast<Index>(position);
      }
    }
    return static_cast<Index>(-1);
  }

  /// Get the node id of the current visible row, or -1
  [[nodiscard]] auto currentNode() const -> Index {
    return visibleNode(Table<Index>::current());
  }

  /// Collapse a branch without emitting an event
  ///
  /// If the current row is a descendant of the branch, it moves to the collapsed branch. Leaves and already
  /// collapsed branches return false.
  auto collapse(Index node) -> bool {
    if (not validNode(node) or not hasChildren(node) or collapsed_.contains(node)) {
      return false;
    }
    const auto preferred{currentNode()};
    collapsed_.insert(node);
    rebuild(preferred, preferred >= 0? node: static_cast<Index>(-1));
    return true;
  }

  /// Expand a branch without emitting an event
  auto expand(Index node) -> bool {
    if (not validNode(node) or not collapsed_.contains(node)) {
      return false;
    }
    const auto preferred{currentNode()};
    collapsed_.erase(node);
    rebuild(preferred, static_cast<Index>(-1));
    return true;
  }

  /// Toggle a branch without emitting an event
  auto toggle(Index node) -> bool {
    return collapsed_.contains(node)? expand(node): collapse(node);
  }

  /// Register a handler for a user branch expansion change
  auto onTreeEvent(const jwezel::ui::Element::Handler &handler) -> int {
    return this->template on<TreeTableEvent>(handler);
  }

  /// Regenerate the outline after a style change and repaint
  void restyle() override {
    rebuild(currentNode(), static_cast<Index>(-1));
  }

  protected:
  /// Get the raw first cell text for selection and activation events
  [[nodiscard]] auto eventItem(Index index) const -> Text override {
    const auto node{visibleNode(index)};
    return node < 0? Text{}: rawItem(node);
  }

  auto handleKey(const Event &event) -> bool override {
    const auto key{event.as<KeyEvent>().key()};
    const auto currentIndex{Table<Index>::current()};
    const auto *entry{entryAt(currentIndex)};
    const auto node{entry? entry->node: static_cast<Index>(-1)};
    switch (key) {
      case Key::Left:
      if (not entry) {
        return false;
      }
      if (entry->hasChildren and entry->expanded) {
        changeExpanded(node, false, event);
        return true;
      }
      if (entry->parentVisible >= 0) {
        Table<Index>::moveCurrent(entry->parentVisible, event);
      }
      return true;

      case Key::Right:
      if (not entry) {
        return false;
      }
      if (entry->hasChildren and not entry->expanded) {
        changeExpanded(node, true, event);
        return true;
      }
      if (entry->hasChildren and entry->expanded) {
        const auto child{static_cast<Index>(currentIndex + 1)};
        if (entryAt(child)) {
          Table<Index>::moveCurrent(child, event);
        }
      }
      return true;

      case ' ':
      if (entry and entry->hasChildren) {
        changeExpanded(node, not entry->expanded, event);
        return true;
      }
      return Table<Index>::handleKey(event);

      default:
      return Table<Index>::handleKey(event);
    }
  }

  auto handleMouseButton(const Event &event) -> bool override {
    const auto &mouse{event.as<MouseButtonEvent>()};
    if (not mouse.modifiers().mod5 and mouse.button() == MouseButton::Button1 and
        mouse.action() == MouseAction::Down) {
      const auto rowIndex{this->itemAt(mouse.position())};
      const auto *entry{entryAt(rowIndex)};
      if (entry and entry->hasChildren) {
        const auto hasOutline{
          this->delegate().rendersCellText(0) and
          not tableRowCell(source_.row(entry->node), 0).isBool()
        };
        if (hasOutline) {
          const auto localX{mouse.position().x() - this->bounds().x1()};
          const auto firstWidth{this->delegate().columnWidth(0)};
          const auto hitWidth{
            std::min(
              toDim(Text{entry->prefix}.width()),
              std::max<Dim>(0, firstWidth)
            )
          };
          if (localX >= 0 and localX < hitWidth) {
            const auto node{entry->node};
            const auto expandedNode{entry->expanded};
            Table<Index>::moveCurrent(rowIndex, event);
            changeExpanded(node, not expandedNode, event);
            return true;
          }
        }
      }
    }
    return Table<Index>::handleMouseButton(event);
  }

  private:
  struct VisibleNode {
    Index node{};
    Index parentVisible{static_cast<Index>(-1)};
    bool hasChildren{false};
    bool expanded{true};
    std::string prefix;
  };

  void initializeTree() {
    rebuild(static_cast<Index>(-1), static_cast<Index>(-1));
  }

  [[nodiscard]] auto validNode(Index node) const -> bool {
    return node >= 0 and node < nodeCount();
  }

  [[nodiscard]] auto isExpanded(Index node, bool children) const -> bool {
    return not children or not collapsed_.contains(node);
  }

  [[nodiscard]] auto entryAt(Index visibleIndex) const -> const VisibleNode * {
    if (visibleIndex < 0 or static_cast<std::size_t>(visibleIndex) >= visible_.size()) {
      return nullptr;
    }
    return &visible_[static_cast<std::size_t>(visibleIndex)];
  }

  [[nodiscard]] auto rawItem(Index node) const -> Text {
    return tableCell(nodeRow(node), 0);
  }

  [[nodiscard]] auto decorateFirstCell(const Text &cell, const std::string &prefix) const -> Text {
    auto prefixText{
      cell.height() > 0 and cell.width() > 0?
      Text{prefix, cell[Vector{0, 0}].attributes}:
      Text{prefix}
    };
    if (cell.height() == 0) {
      return prefixText;
    }
    const auto prefixWidth{prefixText.width()};
    Text combined{Space, Vector{toDim(prefixWidth + cell.width()), cell.height()}};
    // Replace the character attributes without forcing a replace mix on later composite steps, so an unspecified
    // cell background still lets the table background show through.
    combined.patch(prefixText, Vector{0, 0}, AttributeMode::replace, AttributeMode::replace, AttributeMode::default_);
    combined.patch(cell, Vector{prefixWidth, 0}, AttributeMode::replace, AttributeMode::replace, AttributeMode::default_);
    return combined;
  }

  [[nodiscard]] auto decoratedRow(Index visibleIndex) const -> TableRow {
    const auto *entry{entryAt(visibleIndex)};
    if (not entry) {
      return {};
    }
    auto row{source_.row(entry->node)};
    if (entry->prefix.empty()) {
      return row;
    }
    if (row.empty()) {
      return TableRow{TableCell{Text{entry->prefix}}};
    }
    if (not row[0].isBool()) {
      row[0] = TableCell{decorateFirstCell(row[0].text(), entry->prefix)};
    }
    return row;
  }

  [[nodiscard]] auto buildPrefix(
    const std::vector<bool> &ancestors,
    bool last,
    bool hasChildren,
    bool expandedNode
  ) -> std::string {
    const auto &glyphs{this->uiStyle().tree};
    std::string prefix;
    for (const auto continues: ancestors) {
      prefix.append(continues? glyphs.vertical: glyphs.blank);
    }
    prefix.append(last? glyphs.last: glyphs.branch);
    if (hasChildren) {
      prefix.append(expandedNode? glyphs.expanded: glyphs.collapsed);
    } else {
      prefix.append(glyphs.leaf);
    }
    return prefix;
  }

  void appendVisible(
    std::vector<VisibleNode> &visible,
    Index node,
    Index parentVisible,
    std::vector<bool> &ancestors,
    bool last,
    std::set<Index> &seen
  ) {
    if (not validNode(node)) {
      throw std::out_of_range("Tree node index is out of range");
    }
    if (not seen.insert(node).second) {
      throw std::logic_error("Tree source contains a cycle or repeated node");
    }
    const auto children{source_.children(node)};
    const auto hasChildren{not children.empty()};
    const auto expandedNode{isExpanded(node, hasChildren)};
    const auto currentVisible{static_cast<Index>(visible.size())};
    visible.push_back(VisibleNode{
      node,
      parentVisible,
      hasChildren,
      expandedNode,
      buildPrefix(ancestors, last, hasChildren, expandedNode)
    });
    if (hasChildren and expandedNode) {
      ancestors.push_back(not last);
      for (std::size_t position{0}; position < children.size(); ++position) {
        appendVisible(
          visible,
          children[position],
          currentVisible,
          ancestors,
          position + 1 == children.size(),
          seen
        );
      }
      ancestors.pop_back();
    }
  }

  [[nodiscard]] auto buildVisible() -> std::vector<VisibleNode> {
    std::vector<VisibleNode> visible;
    std::vector<bool> ancestors;
    std::set<Index> seen;
    const auto roots{source_.roots()};
    for (std::size_t position{0}; position < roots.size(); ++position) {
      appendVisible(visible, roots[position], static_cast<Index>(-1), ancestors, position + 1 == roots.size(), seen);
    }
    return visible;
  }

  void rebuild(Index preferredNode, Index fallbackNode) {
    const auto previousCurrent{Table<Index>::current()};
    const auto hadRows{Table<Index>::size() > 0};
    auto next{buildVisible()};
    visible_ = std::move(next);
    Table<Index>::source(TableSource<Index>{
      [this]() -> Index {return static_cast<Index>(visible_.size());},
      [this](Index index) -> TableRow {return decoratedRow(index);}
    });
    auto target{visibleIndex(preferredNode)};
    if (target < 0 and previousCurrent >= 0 and fallbackNode >= 0) {
      target = visibleIndex(fallbackNode);
    }
    if (target >= 0) {
      Table<Index>::select(target);
    } else if (visible_.empty() or (hadRows and previousCurrent < 0)) {
      // Table::refresh() clamps a cleared selection back to row 0; restore the cleared state explicitly.
      Table<Index>::select(static_cast<Index>(-1));
    }
  }

  void pruneCollapsed() {
    const auto count{nodeCount()};
    for (auto position{collapsed_.begin()}; position != collapsed_.end();) {
      if (*position < 0 or *position >= count or source_.children(*position).empty()) {
        position = collapsed_.erase(position);
      } else {
        ++position;
      }
    }
  }

  auto changeExpanded(Index node, bool wantExpanded, const Event &event) -> bool {
    const auto changed{wantExpanded? expand(node): collapse(node)};
    if (changed) {
      this->emit(
        TreeTableEvent{
          UiEvent::causeOf(event),
          static_cast<ListIndex>(node),
          wantExpanded,
          rawItem(node)
        }
      );
    }
    return changed;
  }

  TreeTableSource<Index> source_;
  std::set<Index> collapsed_;
  std::vector<VisibleNode> visible_;
};

} // namespace jwezel::ui
