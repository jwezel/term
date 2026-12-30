#pragma once

#include "list_source.hh"
#include "table_source.hh"

#include <algorithm>
#include <concepts>
#include <functional>
#include <memory>
#include <stdexcept>
#include <tuple>
#include <utility>
#include <vector>

namespace jwezel::ui {

/// A hierarchical table node for vector-backed tree sources
///
/// Node ids are vector positions. `children` lists direct children by node id in display order; roots are the nodes
/// that no other node lists as a child, in node order.
///
/// @tparam     Index  The node index type
template<std::signed_integral Index = TableIndex>
struct TreeTableNode {
  TableRow cells;              ///< The row cells
  std::vector<Index> children; ///< Direct child node ids, in display order
};

/// Whether a type is a tree table source
template<class S>
concept TreeTableSourceLike =
  std::signed_integral<SourceIndex<S>> and
  requires(const S &source, SourceIndex<S> index) {
    { source.row(index) } -> TableRowLike;
    { source.roots() } -> std::convertible_to<std::vector<SourceIndex<S>>>;
    { source.children(index) } -> std::convertible_to<std::vector<SourceIndex<S>>>;
  };

/// @cond
namespace tree_detail {

template<std::signed_integral Index>
auto vectorRoots(const std::vector<TreeTableNode<Index>> &nodes) -> std::vector<Index> {
  const auto count{toListIndex<Index>(nodes.size())};
  std::vector<bool> referenced(static_cast<std::size_t>(std::max<Index>(0, count)), false);
  for (const auto &node: nodes) {
    for (const auto child: node.children) {
      if (child >= 0 and child < count) {
        referenced[static_cast<std::size_t>(child)] = true;
      }
    }
  }
  std::vector<Index> roots;
  roots.reserve(static_cast<std::size_t>(std::max<Index>(0, count)));
  for (Index index{0}; index < count; ++index) {
    if (not referenced[static_cast<std::size_t>(index)]) {
      roots.push_back(index);
    }
  }
  if (not nodes.empty() and roots.empty()) {
    throw std::logic_error("Tree source contains a cycle");
  }
  return roots;
}

template<std::signed_integral Index>
auto vectorViewFunctions(const std::vector<TreeTableNode<Index>> &nodes) -> std::tuple<
  std::function<Index()>,
  std::function<TableRow(Index)>,
  std::function<std::vector<Index>()>,
  std::function<std::vector<Index>(Index)>
> {
  return {
    [&nodes] { return toListIndex<Index>(nodes.size()); },
    [&nodes](Index index) { return nodes.at(static_cast<std::size_t>(index)).cells; },
    [&nodes] { return vectorRoots(nodes); },
    [&nodes](Index index) { return nodes.at(static_cast<std::size_t>(index)).children; }
  };
}

template<std::signed_integral Index>
auto ownedVectorFunctions(std::vector<TreeTableNode<Index>> nodes) -> std::tuple<
  std::function<Index()>,
  std::function<TableRow(Index)>,
  std::function<std::vector<Index>()>,
  std::function<std::vector<Index>(Index)>
> {
  auto owner{std::make_shared<const std::vector<TreeTableNode<Index>>>(std::move(nodes))};
  return {
    [owner] { return toListIndex<Index>(owner->size()); },
    [owner](Index index) { return owner->at(static_cast<std::size_t>(index)).cells; },
    [owner] { return vectorRoots(*owner); },
    [owner](Index index) { return owner->at(static_cast<std::size_t>(index)).children; }
  };
}

} // namespace tree_detail
/// @endcond

/// A tree table source as a value: hierarchy topology and rows owned by the widget
///
/// The source exposes a total node count, node rows, ordered root ids, and ordered direct child ids. Constructors
/// that take a reference keep a weak reference; the source must outlive the tree table. A vector lvalue is a
/// non-owning view whose topology is fixed, and an rvalue vector is owned. Use `owned()` to copy an lvalue vector
/// into an owned source.
///
/// @tparam     Index  The node index type
template<std::signed_integral Index = TableIndex>
class TreeTableSource {
  public:
  /// Function that reports the total number of nodes.
  using SizeFunction = std::function<Index()>;

  /// Function that returns one node row.
  using RowFunction = std::function<TableRow(Index)>;

  /// Function that returns the ordered root node ids.
  using RootsFunction = std::function<std::vector<Index>()>;

  /// Function that returns the ordered direct child node ids of a node.
  using ChildrenFunction = std::function<std::vector<Index>(Index)>;

  TreeTableSource() = default;

