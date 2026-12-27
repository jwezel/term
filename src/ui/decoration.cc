#include "decoration.hh"

#include <algorithm>

namespace jwezel::ui {

namespace {

///
/// Put a character with the attributes of a role onto what is there
auto layer(const Char &below, const Char &on) -> Char {
  auto result{below.combine(on)};
  result.attributes.mix = AttributeMode::replace; // so that it replaces the cell in the window, whatever was there
  return result;
}

} // namespace

BoxDecoration::BoxDecoration(
  const BorderStyle &active,
  const BorderStyle &inactive,
  Alignment titleAlignment,
  Dim titlePadding
):
borders_{inactive, active}, // by state
titleAlignment_{titleAlignment},
titlePadding_{std::max(titlePadding, Dim{0})}
{}

void BoxDecoration::titlePadding(Dim padding) {
  titlePadding_ = std::max(padding, Dim{0});
}

auto BoxDecoration::insets() const -> Insets {
  return Insets{1, 1, 1, 1};
}

auto BoxDecoration::draw(
  const Vector &size,
  DecorationState state,
  const Text &title,
  const Char &background,
  const ColorStyle &colors
) const -> Text {
  Text result{Untouched, size};
  if (size.x() < 2 or size.y() < 2) { // no room for a frame
    return result;
  }
  const auto &border{borders_[static_cast<std::size_t>(state)]};
  Text lines{Char{' '}, size};
  lines.box(Box{RectangleMax, border.strength, border.dash, border.rounded});
  const auto &frame{colors[frameRole(state)]};
  const auto lastX{toDim(size.x() - 1)}, lastY{toDim(size.y() - 1)};
  for (Dim y = 0; y < size.y(); ++y) {
    for (Dim x = 0; x < size.x(); ++x) {
      if (x == 0 or y == 0 or x == lastX or y == lastY) {
        result.data[y][x] = layer(background, Char{lines.data[y][x].rune, frame});
      }
    }
  }
  if (not title.data.empty()) {
    const auto &line{title.data[0]};
    const auto available{toDim(size.x() - 2)}; // between the corners
    const auto titleWidth{toDim(line.size())};
    const auto paddedWidth{toDim(titleWidth + 2 * titlePadding_)};
    const auto length{std::min(available, paddedWidth)};
    const auto slack{toDim(available - length)};
    const auto start{
      toDim(1 + (titleAlignment_ == Alignment::center? slack / 2: titleAlignment_ == Alignment::right? slack: 0))
    };
    const auto &role{colors[titleRole(state)]};
    for (Dim i = 0; i < length; ++i) {
      const auto titleIndex{toDim(i - titlePadding_)};
      auto &cell{result.data[0][static_cast<std::size_t>(start + i)]};
      if (titleIndex < 0 or titleIndex >= titleWidth) {
        cell.rune = ' ';
        continue;
      }
      const auto &character{line[static_cast<std::size_t>(titleIndex)]};
      // the role puts its attributes onto the frame, and what the title has to say for itself onto that
      cell = layer(layer(cell, Char{character.rune, role}), Char{character.rune, character.attributes});
    }
  }
  return result;
}

auto TitleLineDecoration::draw(
  const Vector &size,
  DecorationState state,
  const Text &title,
  const Char &background,
  const ColorStyle &colors
) const -> Text {
  Text result{Untouched, size};
  if (size.y() > 0 and not title.data.empty()) {
    const auto &line{title.data[0]};
    const auto available{toDim(size.x())}; // the line can be as wide as the window
    const auto length{std::min(available, toDim(line.size()))};
    const auto &role{colors[titleRole(state)]};
    for (Dim i = 0; i < length; ++i) {
      const auto &character{line[static_cast<std::size_t>(i)]};
      auto &cell{result.data[0][static_cast<std::size_t>(i)]};
      // the role puts its attributes onto the title line, and what the title has to say for itself onto that
      cell = layer(layer(background, Char{character.rune, role}), Char{character.rune, character.attributes});
    }
  }
  return result;
}

auto NoDecoration::draw(
  const Vector &size,
  DecorationState /*state*/,
  const Text & /*title*/,
  const Char & /*background*/,
  const ColorStyle & /*colors*/
) const -> Text {
  return Text{Untouched, size};
}

auto defaultDecoration() -> const Decoration & {
  static const BoxDecoration decoration;
  return decoration;
}

} // namespace jwezel::ui
