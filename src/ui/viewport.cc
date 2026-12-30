#include "viewport.hh"

#include "focus_group.hh"
#include "root.hh"
#include "widget.hh"

#include <algorithm>
#include <optional>
#include <ranges>
#include <stdexcept>

#include <term/surface.hh>

namespace jwezel::ui {

namespace {

auto isFocusable(const Widget *widget) -> bool {
  return widget and
    (widget->focusPolicy() == FocusPolicy::tab or widget->focusPolicy() == FocusPolicy::strong);
}

struct LocalStop {
  Widget *forward{};
  Widget *backward{};
  const FocusGroup *group{};
};

auto localStops(const std::vector<Widget *> &order) -> std::vector<LocalStop> {
  std::vector<LocalStop> stops;
  stops.reserve(order.size());
  for (auto *widget: order) {
    if (not isFocusable(widget)) {
      continue;
    }
    if (auto *group{widget->focusGroup()}; group) {
      if (std::ranges::any_of(stops, [group](const LocalStop &stop) {return stop.group == group;})) {
        continue;
      }
      Widget *first{};
      Widget *last{};
      for (auto *member: group->members()) {
        if (isFocusable(member)) {
          if (not first) {
            first = member;
          }
          last = member;
        }
      }
      if (first) {
        stops.push_back(LocalStop{first, last, group});
      }
      continue;
    }
    stops.push_back(LocalStop{widget, widget, nullptr});
  }
  return stops;
}

auto stopOf(const std::vector<LocalStop> &stops, const Widget *widget) -> std::optional<std::size_t> {
  const auto *group{widget->focusGroup()};
  for (std::size_t index = 0; index < stops.size(); ++index) {
    if (stops[index].forward == widget or stops[index].backward == widget) {
      return index;
    }
    if (group and stops[index].group == group) {
      return index;
    }
  }
  return std::nullopt;
}

auto placeManaged(Widget &widget, const Rectangle &area) -> void {
  if (not widget.layoutManaged() or widget.layoutParent() != nullptr) {
    return;
  }
  if (area.width() > 0 and area.height() > 0) {
    widget.move(area);
  }
}

} // namespace

ViewPort::ViewPort(
  jwezel::Surface *hostSurface,
  const Rectangle &area,
  const Char &background,
  UpdateHandler updateHandler,
  SurfaceHost *displayHost,
  const Vector &displayOrigin
):
ElementDevice{hostSurface, area, background},
buffer_{background, area.size()},
updateHandler_{std::move(updateHandler)},
displayHost_{displayHost},
displayOrigin_{displayOrigin}
{}

auto ViewPort::root() -> Root * {
  if (displayHost_ == nullptr) {
    throw std::logic_error("ViewPort has no display host");
  }
  return displayHost_->root();
}

auto ViewPort::surface() -> jwezel::Surface & {
  return content();
}

auto ViewPort::surfaceOrigin() const -> Vector {
  return Vector{0, 0};
}

auto ViewPort::contentArea() const -> Rectangle {
  return Rectangle{Vector{0, 0}, area().size()};
}

auto ViewPort::displayPosition(const Vector &surfacePosition) const -> Vector {
  if (displayHost_ == nullptr) {
    return surfacePosition;
  }
  return displayHost_->displayPosition(displayHost_->surfaceOrigin() + displayOrigin_ + surfacePosition);
}

auto ViewPort::displayArea() const -> Rectangle {
  const auto origin{displayPosition(Vector{0, 0})};
  const Rectangle result{origin, origin + area().size()};
  if (displayHost_ == nullptr) {
    return result;
  }
  if (const auto part{result & displayHost_->displayArea()}; part) {
    return *part;
  }
  return Rectangle{};
}

void ViewPort::ensure(const Rectangle &) {
  // An offscreen view port never grows the host window; its buffer grows from content updates.
}

void ViewPort::widgetAttached(Widget &widget) {
  focusOrder_.push_back(&widget);
  placeManaged(widget, contentArea());
  if (displayHost_ != nullptr) {
    displayHost_->root()->forget(widget);
  }
}

void ViewPort::widgetDetached(Widget &widget) {
  std::erase(focusOrder_, &widget);
}

auto ViewPort::addGeometryListener(GeometryListener listener) -> int {
  const auto id{nextGeometryListener_++};
  geometryListeners_.emplace_back(id, std::move(listener));
  return id;
}

void ViewPort::removeGeometryListener(int listener) {
  std::erase_if(
    geometryListeners_,
    [listener](const auto &item) {return item.first == listener;}
  );
}

auto ViewPort::first() -> Widget * {
  const auto stops{localStops(focusOrder_)};
  return stops.empty()? nullptr: stops.front().forward;
}

auto ViewPort::last() -> Widget * {
  const auto stops{localStops(focusOrder_)};
  return stops.empty()? nullptr: stops.back().backward;
}

auto ViewPort::next(Widget &current) -> Widget * {
  const auto stops{localStops(focusOrder_)};
  const auto currentStop{stopOf(stops, &current)};
  if (not currentStop) {
    return stops.empty()? nullptr: stops.front().forward;
  }
  if (*currentStop + 1 >= stops.size()) {
    return nullptr;
  }
  return stops[*currentStop + 1].forward;
}

auto ViewPort::previous(Widget &current) -> Widget * {
  const auto stops{localStops(focusOrder_)};
  const auto currentStop{stopOf(stops, &current)};
  if (not currentStop) {
    return stops.empty()? nullptr: stops.back().backward;
  }
  if (*currentStop == 0) {
    return nullptr;
  }
  return stops[*currentStop - 1].backward;
}

auto ViewPort::contains(const Widget *widget) const -> bool {
  return std::ranges::find(focusOrder_, widget) != focusOrder_.end();
}

void ViewPort::update(const jwezel::Updates &updates) {
  if (updates.empty()) {
    return;
  }
  Vector needed{buffer_.size()};
  for (const auto &item: updates) {
    const auto size{item.text.size()};
    if (item.position.x() < 0 or item.position.y() < 0 or size.x() <= 0 or size.y() <= 0) {
      continue;
    }
    needed.x() = std::max(needed.x(), toDim(item.position.x() + size.x()));
    needed.y() = std::max(needed.y(), toDim(item.position.y() + size.y()));
  }
  if (needed != buffer_.size()) {
    buffer_.resize(needed, background());
  }
  std::vector<Rectangle> areas;
  if (updateHandler_) {
    areas.reserve(updates.size());
  }
  for (const auto &item: updates) {
    const auto size{item.text.size()};
    if (item.position.x() < 0 or item.position.y() < 0 or size.x() <= 0 or size.y() <= 0) {
      continue;
    }
    buffer_.patch(item.text, item.position, AttributeMode::replace, AttributeMode::replace);
    if (updateHandler_) {
      areas.emplace_back(item.position, item.position + size);
    }
  }
  if (not areas.empty()) {
    updateHandler_(*this, areas);
  }
}

auto ViewPort::text(const Rectangle &area_) const -> Text {
  return crop(area_ == RectangleMax? contentArea(): area_);
}

auto ViewPort::crop(const Rectangle &area_) const -> Text {
  if (area_.width() <= 0 or area_.height() <= 0) {
    return Text{};
  }
  const auto part{area_ & Rectangle{Vector{0, 0}, buffer_.size()}};
  if (part and *part == area_) {
    return buffer_[*part];
  }
  Text result{background(), area_.size()};
  if (part) {
    result.patch(
      buffer_[*part],
      part->position() - area_.position(),
      AttributeMode::replace,
      AttributeMode::replace
    );
  }
  return result;
}

void ViewPort::displayOrigin(const Vector &origin) {
  displayOrigin_ = origin;
}

auto ViewPort::moveEvent(const Rectangle &area_) -> bool {
  ElementDevice::moveEvent(area_);
  layout();
  return true;
}

void ViewPort::layout() {
  const auto area_{contentArea()};
  for (auto *element: content().zorder()) {
    auto *widget{dynamic_cast<Widget *>(element)};
    if (not widget or widget->layoutParent() != nullptr) {
      continue;
    }
    if (widget->layoutManaged()) {
      placeManaged(*widget, area_);
    } else {
      widget->move(widget->bounds());
    }
  }
  const auto listeners{geometryListeners_};
  for (const auto &[id, listener]: listeners) {
    (void)id;
    listener();
  }
}

} // namespace jwezel::ui
