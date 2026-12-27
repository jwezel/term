#include "focus_group.hh"
#include "focus_scope.hh"
#include "root.hh"
#include "widget.hh"

#include <term/keyboard.hh>
#include <term/surface.hh>
#include <term/term_interface.hh>

#include <algorithm>
#include <optional>
#include <stdexcept>
#include <utility>
#include <vector>

namespace jwezel::ui {

Root::Root(jwezel::Window &host, const ColorStyle *colors, const UiStyle *style):
host_{host},
colors_{colors},
style_{style}
{
  host_.inputHandler(this);
}

Root::~Root() {
  host_.inputHandler(nullptr);
}

auto Root::active() const -> bool {
  return host_.terminal()->focus() == &host_;
}

auto Root::colors() const -> const ColorStyle & {
  return colors_? *colors_: defaultColorStyle();
}

void Root::colors(const ColorStyle *colors) {
  colors_ = colors;
  restyle();
}

auto Root::style() const -> const UiStyle & {
  return style_? *style_: defaultUiStyle();
}

void Root::style(const UiStyle *style) {
  style_ = style;
  restyle();
}

auto Root::surface() -> jwezel::Surface & {
  return client().content();
}

auto Root::displayPosition(const Vector &surfacePosition) const -> Vector {
  return surfacePosition + host_.area().position();
}

auto Root::displayArea() const -> Rectangle {
  const auto origin{displayOrigin()};
  return Rectangle{origin, origin + content().size()};
}

void Root::restyle() {
  for (auto *widget: chain_) {
    if (widget) {
      widget->restyle();
    }
  }
}

void Root::focus(Widget *widget) {
  if (widget and not reachable(*widget)) {
    return;
  }
  auto *previous{focus_};
  focus_ = widget;
  if (previous and previous != widget) {
    previous->focusChanged(false);
  }
  updateCaret();
  if (widget and previous != widget) {
    widget->focusChanged(true);
  }
}

void Root::updateCaret() {
  host_.terminal()->caret(host_, focus_, focus_? focus_->caret(): std::nullopt);
}

void Root::enroll(Widget &widget) {
  if (not enrolled(widget)) {
    entries_.push_back(FocusEntry{&widget});
    chain_.push_back(&widget);
  }
}

auto Root::enrolled(const Widget &widget) const -> bool {
  return std::ranges::find(chain_, &widget) != chain_.end();
}

void Root::addFocusScope(FocusScope &scope, Widget &owner) {
  if (std::ranges::find_if(scopeAttachments_, [&scope](const ScopeAttachment &item) {return item.scope == &scope;}) !=
      scopeAttachments_.end()) {
    return;
  }
  const auto isRootWidget{
    std::ranges::find_if(entries_, [&owner](const FocusEntry &entry) {return entry.widget == &owner;}) != entries_.end()
  };
  FocusScope *parent{};
  if (not isRootWidget) {
    for (const auto &attachment: scopeAttachments_) {
      if (attachment.scope->contains(&owner)) {
        parent = attachment.scope;
      }
    }
    if (not parent) {
      throw std::invalid_argument("A focus scope owner must be in the window");
    }
  }
  scopeAttachments_.push_back(ScopeAttachment{&scope, &owner, parent});
}

auto Root::scopeContainsDeep(const FocusScope &scope, const Widget *widget) const -> bool {
  if (scope.contains(widget)) {
    return true;
  }
  for (const auto &attachment: scopeAttachments_) {
    if (attachment.parent == &scope and scopeContainsDeep(*attachment.scope, widget)) {
      return true;
    }
  }
  return false;
}

auto Root::scopeActiveDeep(const FocusScope &scope, const Widget *widget) const -> bool {
  if (scope.active(widget)) {
    return true;
  }
  for (const auto &attachment: scopeAttachments_) {
    if (attachment.parent == &scope and scope.active(attachment.owner) and
        scopeActiveDeep(*attachment.scope, widget)) {
      return true;
    }
  }
  return false;
}

void Root::eraseScopeScopes(const std::vector<FocusScope *> &scopes) {
  std::vector<FocusScope *> doomed{scopes};
  for (std::size_t index = 0; index < doomed.size(); ++index) {
    for (const auto &attachment: scopeAttachments_) {
      if (attachment.parent == doomed[index] and
          std::ranges::find(doomed, attachment.scope) == doomed.end()) {
        doomed.push_back(attachment.scope);
      }
    }
  }
  std::erase_if(
    scopeAttachments_,
    [&doomed](const ScopeAttachment &attachment) {
      return std::ranges::find(doomed, attachment.scope) != doomed.end();
    }
  );
}

void Root::removeFocusScope(FocusScope &scope) {
  if (focus_ and scopeContainsDeep(scope, focus_)) {
    focus(nullptr);
  }
  eraseScopeScopes({&scope});
}

void Root::rebuildChain() {
  chain_.clear();
  for (const auto &entry: entries_) {
    if (entry.widget) {
      chain_.push_back(entry.widget);
    }
  }
}

auto Root::flatFocusStops() -> std::vector<FocusStop> {
  std::vector<FocusStop> stops;
  expandTopLevel(stops);
  return stops;
}

void Root::expandAttachments(Widget &owner, std::vector<FocusStop> &stops) {
  for (const auto &attachment: scopeAttachments_) {
    if (attachment.owner == &owner) {
      expandScope(*attachment.scope, stops);
    }
  }
}

void Root::expandScope(FocusScope &scope, std::vector<FocusStop> &stops) {
  std::vector<Widget *> forwards;
  for (auto *current{scope.first()}; current;) {
    if (std::ranges::find(forwards, current) != forwards.end()) {
      break;
    }
    forwards.push_back(current);
    current = scope.next(*current);
  }
  for (std::size_t index = 0; index < forwards.size(); ++index) {
    auto *forward{forwards[index]};
    Widget *backward{forward};
    if (index + 1 < forwards.size()) {
      if (auto *previous{scope.previous(*forwards[index + 1])}; previous) {
        backward = previous;
      }
    } else if (auto *last{scope.last()}; last) {
      backward = last;
    }
    stops.push_back(FocusStop{forward, backward, forward->focusGroup()});
    expandAttachments(*forward, stops);
  }
}

void Root::expandTopLevel(std::vector<FocusStop> &stops) {
  std::vector<const FocusGroup *> seenGroups;
  for (const auto &entry: entries_) {
    auto *widget{entry.widget};
    if (not widget) {
      continue;
    }
    if (auto *group{widget->focusGroup()}; group) {
      if (std::ranges::find(seenGroups, group) != seenGroups.end()) {
        continue;
      }
      seenGroups.push_back(group);
      auto *first{group->first()};
      auto *last{group->last()};
      if (first) {
        stops.push_back(FocusStop{first, last? last: first, group, true});
        for (auto *member: group->members()) {
          if (member) {
            expandAttachments(*member, stops);
          }
        }
      }
      continue;
    }
    stops.push_back(FocusStop{widget, widget, nullptr, widget->tabbable()});
    expandAttachments(*widget, stops);
  }
}

auto Root::reachable(const Widget &widget) -> bool {
  if (std::ranges::find(chain_, &widget) != chain_.end()) {
    return true;
  }
  for (const auto &attachment: scopeAttachments_) {
    if (attachment.parent == nullptr and scopeActiveDeep(*attachment.scope, &widget)) {
      return true;
    }
  }
  return false;
}

void Root::step(int direction) {
  const auto stops{flatFocusStops()};
  const auto count{stops.size()};
  if (count == 0) {
    return;
  }
  std::optional<std::size_t> current;
  if (focus_) {
    for (std::size_t index = 0; index < count; ++index) {
      const auto &stop{stops[index]};
      if (
        stop.forward == focus_ or stop.backward == focus_ or
        (stop.group and focus_->focusGroup() == stop.group)
      ) {
        current = index;
        break;
      }
    }
  }
  // From nowhere, the next one is the first and the previous one the last
  const auto start{
    current?
      *current:
      (direction > 0? count - 1: 0)
  };
  for (std::size_t distance = 1; distance <= count; ++distance) {
    const auto index{(start + (direction > 0? distance: count - distance)) % count};
    const auto &stop{stops[index]};
    if (not stop.candidate) {
      continue;
    }
    auto *candidate{direction > 0? stop.forward: stop.backward};
    if (not candidate) {
      continue;
    }
    if (candidate != focus_) {
      focus(candidate);
    }
    return;
  }
}

void Root::focusNext() {
  step(1);
}

void Root::focusPrevious() {
  step(-1);
}

void Root::tabOrder(Widget &first, Widget &second) {
  const auto from{
    std::ranges::find_if(entries_, [&second](const FocusEntry &entry) {return entry.widget == &second;})
  };
  if (
    std::ranges::find_if(entries_, [&first](const FocusEntry &entry) {return entry.widget == &first;}) ==
      entries_.end() or
    from == entries_.end()
  ) {
    throw std::invalid_argument("A widget that is not in the window cannot be put in order");
  }
  if (&first == &second) {
    return;
  }
  auto entry{*from};
  entries_.erase(from);
  const auto target{
    std::ranges::find_if(entries_, [&first](const FocusEntry &item) {return item.widget == &first;})
  };
  entries_.insert(target + 1, entry);
  rebuildChain();
}

void Root::tabOrder(const std::vector<Widget *> &order) {
  for (std::size_t index = 1; index < order.size(); ++index) {
    tabOrder(*order[index - 1], *order[index]);
  }
}

void Root::forget(Widget &widget) {
  std::vector<FocusScope *> ownedScopes;
  for (const auto &attachment: scopeAttachments_) {
    if (attachment.owner == &widget) {
      ownedScopes.push_back(attachment.scope);
    }
  }
  if (not ownedScopes.empty()) {
    if (focus_) {
      for (auto *scope: ownedScopes) {
        if (scopeContainsDeep(*scope, focus_)) {
          focus_ = nullptr;
          updateCaret();
          break;
        }
      }
    }
    eraseScopeScopes(ownedScopes);
  }
  std::erase_if(entries_, [&widget](const FocusEntry &entry) {return entry.widget == &widget;});
  rebuildChain();
  if (grab_ == &widget) {
    grab_ = nullptr;
  }
  if (focus_ == &widget) {
    focus_ = nullptr; // no notification: the widget is on its way out
    updateCaret();
  }
}

auto Root::layout() -> void {
  const auto area{content()};
  for (auto *element: client().content().zorder()) {
    auto *widget{dynamic_cast<Widget *>(element)};
    if (not widget or widget->root() != this or widget->layoutParent() != nullptr) {
      continue;
    }
    if (not widget->layoutManaged()) {
      widget->move(widget->bounds());
    } else if (area.width() > 0 and area.height() > 0) {
      widget->move(area);
    }
  }
  const auto listeners{geometryListeners_};
  for (const auto &[id, listener]: listeners) {
    (void)id;
    listener();
  }
  updateCaret();
}

void Root::widgetAttached(Widget &widget) {
  if (widget.layoutManaged()) {
    if (widget.layoutParent() == nullptr) {
      const auto area{content()};
      if (area.width() > 0 and area.height() > 0) {
        widget.move(area);
      }
    }
  } else {
    ensure(widget.bounds()); // the host window must be large enough to show the area
    layout(); // place all elements again, in case the host window has grown
  }
}

auto Root::addGeometryListener(GeometryListener listener) -> int {
  const auto id{nextGeometryListener_++};
  geometryListeners_.emplace_back(id, std::move(listener));
  return id;
}

void Root::removeGeometryListener(int listener) {
  std::erase_if(
    geometryListeners_,
    [listener](const auto &item) {return item.first == listener;}
  );
}

void Root::move(const Rectangle &area) {
  host_.jwezel::Window::move(area); // the elements follow in handleGeometry
}

void Root::ensure(const Rectangle &area) {
  host_.terminal()->expand(displayOrigin() + area.position2());
}

void Root::handleGeometry(const Rectangle &/*previous*/) {
  layout();
}

void Root::handleFocus() {
  updateCaret();
  if (focus_) {
    focus_->focusChanged(true);
  }
}

void Root::handleBlur() {
  if (focus_) {
    focus_->focusChanged(false);
  }
}

///
/// Whether any part of the widget shows on the display
///
/// A widget is covered where an element of its own window covers it, which its fragments already say,
/// and where another window covers the window. The widget is visible where a fragment of it, mapped to
/// the display, overlaps a visible fragment of the window.
///
auto Root::visible(const Widget &widget) const -> bool {
  // Widget fragments are in their immediate host's surface coordinates. Map them to the display, clip them to the
  // host's visible area (a ViewPort clips to its content size) and compare with the visible fragments of this root's
  // window, so covered fragments and covered hosts do not count.
  const auto &host{widget.surfaceHost()};
  const auto clip{host.displayArea()};
  for (const auto &widgetFragment: widget.fragments()) {
    const auto at{host.displayPosition(widgetFragment.area.position())};
    const Rectangle shown{at, at + widgetFragment.area.size()};
    const auto visible{shown & clip};
    if (not visible) {
      continue;
    }
    for (const auto &windowFragment: host_.fragments()) {
      if (windowFragment.area.intersects(*visible)) {
        return true;
      }
    }
  }
  return false;
}

auto Root::handleEvent(const Event &event) -> bool {
  if (event.type() == MouseMoveEvent::type_ or event.type() == MouseButtonEvent::type_) {
    const auto position{event.as<MouseEvent>().position()};
    const auto *buttonEvent{event.get<MouseButtonEvent>()};
    const auto wasCapturing{capture_.active()};
    const auto change{buttonEvent? capture_.track(*buttonEvent): MouseCapture::Change::none};
    Widget *widget{};
    bool own{true};
    if (wasCapturing and change != MouseCapture::Change::began) {
      // A mouse button is down: the motion and the release belong to the press, wherever the mouse is
      widget = grab_;
    } else {
      // Mouse input only concerns what is visible at the position: nothing covered
      // by another element, and nothing of another window. A click that finds no widget is on the frame, on the
      // empty client area, or on the underlay beneath the widgets: it is this window's own, because the terminal
      // routes it here only when the window is what shows there
      const auto windowPosition{position - host_.area().position()};
      const auto *fragment{client().content().find(windowPosition)};
      auto *element{fragment? fragment->element: nullptr};
      widget = dynamic_cast<Widget *>(element);
      own = not widget or widget->root() == this;
      if (not own) {
        widget = nullptr;
      }
    }
    auto *target{widget? widget->eventTarget(): nullptr};
    if (change == MouseCapture::Change::began) {
      grab_ = widget;
      if (own) {
        // Click to focus: the widget that was hit and the window it is in. The target may belong to another root,
        // like the control of a widget in a popup window: it is focused in its own root, and the window that is
        // clicked keeps the terminal focus, which the owner of a transient popup is already.
        auto &targetRoot{target? *target->root(): *this};
        if (targetRoot.focus_ and targetRoot.focus_ != target) {
          targetRoot.focus_->pressedElsewhere();
        }
        if (target and target->clickable()) {
          targetRoot.focus(target);
        }
        host_.terminal()->focus(&host_);
      }
    }
    // A handler may close a popup window, which destroys this root while its event handling is on the stack: nothing
    // of this root may be touched after the event is dispatched. The grab is cleared before, for the end of a
    // press-and-release sequence, which is not read again until the next one begins.
    if (change == MouseCapture::Change::ended) {
      grab_ = nullptr;
    }
    const auto handled{target? target->event(event): false};
    return handled;
  }
  // Other input goes to the focused widget, unless it is completely covered
  auto handled{false};
  if (focus_ and visible(*focus_)) {
    handled = focus_->event(event);
  }
  if (not handled and event.type() == KeyEvent::type_) {
    handled = handleKey(event);
  }
  return handled;
}

auto Root::handleKey(const Event &event) -> bool {
  const auto key{event.as<KeyEvent>().key()};
  // What the focused widget offers, then what the window offers, then what is always there
  if (focus_ and focus_->triggerShortcut(key)) {
    return true;
  }
  if (triggerShortcut(key)) {
    return true;
  }
  if (key == Key::Tab) {
    focusNext();
    return true;
  }
  if (key == Key::ShiftTab) {
    focusPrevious();
    return true;
  }
  return false;
}

} // namespace jwezel::ui