  /// Create a tree table source from topology and row functions
  ///
  /// @param[in]  size      The function that reports the total number of nodes
  /// @param[in]  row       The function that returns one node row
  /// @param[in]  roots     The function that returns the ordered roots
  /// @param[in]  children  The function that returns a node's ordered children
  TreeTableSource(
    SizeFunction size,
    RowFunction row,
    RootsFunction roots,
    ChildrenFunction children
  ):
  size_{std::move(size)},
  row_{std::move(row)},
  roots_{std::move(roots)},
  children_{std::move(children)}
  {}

  /// Create a non-owning source view of vector-backed nodes
  ///
  /// The vector must outlive the tree table, and its topology must stay fixed.
  ///
  /// @param[in]  nodes  The nodes
  explicit TreeTableSource(const std::vector<TreeTableNode<Index>> &nodes):
  TreeTableSource{tree_detail::vectorViewFunctions(nodes)}
  {}

  /// Create a source that owns vector-backed nodes
  ///
  /// @param[in]  nodes  The nodes
  explicit TreeTableSource(std::vector<TreeTableNode<Index>> &&nodes):
  TreeTableSource{tree_detail::ownedVectorFunctions(std::move(nodes))}
  {}

  /// Create a source that owns a copy of vector-backed nodes
  ///
  /// @param[in]  nodes  The nodes
  [[nodiscard]] static auto owned(std::vector<TreeTableNode<Index>> nodes) -> TreeTableSource {
    return TreeTableSource{std::move(nodes)};
  }

  /// Adapt a duck-typed tree source
  ///
  /// The source must outlive the tree table. Its `size()` return type must match the index type.
  ///
  /// @param[in]  source  The source
  template<class S>
    requires TreeTableSourceLike<S> and std::same_as<SourceIndex<S>, Index>
  explicit TreeTableSource(const S &source):
  size_{[&source] { return source.size(); }},
  row_{[&source](Index index) { return toTableRow(source.row(index)); }},
  roots_{[&source] { return std::vector<Index>{source.roots()}; }},
  children_{[&source](Index index) { return std::vector<Index>{source.children(index)}; }}
  {}

  /// Get the total number of nodes
  [[nodiscard]] auto size() const -> Index {
    return size_? size_(): Index{0};
  }

  /// Get one node row
  ///
  /// The index must be in `[0, size())`; the source defines what happens otherwise.
  [[nodiscard]] auto row(Index index) const -> TableRow {
    return row_? row_(index): TableRow{};
  }

  /// Get the ordered root node ids
  [[nodiscard]] auto roots() const -> std::vector<Index> {
    return roots_? roots_(): std::vector<Index>{};
  }

  /// Get the ordered direct child node ids of a node
  [[nodiscard]] auto children(Index index) const -> std::vector<Index> {
    return children_? children_(index): std::vector<Index>{};
  }

  private:
  /// Create a source from a function tuple
  ///
  /// @param[in]  functions  The size, row, roots, and children functions
  explicit TreeTableSource(
    std::tuple<SizeFunction, RowFunction, RootsFunction, ChildrenFunction> functions
  ):
  size_{std::move(std::get<0>(functions))},
  row_{std::move(std::get<1>(functions))},
  roots_{std::move(std::get<2>(functions))},
  children_{std::move(std::get<3>(functions))}
  {}

  SizeFunction size_;
  RowFunction row_;
  RootsFunction roots_;
  ChildrenFunction children_;
};

/// A tree table source that is an object with virtual functions, for run-time polymorphism
///
/// Construct `TreeTableSource` from it by reference; the source must outlive the tree table.
///
/// @tparam     Index  The node index type
template<std::signed_integral Index = TableIndex>
struct TreeTableSourceInterface {
  virtual ~TreeTableSourceInterface() = default;

  [[nodiscard]] virtual auto size() const -> Index = 0;

  [[nodiscard]] virtual auto row(Index index) const -> TableRow = 0;

  [[nodiscard]] virtual auto roots() const -> std::vector<Index> = 0;

  [[nodiscard]] virtual auto children(Index index) const -> std::vector<Index> = 0;
};

/// Deduce the node index type of vector-backed nodes
template<std::signed_integral Index>
TreeTableSource(const std::vector<TreeTableNode<Index>> &) -> TreeTableSource<Index>;

/// Deduce the node index type of owned vector-backed nodes
template<std::signed_integral Index>
TreeTableSource(std::vector<TreeTableNode<Index>> &&) -> TreeTableSource<Index>;

/// Deduce the node index type of a duck-typed tree source
template<class S>
  requires TreeTableSourceLike<S>
TreeTableSource(const S &) -> TreeTableSource<SourceIndex<S>>;

/// Deduce the node index type of a four-function source
template<class Size, class Row, class Roots, class Children>
TreeTableSource(Size, Row, Roots, Children) -> TreeTableSource<std::invoke_result_t<Size>>;

} // namespace jwezel::ui
