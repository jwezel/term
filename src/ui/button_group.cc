#include "button_group.hh"

#include "radio_button.hh"
#include "root.hh"

#include <algorithm>
#include <cstddef>
#include <stdexcept>

namespace jwezel::ui {

ButtonGroup::ButtonGroup(std::vector<RadioButton *> buttons) {
  for (auto *button: buttons) {
    if (not button or contains(*button)) {
      continue;
    }
    if (button->group_) {
      throw std::invalid_argument("A radio button cannot be in two button groups");
    }
  }
  try {
    for (auto *button: buttons) {
      if (button) {
        add(*button);
      }
    }
  } catch (...) {
    for (auto *button: buttons_) {
      button->group_ = nullptr;
      button->focusGroup(nullptr);
    }
    selected_ = nullptr;
    throw;
  }
}

ButtonGroup::~ButtonGroup() {
  for (auto *button: buttons_) {
    button->group_ = nullptr;
    button->focusGroup(nullptr);
  }
}

void ButtonGroup::add(RadioButton &button) {
  if (contains(button)) {
    return;
  }
  if (button.group_) {
    throw std::invalid_argument("A radio button cannot be in two button groups");
  }
  buttons_.push_back(&button);
  button.group_ = this;
  try {
    button.focusGroup(&focusGroup_);
  } catch (...) {
    button.group_ = nullptr;
    buttons_.pop_back();
    throw;
  }
  if (button.checked()) {
    if (selected_) {
      button.setChecked(false);
    } else {
      selected_ = &button;
    }
  }
}

void ButtonGroup::remove(RadioButton &button) {
  if (not contains(button)) {
    return;
  }
  const auto wasSelected{selected_ == &button};
  forget(button);
  button.focusGroup(nullptr);
  if (wasSelected) {
    button.setChecked(false);
  }
}

auto ButtonGroup::contains(const RadioButton &button) const -> bool {
  return std::ranges::find(buttons_, &button) != buttons_.end();
}

void ButtonGroup::select(RadioButton &button) {
  if (not contains(button)) {
    throw std::invalid_argument("A radio button that is not in the group cannot be selected");
  }
  if (selected_ == &button) {
    return;
  }
  if (selected_) {
    selected_->setChecked(false);
  }
  button.setChecked(true);
  selected_ = &button;
}

void ButtonGroup::clearSelection() {
  if (selected_) {
    selected_->setChecked(false);
    selected_ = nullptr;
  }
}

auto ButtonGroup::move(RadioButton &from, int direction, const Event &event) -> bool {
  const auto found{std::ranges::find(buttons_, &from)};
  if (found == buttons_.end()) {
    return false;
  }
  const auto count{static_cast<std::ptrdiff_t>(buttons_.size())};
  if (count <= 1) {
    return true;
  }
  const auto index{static_cast<std::ptrdiff_t>(found - buttons_.begin())};
  const auto step{direction > 0? std::ptrdiff_t{1}: std::ptrdiff_t{-1}};
  for (std::ptrdiff_t distance{1}; distance < count; ++distance) {
    const auto targetIndex{((index + step * distance) % count + count) % count};
    auto &target{*buttons_[static_cast<std::size_t>(targetIndex)]};
    if (not target.tabbable()) {
      continue;
    }
    if (auto *targetRoot{target.root()}; targetRoot) {
      targetRoot->focus(&target);
    }
    if (not target.checked()) {
      activate(target, event);
    }
    return true;
  }
  return true;
}

void ButtonGroup::forget(RadioButton &button) {
  if (selected_ == &button) {
    selected_ = nullptr;
  }
  std::erase(buttons_, &button);
  button.group_ = nullptr;
}

void ButtonGroup::activate(RadioButton &button, const Event &event) {
  if (selected_ == &button) {
    return;
  }
  const auto cause{UiEvent::causeOf(event)};
  auto *previous{selected_};
  if (previous) {
    previous->setChecked(false);
    previous->emitToggle(cause, false);
  }
  button.setChecked(true);
  selected_ = &button;
  button.emitToggle(cause, true);
  button.triggerActions();
}

} // namespace jwezel::ui
