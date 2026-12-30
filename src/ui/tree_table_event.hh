#pragma once

#include "list_event.hh"
#include "ui_event.hh"

#include <term/text.hh>

#include <utility>

namespace jwezel::ui {

/// Notification that a tree table branch was expanded or collapsed by the user
struct TreeTableEvent: UiEvent {
  /// Describe a branch expansion change
  /// @param cause Key or mouse input that changed the branch
  /// @param node Node id of the branch
  /// @param expanded Whether the branch is expanded now
  /// @param item Copy of the raw first cell text of the branch
  TreeTableEvent(const Cause &cause, ListIndex node, bool expanded, Text item):
  UiEvent{cause},
  node_{node},
  expanded_{expanded},
  item_{std::move(item)}
  {}

  /// Get the node id of the branch
  [[nodiscard]] auto node() const -> ListIndex {return node_;}

  /// Whether the branch is expanded now
  [[nodiscard]] auto expanded() const -> bool {return expanded_;}

  /// Get the raw first cell text of the branch
  [[nodiscard]] auto item() const -> const Text & {return item_;}

  private:
  ListIndex node_;
  bool expanded_;
  Text item_;

  CLASS_ID(TreeTableEvent);
};

} // namespace jwezel::ui
