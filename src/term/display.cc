#include "display.hh"

#include <array>
#include <cassert>
#include <exception>
#include <iostream>
#include <regex>
#include <stdexcept>
#include <system_error>
#include <unistd.h>

#include <format>

#include <utf8cpp/utf8.h>

namespace jwezel {

using std::format;
using
  std::array,
  std::basic_regex,
  std::cerr,
  std::exception,
  std::invalid_argument,
  std::runtime_error,
  std::smatch,
  std::system_category,
  std::system_error;

Display::Display(
  Keyboard &keyboard,
  int output,
  const Vector &position,
  const Vector &size,
  const Vector &expandTo,
  Screen screen
):
keyboard_(keyboard),
output_{output},
screen_{screen},
cursor_(enter(position)),
terminalSize_{terminalSize()},
foreground_{RgbWhite},
background_{RgbNone},
attributes_{},
position_{
  screen == Screen::alternate?
    Vector{0, 0}
  :
    position == VectorMin?
      cursor_
    :
      position,
},
// Wide as the terminal is from the left edge of the display; high as the terminal is, because it scrolls
maxSize_{
  min(
    expandTo == VectorMax? terminalSize_: expandTo,
    screen == Screen::alternate? terminalSize_: Vector{toDim(terminalSize_.x() - position_.x()), terminalSize_.y()}
  ),
},
text_(Null, size == VectorMin? Vector{1, 1}: min(size, maxSize_))
{
  presented_ = text_;
  cursor(false);
  makeRoom(text_.height());
  keyboard.displayOffset(position_);
}

auto Display::enter(const Vector &position) -> Vector {
  if (screen_ == Screen::alternate) {
    // Check before anything has been written, as the destructor does not run if the constructor throws
    if (position != VectorMin and position != Vector{0, 0}) {
      throw invalid_argument(format("The display on the alternate screen is in the top left corner, not at {}", string(position)));
    }
    write("\x1b[?1049h\x1b[2J\x1b[H"); // switch, which saves the cursor of the main screen; clear; home
  }
  return cursor();
}

void Display::makeRoom(Dim height) {
  if (screen_ == Screen::alternate) {
    return;
  }
  const auto missing{toDim(position_.y() + height - terminalSize_.y())};
  if (missing <= 0) {
    return;
  }
  // A line feed in the last line of the terminal scrolls everything up, whatever the terminal has set otherwise
  cursor(cursor_.x(), toDim(terminalSize_.y() - 1));
  write(string(static_cast<size_t>(missing), '\n'));
  position_ = Vector{position_.x(), toDim(position_.y() - missing)};
  keyboard_.displayOffset(position_);
}

Display::~Display() {
  try {
    flush();
    cursor(true);
    foreground(RgbNone);
    background(RgbNone);
    attributes({});
    if (screen_ == Screen::alternate) {
      // The cursor is back where it was on the main screen
      write("\x1b[?9l\x1b[?1000l\x1b[?1002l\x1b[?1003l\x1b[?1049l");
    } else {
      cursor(0, toDim(size().y() + position_.y() - 1));
      write("\x1b[?9l\x1b[?1000l\x1b[?1002l\x1b[?1003l\n");
    }
  } catch (exception & error) {
    cerr << "Error: " << error.what() << "\n";
  }
}

void Display::write(const string_view &str) const {
  if (not str.empty()) {
    const auto *wp{str.data()};
    size_t wt{0};
    const size_t ws{str.size()};
    while (wt < ws) {
      const auto wc{::write(output_, wp + wt, ws - wt)}; // NOLINT
      if (wc < 0) {
        throw system_error(errno, system_category(), format("Could not write to display {}", output_));
      }
      wt += static_cast<size_t>(wc);
    }
  }
}

auto Display::cursor() -> Vector {
  static const basic_regex reportPattern("\x1b\\[(\\d+);(\\d+)R");
  static const size_t MaxChars{10};
  string report;
  report.reserve(32);
  for (size_t i = 0; i < MaxChars; ++i) {
    write("\x1b[6n");
    Unicode key{0};
    do {
      key = keyboard_.key();
      report += key == Key::Escape? '\x1b': static_cast<string::value_type>(key); // the report is in the characters of a key
    } while (key != 'R');
    smatch subMatch;
    if (regex_match(report, subMatch, reportPattern)) {
      return cursor_ = Vector(static_cast<Dim>(stoi(subMatch[2].str()) - 1), static_cast<Dim>(stoi(subMatch[1].str()) - 1));
    }
  }
  throw runtime_error("Terminal did not report cursor position");
}

void Display::cursor(Dim column, Dim line) {
  if (cursor_.x() != column or cursor_.y() != line) {
    cursor_ = Vector(column, line);
    write(format("\x1b[{};{}H", line + 1, column + 1));
  }
}

void Display::cursor(bool mode) {
  static const array<string, 2> sequence{"\x1b[?25l", "\x1b[?25h"};
  cursorVisible_ = mode;
  write(sequence[mode? 1: 0]); // NOLINT
}

void Display::caret(const std::optional<Vector> &position) {
  caret_ = position;
}

void Display::applyCaret() {
  if (
    caret_ and
    caret_->x() >= 0 and caret_->x() < size().x() and
    caret_->y() >= 0 and caret_->y() < size().y()
  ) {
    cursor(toDim(caret_->x() + position_.x()), toDim(caret_->y() + position_.y()));
    if (not cursorVisible_) {
      cursor(true);
    }
  } else if (cursorVisible_) {
    cursor(false);
  }
}

void Display::foreground(const Rgb &color_) {
  const auto &color{color_ == RgbTransparent? RgbNone: color_}; // nothing shines through at the display
  if (foreground_ != color) {
    foreground_ = color;
    if (color == RgbNone) {
      write("\x1b[39m");
    } else {
      write(
        format(
          "\x1b[38;2;{};{};{}m",
          static_cast<int>(HighColor * color.r),
          static_cast<int>(HighColor * color.g),
          static_cast<int>(HighColor * color.b)
        )
      );
    }
  }
}

void Display::background(const Rgb &color_) {
  const auto &color{color_ == RgbTransparent? RgbNone: color_}; // nothing shines through at the display
  if (background_ != color) {
    background_ = color;
    if (color == RgbNone) {
      write("\x1b[49m");
    } else {
      write(
        format(
          "\x1b[48;2;{};{};{}m",
          static_cast<int>(HighColor * color.r),
          static_cast<int>(HighColor * color.g),
          static_cast<int>(HighColor * color.b)
        )
      );
    }
  }
}

void Display::attributes(const Attributes &attributes) {
  static const array<array<string, 2>, 4> sequence{
    array<string, 2>{"22", "1"},
    array<string, 2>{"24", "4"},
    array<string, 2>{"27", "7"},
    array<string, 2>{"25", "5"}
  };
  string output;
  for (unsigned b = 0; b < sequence.size(); ++b) {
    const int
      nattr = (/*NOLINT*/attributes >> b) & 1,
      eattr = (/*NOLINT*/attributes_ >> b) & 1;
    if (nattr != eattr) {
      // The first of the changes starts the sequence, whichever attribute it is
      output += (output.empty()? "\x1b[": ";") + sequence.at(b).at((nattr - eattr) + 1U >> 1U);
    }
  }
  if (not output.empty()) {
    attributes_ = attributes;
    output += "m";
  }
  write(output);
}

auto Display::terminalSize() -> Vector {
  // Maybe also consider COLUMNS & LINES and ioctl-based terminal size
  const auto current{cursor()};
  static const int HighScreenDim{9999};
  cursor(HighScreenDim, HighScreenDim); // Will set the cursor to max col, max line
  auto cursorPos{cursor()};
  Vector result{cursorPos + 1};
  cursor(current.x(), current.y());
  return result;
}

void Display::applyUpdate(const Vector &position, const Text &text) {
  auto area{Rectangle{position, position + text.size()} & Rectangle{Vector{0, 0}, size()}};
  if (not area) {
    return;
  }
  auto textArea{area.value() - position};
  for (Dim line = textArea.y1(), dline = area.value().y1(); line < textArea.y2(); ++line, ++dline) {
    assert(line < toDim(text.data.size()));
    for (Dim column = textArea.x1(), dcolumn = area.value().x1(); column < textArea.x2(); ++column, ++dcolumn) {
      text_.data[dline][dcolumn] = text.data[line][column];
    }
  }
}

void Display::writeCells(const Vector &position, const Text &text) {
  auto area{Rectangle{position, position + text.size()} & Rectangle{Vector{0, 0}, size()}};
  if (not area) {
    return;
  }
  auto textArea{area.value() - position};
  string utf8buf;
  utf8buf.reserve(8);
  for (Dim line = textArea.y1(), dline = area.value().y1(); line < textArea.y2(); ++line, ++dline) {
    assert(line < toDim(text.data.size()));
    for (Dim column = textArea.x1(), dcolumn = area.value().x1(); column < textArea.x2(); ++column, ++dcolumn) {
      const auto &ch{text.data[line][column]};
      if (presented_.data[dline][dcolumn] != ch) {
        cursor(toDim(dcolumn + position_.x()), toDim(dline + position_.y()));
        foreground(ch.attributes.fg);
        background(ch.attributes.bg);
        attributes(ch.attributes.attr);
        utf8buf.clear();
        utf8::utf32to8(&ch.rune, &ch.rune + 1, back_inserter(utf8buf));
        write(utf8buf);
        cursor_ = cursor_.right();
        if (cursor_.x() > maxSize_.x()) {
          cursor_ = Vector{0, cursor_.y()};
          cursor_ = cursor_.down();
        }
        assert(dcolumn < (int)presented_.data[dline].size()); // NOLINT
        presented_.data[dline][dcolumn] = ch;
      }
    }
  }
}

void Display::update(const Vector &position, const Text &text) {
  applyUpdate(position, text);
}

void Display::update(const Updates &updates) {
  for (const auto &update_: updates) {
    applyUpdate(update_.position, update_.text);
  }
}

void Display::flush() {
  if (presented_.size() != text_.size()) {
    presented_.resize(text_.size(), Null);
  }
  const auto changed{not (text_ == presented_)};
  if (changed and cursorVisible_) {
    cursor(false);
  }
  if (changed) {
    writeCells(Vector{0, 0}, text_);
  }
  applyCaret();
}

auto Display::size() const -> Vector {
  return text_.size();
}

void Display::resize(const Vector &size) {
  const auto newSize{min(maxSize_, size)};
  makeRoom(newSize.y());
  text_.resize(newSize, Null);
  presented_.resize(newSize, Null);
}

void Display::mouseMode(MouseMode mode) const {
  static const array<string, 5> sequence{
    "\x1b[?9l\x1b[?1000l\x1b[?1002l\x1b[?1003l",
    "\x1b[?9h\x1b[?1006h",
    "\x1b[?1000h\x1b[?1006h",
    "\x1b[?1002h\x1b[?1006h",
    "\x1b[?1003h\x1b[?1006h",
  };
  write(sequence.at(static_cast<int>(mode))); // NOLINT(cppcoreguidelines-pro-bounds-constant-array-index)
}

} // namespace jwezel
