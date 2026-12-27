#include "frame.hh"

#include <algorithm>

namespace jwezel::ui {

Frame::Frame(
  SurfaceHost &host,
  const Rectangle &area,
  const Char &background,
  const Decoration *decoration,
  ui::Element *content,
  const Text &title,
  const ColorStyle *colors
):
Widget(area, background, host),
ownedDecoration_{},
titlePadding_{0},
framing_{},
content_(content)
{
  framing_.decoration = decoration;
  framing_.title = title;
  framing_.state = DecorationState::inactive;
  framing_.colors = colors;
  focusPolicy(FocusPolicy::none);
  render();
}

Frame::Frame(
  SurfaceHost &host,
  const Rectangle &area,
  const Char &background,
  const BorderStyle &border,
  const Text &title,
  const ColorStyle *colors
):
Widget(area, background, host),
ownedDecoration_{border, border, Alignment::left},
titlePadding_{0},
framing_{},
content_(nullptr)
{
  framing_.decoration = &ownedDecoration_;
  framing_.title = title;
  framing_.state = DecorationState::inactive;
  framing_.colors = colors;
  focusPolicy(FocusPolicy::none);
  render();
}

void Frame::state(DecorationState state) {
  if (state != framing_.state) {
    framing_.state = state;
    render();
  }
}

void Frame::title(const Text &title) {
  if (framing_.title == title) {
    return;
  }
  framing_.title = title;
  render();
  layoutChanged();
}

void Frame::titlePadding(Dim padding) {
  padding = std::max(padding, Dim{0});
  if (padding == titlePadding_) {
    return;
  }
  titlePadding_ = padding;
  if (framing_.decoration == &ownedDecoration_) {
    ownedDecoration_.titlePadding(padding);
  }
  render();
  layoutChanged();
}

void Frame::render() {
  fill(background()); // nothing of an earlier frame may remain
  auto title{framing_.title};
  if (framing_.decoration != &ownedDecoration_ and titlePadding_ > 0 and not title.data.empty()) {
    for (Dim i{0}; i < titlePadding_; ++i) {
      title.data[0].insert(title.data[0].begin(), Char{' '});
      title.data[0].push_back(Char{' '});
    }
  }
  const auto &decoration{framing_.decoration? *framing_.decoration: defaultDecoration()};
  const auto &colorStyle{framing_.colors? *framing_.colors: colors()};
  write(Vector{0, 0}, decoration.draw(area().size(), framing_.state, title, background(), colorStyle));
}

} // namespace jwezel::ui
