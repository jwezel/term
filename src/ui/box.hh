#pragma once

#include "container.hh"

#include <vector>

#include <term/geometry.hh>

namespace jwezel::ui {

struct SurfaceHost;

/// How a box sizes a child along its main axis.
enum class LayoutSize: u1 {
  stretch, ///< The child gets a share of the room, according to its weight
  fit      ///< The child gets the size it asks for (`Element::preferredSize()`)
};

/// Where a box places a child across its cross axis.
///
/// A child that is not stretched across the cross axis gets its preferred size there, and is placed at the
/// beginning, in the middle or at the end of the room it has.
enum class LayoutAlign: u1 {
  stretch, ///< The child fills the cross axis (the default)
  begin,   ///< The preferred size, at the top or at the left
  center,  ///< The preferred size, in the middle
  end      ///< The preferred size, at the bottom or at the right
};

///
/// Layout policy for a `Box`.
///
/// The layout is supplied to the box constructor and fixed for its lifetime. Per-child vectors are indexed by child
/// insertion order; entries beyond each vector's length use that property's default.
struct BoxLayout {
  std::vector<double> weights; ///< Relative main-axis share per stretching child; missing entries default to 1.
  std::vector<LayoutSize> sizes; ///< Main-axis sizing per child; missing entries default to `stretch`.
  std::vector<LayoutAlign> alignments; ///< Cross-axis alignment per child; missing entries default to `stretch`.
  int spacing = 0; ///< Empty cells between adjacent children along the main axis.
  int padding = 0; ///< Inset on all sides between the box bounds and its content area.
};

/// Direction in which a box arranges its children.
enum class Orientation {
  horizontal, ///< Left to right; width is the main axis.
  vertical    ///< Top to bottom; height is the main axis.
};

/// Optional layout container that arranges children along one axis.
///
/// A Box never hosts widgets or provides a Surface/root context: widgets are constructed with their SurfaceHost and
/// added with `add()`. Children are laid out in insertion order. Stretch children divide remaining main-axis space
/// by weight; fit children request their preferred size. If fit children exceed the available space, earlier
/// children receive space first. A child's preferred size also controls its cross-axis size when alignment is not
/// `stretch`. All widgets and nested boxes added to a root-level box must be attached to the same SurfaceHost; a
/// layout assigns areas in that host's coordinate space and does not translate between hosts.
struct Box: Container {

  /// Create a root-level optional layout helper; it subscribes to the host's geometry while it has no layout parent
  /// and never becomes a widget host. Once added to another layout container, that parent owns its area.
  /// @param host Surface host whose content area and geometry drive this layout; it must outlive this box.
  /// @param area The box area relative to the host content, or `RectangleDefault` to fill the host content.
  /// @param layout Per-child sizing/alignment plus spacing and padding.
  /// @param orientation Horizontal or vertical arrangement.
  Box(SurfaceHost &host, const Rectangle &area, const BoxLayout &layout, Orientation orientation);

  /// Create a nested layout box managed by another layout container.
  /// @param parent Parent layout container; it must outlive this box.
  /// @param area The box area, usually `RectangleDefault` for parent-managed sizing.
  /// @param layout Per-child sizing/alignment plus spacing and padding.
  /// @param orientation Horizontal or vertical arrangement.
  Box(Container &parent, const Rectangle &area, const BoxLayout &layout, Orientation orientation);

  Box(const Box &) = delete;

  Box(Box &&) = delete;

  auto operator=(const Box &) -> Box & = delete;

  auto operator=(Box &&) -> Box & = delete;

  ~Box() override;

  auto add(Element &child) -> Container & override;

  ///
  /// Remove a child and lay out the remaining children again
  void remove(Element &child) override;

  ///
  /// Move box to a new area and lay out all children again
  ///
  /// @param[in]  area  The new area
  void move(const Rectangle &area) override;

  /// Recompute the position and size of every child from the current bounds and layout policy.
  void layout();

  ///
  /// The size the box would like to have: its children, one after the other along the main axis
  [[nodiscard]] auto preferredSize() -> Vector override;

  /// Re-layout children after a child's preferred size changes, then notify the parent.
  void layoutChanged() override;

  /// Get the box's assigned area relative to its root.
  [[nodiscard]] auto bounds() -> Rectangle override {return area_;}

  /// Get the direction in which this box arranges its children.
  [[nodiscard]] auto orientation() const -> Orientation {return orientation_;}

  private:
  [[nodiscard]] auto weight(Dim index) const -> double;

  [[nodiscard]] auto sizing(Dim index) const -> LayoutSize;

  [[nodiscard]] auto alignment(Dim index) const -> LayoutAlign;

  Rectangle area_;
  BoxLayout layout_;
  Orientation orientation_;
  SurfaceHost *host_{}; // weak reference; null for nested boxes
  int geometryListener_{0};
  std::vector<Element *> ordered_; // weak references, in addition order
};

} // namespace jwezel::ui
