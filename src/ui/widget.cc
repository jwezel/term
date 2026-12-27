#include "container.hh"
#include "focus_group.hh"
#include "root.hh"
#include "surface_host.hh"
#include "widget.hh"

#include <term/geometry.hh>
#include <term/surface.hh>

#include <exception>
#include <utility>

namespace jwezel::ui {

// The background of the widget, which is the one of the window unless it has one of its own
auto resolvedBackground(const Char &background, SurfaceHost &host) -> Char {
  return background == InheritBackground? host.root()->host().background(): background;
}

Widget::Widget(const Rectangle &area, const Char &background, SurfaceHost &host):
TextElement{
  &host.surface(),
  area == RectangleDefault? area: area + host.surfaceOrigin(),
  resolvedBackground(background, host)
},
ui::Element{nullptr},
host_{&host},
bounds_{area}
{
  layoutManaged(area == RectangleDefault);
  auto *root{host.root()};
  root->enroll(*this);
  host.widgetAttached(*this);
  if (not root->focus() and root->enrolled(*this)) {
    root->focus(this);
  }
}

auto Widget::root() -> Root * {
  return host_->root();
}

auto Widget::surfaceHost() -> SurfaceHost & {
  return *host_;
}

auto Widget::surfaceHost() const -> const SurfaceHost & {
  return *host_;
}

void Widget::expose() {
  emit(ExposeEvent{});
}

Widget::~Widget() {
  if (focusGroup_) {
    focusGroup_->forget(*this);
  }
  host_->widgetDetached(*this);
  try {
    root()->forget(*this);
  } catch (const std::exception &) { // no root to tell
  }
}

void Widget::focusGroup(FocusGroup *group) {
  if (focusGroup_ == group) {
    return;
  }
  if (focusGroup_) {
    focusGroup_->remove(*this);
  }
  focusGroup_ = group;
  if (group) {
    group->add(*this);
  }
}

void Widget::move(const Rectangle &area) {
  host_->ensure(area); // the host must be able to show the area
  TextElement::move(area + host_->surfaceOrigin());
}

void Widget::horizontalAlignment(ContentAlignment alignment) {
  if (horizontalAlignment_ == alignment) {
    return;
  }
  horizontalAlignment_ = alignment;
  render();
}

void Widget::verticalAlignment(ContentAlignment alignment) {
  if (verticalAlignment_ == alignment) {
    return;
  }
  verticalAlignment_ = alignment;
  render();
}

void Widget::contentAlignment(ContentAlignment horizontal, ContentAlignment vertical) {
  if (horizontalAlignment_ == horizontal and verticalAlignment_ == vertical) {
    return;
  }
  horizontalAlignment_ = horizontal;
  verticalAlignment_ = vertical;
  render();
}

auto Widget::inputWindow() -> jwezel::Window * {
  return &root()->host();
}

auto Widget::tabbable() -> bool {
  return (focusPolicy_ == FocusPolicy::tab or focusPolicy_ == FocusPolicy::strong) and root()->visible(*this);
}

void Widget::focusPolicy(FocusPolicy policy) {
  focusPolicy_ = policy;
  auto *root{this->root()};
  if (policy == FocusPolicy::none and root->focus() == this) {
    root->focus(nullptr);
  } else if ((policy == FocusPolicy::tab or policy == FocusPolicy::strong) and not root->focus()) {
    root->focus(this);
  }
}

auto Widget::focused() -> bool {
  auto *root{this->root()};
  return root->focus() == this and root->active();
}

auto Widget::colors() -> const ColorStyle & {
  return root()->colors();
}

auto Widget::uiStyle() -> const UiStyle & {
  return root()->style();
}

auto Widget::widgetState(bool inUse) -> WidgetState {
  if (inUse) {
    return WidgetState::active;
  }
  return focused()? WidgetState::focus: WidgetState::normal;
}

auto Widget::canvas(std::string_view role) -> Text {
  Text result{background(), area().size()};
  // The cells replace what the widget showed before when they are written, whatever attributes that had
  result.setAttr(colors()[role], RectangleMax, AttributeMode::replace);
  return result;
}

void Widget::overlay(Text &canvas, const Text &content, const Vector &position) {
  canvas.patch(content, position, AttributeMode::merge, AttributeMode::default_, AttributeMode::replace);
}

auto Widget::contentPosition(const Vector &contentSize) const -> Vector {
  const auto offset = [](Dim available, Dim content, ContentAlignment alignment) -> Dim {
    const auto difference{static_cast<int>(available) - content};
    switch (alignment) {
      case ContentAlignment::center:
      return toDim(difference / 2);
      case ContentAlignment::end:
      return toDim(difference);
      case ContentAlignment::begin:
      default:
      return 0;
    }
  };
  const auto size{area().size()};
  return Vector{
    offset(size.x(), contentSize.x(), horizontalAlignment_),
    offset(size.y(), contentSize.y(), verticalAlignment_)
  };
}

void Widget::layoutChanged() {
  for (auto *dependent: layoutDependents_) {
    if (dependent and dependent->layoutParent()) {
      dependent->layoutParent()->layoutChanged();
    }
  }
  ui::Element::layoutChanged();
}

auto Widget::moveEvent(const Rectangle &area) -> bool {
  TextElement::moveEvent(area);
  bounds_ = area - host_->surfaceOrigin();
  render();
  return true;
}

} // namespace jwezel::ui
