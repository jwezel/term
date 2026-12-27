#pragma once

#include "element.hh"

#include <unordered_set>

namespace jwezel::ui {

using std::unordered_set;

/// An element that tracks non-owning references to its children for optional layouting.
///
/// Containers are layout helpers only. They never host widgets on a Surface, provide root/context or geometry
/// coordinates, or participate in widget lifetime. A container never owns or deletes its children; each child must
/// be destroyed before the container, and the child's destructor unregisters it from its layout parent.
struct Container: ui::Element {

  /// Create a container, optionally nested under another layout container.
  /// @param parent The parent layout container, or null for a detached container.
  explicit Container(Container *parent=nullptr);

  /// Register a child for layout without taking ownership.
  virtual auto add(Element &child) -> Container & {
    children_.insert(&child);
    child.layoutParent(this);
    return *this;
  }

  ///
  /// Remove a child; called when the child is destroyed
  virtual void remove(Element &child) {
    children_.erase(&child);
    if (child.layoutParent() == this) {
      child.layoutParent(nullptr);
    }
  }

  ///
  /// A child may have a different preferred size now; hand this up to the container that lays this one out
  void layoutChanged() override {
    if (auto *container{layoutParent()}; container) {
      container->layoutChanged();
    }
  }

  /// Get the non-owning references to the children currently in this container.
  [[nodiscard]] auto children() const -> const unordered_set<Element *> & {return children_;}

  private:
  unordered_set<Element *> children_;
};
} // namespace jwezel::ui
