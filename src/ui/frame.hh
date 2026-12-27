#pragma once

#include "color_style.hh"
#include "container.hh"
#include "decoration.hh"
#include "widget.hh"

#include <term/geometry.hh>

namespace jwezel::ui {

///
/// Frame around other elements
///
/// A frame is drawn by a decoration like the frame of a window and has a state, but it
/// is not a window and does not follow the focus: its state is set by whoever
/// knows when it should look active.
///
/// A frame constructed with a `BorderStyle` owns a `BoxDecoration` with that border in both states. `titlePadding`
/// adds spaces on each side of the title in the top border. A frame without an explicit color style uses the colors
/// of its root.
struct Frame: Widget {

  Frame() = delete;

  ///
  /// Create Frame with a decoration
  ///
  /// @param      host        The host Surface and root context
  /// @param      area        The area
  /// @param      background  The background
  /// @param[in]  decoration  Optional decoration (weak reference; must outlive the frame)
  /// @param      content     Optional content element (weak reference; must outlive the frame)
  /// @param      title       The title
  /// @param[in]  colors      Optional color style (weak reference; must outlive the frame)
  explicit Frame(
    SurfaceHost &host,
    const Rectangle &area=RectangleDefault,
    const Char &background=InheritBackground,
    const Decoration *decoration=nullptr,
    ui::Element *content=nullptr,
    const Text &title={},
    const ColorStyle *colors=nullptr
  );

  ///
  /// Create Frame with an owned decoration using the given border style in both states
  ///
  /// @param      host        The host Surface and root context
  /// @param      area        The area
  /// @param      background  The background
  /// @param[in]  border      The border style
  /// @param      title       The title
  /// @param[in]  colors      Optional color style (weak reference; must outlive the frame)
  Frame(
    SurfaceHost &host,
    const Rectangle &area,
    const Char &background,
    const BorderStyle &border,
    const Text &title={},
    const ColorStyle *colors=nullptr
  );

  ~Frame() override = default;

  Frame(const Frame &) = delete;

  Frame(Frame &&) = delete;

  auto operator=(const Frame &) -> Frame & = delete;

  auto operator=(Frame &&) -> Frame & = delete;

  [[nodiscard]] auto state() const -> DecorationState {return framing_.state;}

  void state(DecorationState state);

  [[nodiscard]] auto title() const -> const Text & {return framing_.title;}

  void title(const Text &title);

  /// Get the number of spaces added on each side of the title in the top border
  [[nodiscard]] auto titlePadding() const -> Dim {return titlePadding_;}

  /// Set the number of spaces added on each side of the title and redraw
  void titlePadding(Dim padding);

  protected:
  void render() override;

  private:
  BoxDecoration ownedDecoration_;
  Dim titlePadding_{0};
  Framing framing_;
  ui::Element *content_;         // weak reference
};

} // namespace jwezel::ui
