#include "text_input.hh"
#include "root.hh"
#include "scroll_bar.hh"

#include <algorithm>

#include <term/event.hh>
#include <term/keyboard.hh>

namespace jwezel::ui {

TextInput::TextInput(Container &parent, const Rectangle &area, std::string_view text, const Char &background):
Widget{area, background, parent},
buffer_{text}
{
  start();
}

TextInput::TextInput(Container &parent, std::string_view text, const Char &background):
Widget{RectangleDefault, background, parent},
buffer_{text}
{
  start();
}

void TextInput::start() {
  cursor_ = buffer_.end();
  render();
  registerHandlers();
  layoutChanged();
}

void TextInput::contents(std::string_view text) {
  buffer_.text(text);
  cursor_ = buffer_.end();
  scrollX_ = 0;
  scrollY_ = 0;
  viewportPinned_ = false;
  render();
  layoutChanged();
}

void TextInput::registerHandlers() {
  onKey([this](const ui::Element &, const Event &event) {return handleKey(event);});
  onMouseButton([this](const ui::Element &, const Event &event) {return handleMouseButton(event);});
  onMouseMove([this](const ui::Element &, const Event &event) {return handleMouseMove(event);});
}

auto TextInput::maxLineWidth() const -> Dim {
  auto width{Dim{0}};
  for (const auto &line: buffer_.lines()) {
    width = std::max(width, toDim(line.size()));
  }
  return width;
}

auto TextInput::maxLineLength() const -> Dim {
  return std::max(Dim{1}, toDim(maxLineWidth() + 1)); // room for the caret behind the text
}

auto TextInput::scrollBarLayout() const -> InputScrollBars {
  const auto size{area().size()};
  InputScrollBars result;
  if (size.x() <= 0 or size.y() <= 0) {
    return result;
  }
  result.width = size.x();
  result.height = size.y();
  if (not scrollBars()) {
    return result;
  }
  const auto contentHeight{buffer_.lineCount()};
  const auto contentWidth{maxLineWidth()};
  bool vertical{false};
  bool horizontal{false};
  for (int iteration = 0; iteration < 4; ++iteration) {
    const auto nextVertical{
      contentHeight > toDim(size.y() - (horizontal? 1: 0)) and size.x() > 1 and
      size.y() - (horizontal? 1: 0) > 0
    };
    const auto nextHorizontal{
      contentWidth > toDim(size.x() - (vertical? 1: 0)) and size.y() > 1 and
      size.x() - (vertical? 1: 0) > 0
    };
    const auto settled{nextVertical == vertical and nextHorizontal == horizontal};
    vertical = nextVertical;
    horizontal = nextHorizontal;
    if (settled) {
      break;
    }
  }
  if (size.x() <= 1) {
    vertical = false;
  }
  if (size.y() <= 1) {
    horizontal = false;
  }
  result.vertical = vertical;
  result.horizontal = horizontal;
  result.width = toDim(size.x() - (vertical? 1: 0));
  result.height = toDim(size.y() - (horizontal? 1: 0));
  return result;
}

void TextInput::scrollView(Dim columns, Dim lines) {
  const auto bars{scrollBarLayout()};
  const auto maximumColumns{std::max<Dim>(0, toDim(maxLineLength() - bars.width))};
  const auto maximumLines{std::max<Dim>(0, toDim(buffer_.lineCount() - bars.height))};
  const auto targetX{std::clamp(columns, Dim{0}, maximumColumns)};
  const auto targetY{std::clamp(lines, Dim{0}, maximumLines)};
  if (targetX == scrollX_ and targetY == scrollY_) {
    return;
  }
  scrollX_ = targetX;
  scrollY_ = targetY;
  viewportPinned_ = true;
  render();
}

auto TextInput::handleMouseButton(const Event &event) -> bool {
  const auto &mouse{event.as<MouseButtonEvent>()};
  if (mouse.action() == MouseAction::Up and scrollBarDragging_) {
    scrollBarDragging_ = false;
    render();
    return true;
  }
  const auto bars{scrollBarLayout()};
  if (not bars.vertical and not bars.horizontal) {
    return false;
  }
  const auto local{mouse.position() - bounds().position()};
  if (mouse.modifiers().mod5) {
    if (mouse.action() != MouseAction::Down) {
      return false;
    }
    if (bars.vertical and local.x() >= 0 and local.x() < area().width() and
        local.y() >= 0 and local.y() < area().height()) {
      scrollView(scrollX_, toDim(scrollY_ + (mouse.button() == MouseButton::Button1? -1: 1)));
      return true;
    }
    return false;
  }
  if (mouse.button() != MouseButton::Button1) {
    return false;
  }
  const auto onVertical{bars.vertical and local.x() == bars.width and
    local.y() >= 0 and local.y() < bars.height};
  const auto onHorizontal{bars.horizontal and local.y() == bars.height and
    local.x() >= 0 and local.x() < bars.width};
  if (mouse.action() == MouseAction::Down) {
    if (onVertical) {
      const auto track{bars.height};
      const auto hit{scrollBarHit(track, buffer_.lineCount(), track, scrollY_, local.y())};
      if (hit == ScrollBarHit::thumb) {
        scrollBarDragging_ = true;
        scrollBarDragHorizontal_ = false;
        scrollBarDragStartOffset_ = scrollY_;
        scrollBarDragStartPosition_ = local.y();
        render();
        return true;
      }
      if (hit == ScrollBarHit::trackBefore or hit == ScrollBarHit::trackAfter) {
        scrollView(scrollX_, scrollBarPageOffset(track, buffer_.lineCount(), track, scrollY_, local.y()));
      }
      return true;
    }
    if (onHorizontal) {
      const auto track{bars.width};
      const auto content{maxLineLength()};
      const auto hit{scrollBarHit(track, content, track, scrollX_, local.x())};
      if (hit == ScrollBarHit::thumb) {
        scrollBarDragging_ = true;
        scrollBarDragHorizontal_ = true;
        scrollBarDragStartOffset_ = scrollX_;
        scrollBarDragStartPosition_ = local.x();
        render();
        return true;
      }
      if (hit == ScrollBarHit::trackBefore or hit == ScrollBarHit::trackAfter) {
        scrollView(scrollBarPageOffset(track, content, track, scrollX_, local.x()), scrollY_);
      }
      return true;
    }
    return false;
  }
  if (mouse.action() == MouseAction::Up and scrollBarDragging_) {
    scrollBarDragging_ = false;
    render();
    return true;
  }
  return false;
}

auto TextInput::handleMouseMove(const Event &event) -> bool {
  if (not scrollBarDragging_) {
    return false;
  }
  const auto bars{scrollBarLayout()};
  if (not bars.vertical and not bars.horizontal) {
    scrollBarDragging_ = false;
    return false;
  }
  const auto local{event.as<MouseMoveEvent>().position() - bounds().position()};
  if (scrollBarDragHorizontal_) {
    const auto target{scrollBarDragOffset(
      bars.width,
      maxLineLength(),
      bars.width,
      scrollBarDragStartOffset_,
      scrollBarDragStartPosition_,
      local.x()
    )};
    scrollView(target, scrollY_);
  } else {
    const auto target{scrollBarDragOffset(
      bars.height,
      buffer_.lineCount(),
      bars.height,
      scrollBarDragStartOffset_,
      scrollBarDragStartPosition_,
      local.y()
    )};
    scrollView(scrollX_, target);
  }
  return true;
}

auto TextInput::handleKey(const Event &event) -> bool {
  const auto key{event.as<KeyEvent>().key()};
  switch (key) {
    case Key::Left:
    moveLeft();
    break;

    case Key::Right:
    moveRight();
    break;

    case Key::Up:
    moveUp();
    break;

    case Key::Down:
    moveDown();
    break;

    case Key::PageUp:
    case Key::PageDown:
    if (not acceptsEnter()) {
      return false; // a line has no pages: the window may have a use for the key
    }
    movePage(key == Key::PageDown? 1: -1);
    break;

    case Key::Home:
    cursor_.x() = 0;
    break;

    case Key::End:
    cursor_.x() = buffer_.lineLength(cursor_.y());
    break;

    case Key::Backspace:
    backspace();
    break;

    case Key::Delete:
    del();
    break;

    case Key::Enter:
    if (not acceptsEnter()) {
      return accept(event); // nothing has changed; and if nobody is interested, the window may be
    }
    insertNewline();
    break;

    default:
    if (key >= ' ' and key < Key::None) {
      insertChar(key);
    } else {
      return false;
    }
  }
  viewportPinned_ = false;
  render();
  return true;
}

void TextInput::insertChar(Unicode key) {
  buffer_.insert(cursor_, key);
  ++cursor_.x();
  layoutChanged();
}

void TextInput::insertNewline() {
  buffer_.split(cursor_);
  ++cursor_.y();
  cursor_.x() = 0;
  layoutChanged();
}

void TextInput::backspace() {
  cursor_ = buffer_.eraseBefore(cursor_);
  layoutChanged();
}

void TextInput::del() {
  buffer_.erase(cursor_);
  layoutChanged();
}

void TextInput::moveLeft() {
  if (cursor_.x() > 0) {
    --cursor_.x();
  } else if (cursor_.y() > 0) {
    --cursor_.y();
    cursor_.x() = buffer_.lineLength(cursor_.y());
  }
}

void TextInput::moveRight() {
  if (cursor_.x() < buffer_.lineLength(cursor_.y())) {
    ++cursor_.x();
  } else if (cursor_.y() + 1 < buffer_.lineCount()) {
    ++cursor_.y();
    cursor_.x() = 0;
  }
}

void TextInput::moveUp() {
  if (cursor_.y() > 0) {
    --cursor_.y();
    cursor_.x() = std::min(cursor_.x(), buffer_.lineLength(cursor_.y()));
  }
}

void TextInput::moveDown() {
  if (cursor_.y() + 1 < buffer_.lineCount()) {
    ++cursor_.y();
    cursor_.x() = std::min(cursor_.x(), buffer_.lineLength(cursor_.y()));
  }
}

void TextInput::movePage(int direction) {
  const auto bars{scrollBarLayout()};
  const auto page{std::max(Dim{1}, bars.height)};
  const auto target{std::clamp(toDim(cursor_.y() + direction * page), Dim{0}, toDim(buffer_.lineCount() - 1))};
  const auto moved{toDim(target - cursor_.y())};
  cursor_.y() = target;
  cursor_.x() = std::min(cursor_.x(), buffer_.lineLength(target));
  // What is shown moves as far as the cursor does, so it stays where it is in the area, but it does not move
  // beyond what there is
  const auto lastTop{std::max(Dim{0}, toDim(buffer_.lineCount() - page))};
  scrollY_ = std::clamp(toDim(scrollY_ + moved), Dim{0}, lastTop);
}

auto TextInput::accept(const Event &event) -> bool {
  return emit(AcceptEvent{UiEvent::causeOf(event), contents()});
}

auto TextInput::onAccept(const Handler &handler) -> int {
  return on<AcceptEvent>(handler);
}

auto TextInput::preferredSize() -> Vector {
  auto width{Dim{1}}; // room for the caret behind the text
  for (const auto &line: buffer_.lines()) {
    width = std::max(width, toDim(line.size() + 1));
  }
  return Vector{width, acceptsEnter()? std::max(Dim{1}, buffer_.lineCount()): Dim{1}};
}

void TextInput::scrollIntoView() {
  const auto bars{scrollBarLayout()};
  const auto size{Vector{bars.width, bars.height}};
  if (size.x() > 0) {
    if (cursor_.x() < scrollX_) {
      scrollX_ = cursor_.x();
    }
    if (cursor_.x() >= toDim(scrollX_ + size.x())) {
      scrollX_ = toDim(cursor_.x() - size.x() + 1);
    }
  }
  if (size.y() > 0) {
    if (cursor_.y() < scrollY_) {
      scrollY_ = cursor_.y();
    }
    if (cursor_.y() >= toDim(scrollY_ + size.y())) {
      scrollY_ = toDim(cursor_.y() - size.y() + 1);
    }
  }
}

auto TextInput::alignmentOffset() const -> Vector {
  const auto bars{scrollBarLayout()};
  const auto content{Vector{maxLineLength(), acceptsEnter()? std::max(Dim{1}, buffer_.lineCount()): Dim{1}}};
  const auto offset = [](Dim available, Dim extent, ContentAlignment alignment) -> Dim {
    if (extent > available) {
      return 0;
    }
    const auto difference{static_cast<int>(available) - extent};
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
  return Vector{
    offset(bars.width, content.x(), horizontalAlignment()),
    offset(bars.height, content.y(), verticalAlignment())
  };
}

void TextInput::render() {
  auto bars{scrollBarLayout()};
  if (viewportPinned_) {
    const auto maximumColumns{std::max<Dim>(0, toDim(maxLineLength() - bars.width))};
    const auto maximumLines{std::max<Dim>(0, toDim(buffer_.lineCount() - bars.height))};
    scrollX_ = std::clamp(scrollX_, Dim{0}, maximumColumns);
    scrollY_ = std::clamp(scrollY_, Dim{0}, maximumLines);
  } else {
    // A layout-managed input may first be drawn before its parent has assigned a usable area.
    // Recheck the viewport after geometry changes, while leaving zero-sized axes alone.
    scrollIntoView();
    bars = scrollBarLayout();
  }
  const auto size{area().size()};
  if (size.x() <= 0 or size.y() <= 0) {
    return;
  }
  auto visible{canvas(inputRoles[static_cast<size_t>(widgetState())])};
  const auto offset{alignmentOffset()};
  for (Dim row = 0; row < bars.height and toDim(scrollY_ + row) < buffer_.lineCount(); ++row) {
    const auto &line{buffer_.line(toDim(scrollY_ + row))};
    // The part of the line that is in the area; a line can be shorter than the part that is scrolled away
    const auto length{std::min(bars.width, toDim(toDim(line.size()) - scrollX_))};
    if (length <= 0) {
      continue;
    }
    Text characters{Space, Vector{length, 1}};
    for (Dim column = 0; column < length; ++column) {
      characters.data[0][static_cast<size_t>(column)] = Char{line[static_cast<size_t>(scrollX_ + column)]};
    }
    overlay(visible, characters, Vector{offset.x(), toDim(offset.y() + row)});
  }
  if (bars.vertical) {
    paintScrollBar(
      visible,
      Rectangle{bars.width, 0, size.x(), bars.height},
      ScrollOrientation::vertical,
      buffer_.lineCount(),
      bars.height,
      scrollY_,
      scrollBarDragging_ and not scrollBarDragHorizontal_,
      uiStyle(),
      colors()
    );
  }
  if (bars.horizontal) {
    paintScrollBar(
      visible,
      Rectangle{0, bars.height, bars.width, size.y()},
      ScrollOrientation::horizontal,
      maxLineLength(),
      bars.width,
      scrollX_,
      scrollBarDragging_ and scrollBarDragHorizontal_,
      uiStyle(),
      colors()
    );
  }
  if (auto *root{this->root()}; root->focus() == this) {
    root->updateCaret(); // before writing, so the display parks the cursor at the new caret afterwards
  }
  write(Vector{0, 0}, visible);
}

auto TextInput::caret() const -> std::optional<Vector> {
  const auto bars{scrollBarLayout()};
  const auto size{Vector{bars.width, bars.height}};
  if (
    cursor_.x() < scrollX_ or cursor_.x() >= toDim(scrollX_ + size.x()) or
    cursor_.y() < scrollY_ or cursor_.y() >= toDim(scrollY_ + size.y())
  ) {
    return std::nullopt;
  }
  // The caret is asked for by the display, so it is in display coordinates: a widget inside the content is mapped
  // through the client area and the window of the root it is in
  auto *root{const_cast<TextInput &>(*this).root()}; // the root is only asked where the widget is drawn
  const auto position{area().position() + root->host().area().position()};
  const auto offset{alignmentOffset()};
  return Vector{
    toDim(position.x() + offset.x() + cursor_.x() - scrollX_),
    toDim(position.y() + offset.y() + cursor_.y() - scrollY_)
  };
}

} // namespace jwezel::ui
