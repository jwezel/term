#include "tab_view.hh"

#include "root.hh"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include <term/event.hh>
#include <term/keyboard.hh>

namespace jwezel::ui {

namespace {

auto contentSize(const Rectangle &area) -> Vector {
  return Vector{std::max<Dim>(0, area.width()), std::max<Dim>(0, area.height())};
}

auto tabPageArea(const Rectangle &bounds) -> Rectangle {
  return Rectangle{bounds.x1(), toDim(bounds.y1() + 1), bounds.x2(), bounds.y2()};
}

struct PageUpdateGuard {
  explicit PageUpdateGuard(bool &suppressed): suppressed_{suppressed}, previous_{suppressed} {
    suppressed_ = true;
  }
  PageUpdateGuard(const PageUpdateGuard &) = delete;
  auto operator=(const PageUpdateGuard &) -> PageUpdateGuard & = delete;
  ~PageUpdateGuard() {
    suppressed_ = previous_;
  }
  bool &suppressed_;
  bool previous_;
};

auto makeButtonEvent(const MouseButtonEvent &source, const Vector &position) -> Event {
  return Event{
    new MouseButtonEvent{source.button(), source.modifiers(), position, source.action()}
  };
}

} // namespace

TabView::Page::Page(
  jwezel::Surface *stagingSurface,
  const Rectangle &area,
  const Char &background,
  const Text &title_,
  ViewPort::UpdateHandler updateHandler,
  SurfaceHost *displayHost,
  const Vector &displayOrigin
):
title{title_},
viewport{stagingSurface, area, background, std::move(updateHandler), displayHost, displayOrigin}
{}

TabView::TabView(SurfaceHost &host, const Rectangle &area, const Char &background):
Widget(area, background, host)
{
  focusPolicy(FocusPolicy::strong);
  root()->addFocusScope(*this, *this);
  onKey(
    [this](const jwezel::ui::Element &, const Event &event) {
      if (pageCount() < 1) {
        return false;
      }
      const auto key{event.as<KeyEvent>().key()};
      if (key != Key::Left and key != Key::Right) {
        return false;
      }
      const auto count{pageCount()};
      const auto nextIndex{
        key == Key::Right?
          (selected_ + 1 >= count? Dim{0}: toDim(selected_ + 1)):
          (selected_ <= 0? toDim(count - 1): toDim(selected_ - 1))
      };
      activate(nextIndex, event);
      return true;
    }
  );
  onMouseButton(
    [this](const jwezel::ui::Element &, const Event &event) {
      const auto &mouse{event.as<MouseButtonEvent>()};
      if (mouse.action() == MouseAction::Down) {
        if (mouse.button() == MouseButton::Button1 and not mouse.modifiers().mod5) {
          const auto index{tabAt(mouse.position())};
          if (index >= 0) {
            armedTab_ = index;
            if (auto *tabRoot{root()}; tabRoot) {
              tabRoot->focus(this);
            }
            return true;
          }
        }
        if (pageGrab_ and not liveWidget(pageGrab_)) {
          pageGrab_ = nullptr;
        }
        if (auto *target{pageTarget(mouse.position())}; target) {
          pageGrab_ = target;
          if (auto *tabRoot{root()}; tabRoot and target->clickable()) {
            tabRoot->focus(target);
          }
          const auto pagePosition{mouse.position() - contentArea().position()};
          return target->mouseButtonEvent(makeButtonEvent(mouse, pagePosition));
        }
        return false;
      }
      if (mouse.action() == MouseAction::Up) {
        if (armedTab_ >= 0) {
          const auto index{armedTab_};
          armedTab_ = -1;
          if (tabAt(mouse.position()) == index) {
            activate(index, event);
          }
          return true;
        }
        if (pageGrab_ and liveWidget(pageGrab_)) {
          auto *target{pageGrab_};
          pageGrab_ = nullptr;
          const auto pagePosition{mouse.position() - contentArea().position()};
          return target->mouseButtonEvent(makeButtonEvent(mouse, pagePosition));
        }
        pageGrab_ = nullptr;
        return false;
      }
      return false;
    }
  );
  onMouseMove(
    [this](const jwezel::ui::Element &, const Event &event) {
      const auto &mouse{event.as<MouseMoveEvent>()};
      if (pageGrab_ and not liveWidget(pageGrab_)) {
        pageGrab_ = nullptr;
      }
      auto *target{pageGrab_? pageGrab_: pageTarget(mouse.position())};
      if (not target) {
        return false;
      }
      const auto pagePosition{mouse.position() - contentArea().position()};
      return target->mouseMoveEvent(Event{new MouseMoveEvent{pagePosition}});
    }
  );
  render();
}

TabView::TabView(SurfaceHost &host, const Char &background):
TabView{host, RectangleDefault, background}
{}

TabView::~TabView() {
  try {
    if (auto *tabRoot{root()}; tabRoot) {
      tabRoot->removeFocusScope(*this);
    }
  } catch (const std::exception &) { // no root to tell
  }
}

auto TabView::add(const Text &title) -> ViewPort & {
  const auto index{pageCount()};
  const auto pageArea{tabPageArea(bounds())};
  const auto pageOrigin{pageArea.position()};
  const auto pageSize{contentSize(pageArea)};
  auto &page{pages_.emplace_back(
    &stagingSurface_,
    Rectangle{Vector{0, 0}, pageSize},
    background(),
    title,
    [this, index](ViewPort &, const std::vector<Rectangle> &) {pageUpdated(index);},
    &surfaceHost(),
    pageOrigin
  )};
  if (index == 0) {
    selected_ = 0;
  }
  render();
  layoutChanged();
  return page.viewport;
}

auto TabView::pageCount() const -> Dim {
  return toDim(static_cast<Dim>(pages_.size()));
}

auto TabView::selected() const -> Dim {
  return selected_;
}

auto TabView::page(Dim index) -> Page & {
  if (index < 0 or index >= pageCount()) {
    throw std::out_of_range("Tab index is out of range");
  }
  return pages_[static_cast<std::size_t>(index)];
}

auto TabView::page(Dim index) const -> const Page & {
  if (index < 0 or index >= pageCount()) {
    throw std::out_of_range("Tab index is out of range");
  }
  return pages_[static_cast<std::size_t>(index)];
}

auto TabView::viewPort(Dim index) -> ViewPort & {
  return page(index).viewport;
}

auto TabView::selectedViewPort() -> ViewPort & {
  return page(selected_).viewport;
}

auto TabView::selectedViewPort() const -> const ViewPort & {
  return page(selected_).viewport;
}

void TabView::select(Dim index) {
  (void)page(index);
  if (index == selected_) {
    exposePage(selectedViewPort());
    return;
  }
  auto *tabRoot{root()};
  auto *focused{tabRoot? tabRoot->focus(): nullptr};
  const auto fromPage{focused and contains(focused)};
  if (fromPage) {
    tabRoot->focus(nullptr);
  }
  selected_ = index;
  exposePage(selectedViewPort());
  if (fromPage) {
    tabRoot->focus(this);
  }
  pageGrab_ = nullptr;
  armedTab_ = -1;
  render();
}

auto TabView::contentArea() -> Rectangle {
  const auto area{bounds()};
  if (pages_.empty()) {
    return area;
  }
  return tabPageArea(area);
}

auto TabView::tabArea(Dim index) -> Rectangle {
  if (index < 0 or index >= pageCount()) {
    return Rectangle{};
  }
  const auto [left, right]{tabBracketWidths()};
  auto x{bounds().x1()};
  for (Dim i{0}; i < index; ++i) {
    x = toDim(x + tabWidth(i, left, right) + 1);
  }
  const auto width{tabWidth(index, left, right)};
  return Rectangle{x, bounds().y1(), toDim(x + width), toDim(bounds().y1() + 1)};
}

void TabView::render() {
  const auto size{area().size()};
  if (size.x() <= 0 or size.y() <= 0) {
    return;
  }
  auto visible{canvas(tabRoles[static_cast<std::size_t>(WidgetState::normal)])};
  const auto [leftWidth, rightWidth]{tabBracketWidths()};
  auto x{Dim{0}};
  for (Dim index{0}; index < pageCount(); ++index) {
    if (x >= size.x()) {
      break;
    }
    const auto state{tabState(index)};
    const auto &brackets{uiStyle().tab[static_cast<std::size_t>(state)]};
    const auto &role{tabRoles[static_cast<std::size_t>(state)]};
    const Text left{brackets.left};
    const Text right{brackets.right};
    const auto &title{page(index).title};
    const auto width{tabWidth(index, leftWidth, rightWidth)};
    auto tab{Text{Space, Vector{width, 1}}};
    tab.setAttr(colors()[role], RectangleMax, AttributeMode::replace);
    overlay(tab, left, Vector{0, 0});
    overlay(tab, title, Vector{leftWidth, 0});
    overlay(tab, right, Vector{toDim(width - rightWidth), 0});
    overlay(visible, tab, Vector{x, 0});
    x = toDim(x + width + 1);
  }
  if (not pages_.empty()) {
    const auto content{contentArea()};
    const auto contentAreaSize{contentSize(content)};
    if (contentAreaSize.x() > 0 and contentAreaSize.y() > 0) {
      const auto crop{selectedViewPort().crop(Rectangle{Vector{0, 0}, contentAreaSize})};
      const auto row{toDim(content.y1() - bounds().y1())};
      visible.patch(crop, Vector{0, row}, AttributeMode::replace, AttributeMode::replace);
    }
  }
  write(Vector{0, 0}, visible);
}

auto TabView::preferredSize() -> Vector {
  const auto [leftWidth, rightWidth]{tabBracketWidths()};
  auto width{Dim{0}};
  for (Dim index{0}; index < pageCount(); ++index) {
    if (index > 0) {
      width = toDim(width + 1);
    }
    width = toDim(width + tabWidth(index, leftWidth, rightWidth));
  }
  if (pages_.empty()) {
    return Vector{width, 0};
  }
  auto height{Dim{1}};
  for (auto &page: pages_) {
    auto pageWidth{Dim{0}};
    auto pageHeight{Dim{0}};
    for (auto *element: page.viewport.content().zorder()) {
      auto *widget{dynamic_cast<Widget *>(element)};
      if (not widget) {
        continue;
      }
      auto preferred{widget->preferredSize()};
      if (not widget->layoutManaged()) {
        const auto bounds{widget->bounds()};
        preferred.x() = std::max(preferred.x(), std::max(Dim{0}, bounds.x2()));
        preferred.y() = std::max(preferred.y(), std::max(Dim{0}, bounds.y2()));
      }
      pageWidth = std::max(pageWidth, std::max(Dim{0}, preferred.x()));
      pageHeight = std::max(pageHeight, std::max(Dim{0}, preferred.y()));
    }
    width = std::max(width, pageWidth);
    height = std::max(height, toDim(pageHeight + 1));
  }
  return Vector{width, height};
}

void TabView::move(const Rectangle &area) {
  Widget::move(area);
  const auto content{contentArea()};
  const auto pageSize{contentSize(content)};
  const PageUpdateGuard guard{suppressPageUpdates_};
  for (auto &page: pages_) {
    page.viewport.displayOrigin(content.position());
    page.viewport.move(Rectangle{Vector{0, 0}, pageSize});
  }
  render();
}

auto TabView::shows(const Vector &position, const Surface::Element *owner) const -> bool {
  if (pages_.empty() or selected_ < 0) {
    return false;
  }
  const auto local{position - area().position()};
  const auto pagePosition{local - Vector{0, 1}};
  if (pagePosition.x() < 0 or pagePosition.y() < 0) {
    return false;
  }
  return selectedViewPort().shows(pagePosition, owner);
}

void TabView::restyle() {
  const PageUpdateGuard guard{suppressPageUpdates_};
  for (auto &page: pages_) {
    for (auto *element: page.viewport.content().zorder()) {
      if (auto *widget{dynamic_cast<Widget *>(element)}; widget) {
        widget->restyle();
      }
    }
  }
  render();
}

auto TabView::first() -> Widget * {
  return pages_.empty()? nullptr: selectedViewPort().first();
}

auto TabView::last() -> Widget * {
  return pages_.empty()? nullptr: selectedViewPort().last();
}

auto TabView::next(Widget &current) -> Widget * {
  return pages_.empty()? nullptr: selectedViewPort().next(current);
}

auto TabView::previous(Widget &current) -> Widget * {
  return pages_.empty()? nullptr: selectedViewPort().previous(current);
}

auto TabView::contains(const Widget *widget) const -> bool {
  for (const auto &page: pages_) {
    if (page.viewport.contains(widget)) {
      return true;
    }
  }
  return false;
}

auto TabView::active(const Widget *widget) const -> bool {
  return not pages_.empty() and selected_ >= 0 and selected_ < pageCount() and selectedViewPort().contains(widget);
}

void TabView::pageUpdated(Dim index) {
  if (not suppressPageUpdates_ and index == selected_) {
    render();
  }
}

void TabView::exposePage(ViewPort &viewport) {
  for (auto *element: viewport.content().zorder()) {
    if (auto *widget{dynamic_cast<Widget *>(element)}; widget) {
      widget->expose();
    }
  }
}

void TabView::activate(Dim index, const Event &event) {
  if (index < 0 or index >= pageCount() or index == selected_) {
    return;
  }
  const auto previous{selected_};
  select(index);
  emit(SelectEvent{
    UiEvent::causeOf(event),
    static_cast<ListIndex>(index),
    static_cast<ListIndex>(previous),
    page(index).title
  });
}

auto TabView::tabState(Dim index) -> WidgetState {
  if (index != selected_) {
    return WidgetState::normal;
  }
  return focused()? WidgetState::focus: WidgetState::active;
}

auto TabView::tabBracketWidths() -> std::pair<Dim, Dim> {
  auto left{Dim{0}};
  auto right{Dim{0}};
  for (const auto &brackets: uiStyle().tab) {
    left = std::max(left, toDim(Text{brackets.left}.width()));
    right = std::max(right, toDim(Text{brackets.right}.width()));
  }
  return {left, right};
}

auto TabView::tabWidth(Dim index, Dim left, Dim right) -> Dim {
  return toDim(left + page(index).title.width() + right);
}

auto TabView::tabAt(const Vector &position) -> Dim {
  if (position.y() != bounds().y1()) {
    return -1;
  }
  const auto [left, right]{tabBracketWidths()};
  auto x{bounds().x1()};
  for (Dim index{0}; index < pageCount(); ++index) {
    const auto width{tabWidth(index, left, right)};
    if (position.x() >= x and position.x() < toDim(x + width)) {
      return index;
    }
    x = toDim(x + width + 1);
  }
  return -1;
}

auto TabView::pageTarget(const Vector &rootContentPosition) -> Widget * {
  if (pages_.empty() or selected_ < 0) {
    return nullptr;
  }
  const auto area{contentArea()};
  const Rectangle point{rootContentPosition, rootContentPosition + Vector{1, 1}};
  if (not bool{area & point}) {
    return nullptr;
  }
  const auto pagePosition{rootContentPosition - area.position()};
  const auto *fragment{selectedViewPort().content().find(pagePosition)};
  auto *widget{fragment? dynamic_cast<Widget *>(fragment->element): nullptr};
  return widget? widget->eventTarget(): nullptr;
}

auto TabView::liveWidget(Widget *widget) -> bool {
  return not pages_.empty() and selected_ >= 0 and selected_ < pageCount() and
    selectedViewPort().contains(widget);
}

} // namespace jwezel::ui
