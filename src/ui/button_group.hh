#pragma once

#include "focus_group.hh"

#include <term/event.hh>

#include <vector>

namespace jwezel::ui {

struct RadioButton;

/// A non-owning group of mutually exclusive radio buttons
///
/// The group does not own the buttons or define their layout; each button remains a value owned by the application
/// and can be placed by ordinary layout containers. Adding a `RadioButton` makes the group's `FocusGroup` treat all
/// members as one Tab stop. Arrow keys on a focused member move focus and selection to the next or previous member,
/// wrapping at the ends. User selection emits `ToggleEvent{true}` on the new button and `ToggleEvent{false}` on the
/// previously selected button; programmatic `select()`/`clearSelection()`/`checked()` changes are silent and trigger
/// no actions.
///
/// Members are weak references: a destroyed radio leaves the group, and destroying the group clears the members'
/// group pointers and focus-group membership.
struct ButtonGroup {
  ButtonGroup() = default;

  /// Create a group with radio buttons, in order
  ///
  /// @param      buttons  The buttons; each is added in order
  explicit ButtonGroup(std::vector<RadioButton *> buttons);

  ButtonGroup(const ButtonGroup &) = delete;

  ButtonGroup(ButtonGroup &&) = delete;

  auto operator=(const ButtonGroup &) -> ButtonGroup & = delete;

  auto operator=(ButtonGroup &&) -> ButtonGroup & = delete;

  ~ButtonGroup();

  /// Add a radio button at the end; does nothing if it is in the group already
  ///
  /// If the group already has a selected button, a checked added button is silently unchecked so the existing
  /// selection is kept. If the group has no selection, a checked added button becomes the selection.
  ///
  /// @param      button  The radio button
  ///
  /// @throws     std::invalid_argument if the button is already in another group
  void add(RadioButton &button);

  /// Remove a radio button and clear it from the focus group; does nothing if it is not a member
  ///
  /// @param      button  The radio button
  void remove(RadioButton &button);

  [[nodiscard]] auto contains(const RadioButton &button) const -> bool;

  /// Get the members, in order
  [[nodiscard]] auto buttons() const -> const std::vector<RadioButton *> & {return buttons_;}

  /// Get the selected radio button, or nullptr when none is selected
  [[nodiscard]] auto selected() const -> RadioButton * {return selected_;}

  /// Select a member without notification or actions
  ///
  /// @throws     std::invalid_argument if the button is not in the group
  void select(RadioButton &button);

  /// Clear the selection without notification or actions
  void clearSelection();

  /// Get the focus group that makes the members one Tab stop
  [[nodiscard]] auto focusGroup() -> FocusGroup & {return focusGroup_;}

  /// Move focus and selection to the next or previous member, wrapping at the ends
  ///
  /// @param      from       The focused member
  /// @param[in]  direction  Positive for the next member, non-positive for the previous one
  /// @param[in]  event      The input that moves the selection
  ///
  /// @return     True if the member belongs to the group and the key was consumed
  auto move(RadioButton &from, int direction, const Event &event) -> bool;

  private:
  friend struct RadioButton;

  void forget(RadioButton &button);

  void activate(RadioButton &button, const Event &event);

  std::vector<RadioButton *> buttons_; // weak references, in order
  RadioButton *selected_{nullptr}; // weak reference
  FocusGroup focusGroup_;
};

} // namespace jwezel::ui
