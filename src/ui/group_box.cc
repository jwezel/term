#include "group_box.hh"

#include <algorithm>

namespace jwezel::ui {

namespace {

auto groupBoxInset(const BoxLayout &layout) -> Dim {
  return toDim(std::max(layout.padding, 0) + 1);
}

auto groupBoxLayout(const BoxLayout &layout) -> BoxLayout {
  auto result{layout};
  result.padding = std::max(layout.padding, 0) + 1;
  return result;
}

} // namespace

GroupBox::GroupBox(
  SurfaceHost &host,
  const Rectangle &area,
  const Text &title,
  const BoxLayout &layout,
  Orientation orientation,
  const Char &background,
  const BorderStyle &border
):
Frame{host, area, background, border, title},
inset_{groupBoxInset(layout)},
layoutBridge_{*this},
content_{layoutBridge_, RectangleDefault, groupBoxLayout(layout), orientation}
{
  titlePadding(1);
  content_.move(bounds());
  layoutChanged();
}

GroupBox::GroupBox(
  SurfaceHost &host,
  const Text &title,
  const BoxLayout &layout,
  Orientation orientation,
  const Char &background,
  const BorderStyle &border
):
GroupBox{host, RectangleDefault, title, layout, orientation, background, border}
{}

GroupBox::~GroupBox() {
  // Children are normally destroyed before the group box; detach any survivors so their later layout changes or
  // destruction cannot touch the private content box after it is gone.
  for (auto *child: content_.children()) {
    if (child) {
      child->layoutParent(nullptr);
    }
  }
}

void GroupBox::LayoutBridge::layoutChanged() {
  group_.propagateLayoutChanged();
}

void GroupBox::propagateLayoutChanged() {
  layoutChanged();
}

auto GroupBox::add(ui::Element &child) -> GroupBox & {
  content_.add(child);
  return *this;
}

void GroupBox::remove(ui::Element &child) {
  content_.remove(child);
}

auto GroupBox::contentArea() -> Rectangle {
  return bounds() - inset_;
}

auto GroupBox::preferredSize() -> Vector {
  auto size{content_.preferredSize()};
  size.y() = std::max(size.y(), Dim{2});
  if (not title().data.empty()) {
    size.x() = std::max(size.x(), toDim(title().width() + 2 + 2 * titlePadding()));
  }
  return size;
}

void GroupBox::move(const Rectangle &area) {
  Widget::move(area);
  content_.move(area);
}

} // namespace jwezel::ui
