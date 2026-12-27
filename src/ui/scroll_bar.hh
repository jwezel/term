#pragma once

#include "ui_event.hh"
#include "ui_style.hh"
#include "widget.hh"

#include <term/text.hh>

namespace jwezel::ui {

///
/// Axis along which a scrollbar scrolls
enum class ScrollOrientation: u1 {
  vertical,   ///< Scrolls rows; the bar is a column
  horizontal  ///< Scrolls columns; the bar is a row
};

///
/// The visible thumb of a scrollbar, in track coordinates
struct ScrollBarGeometry {
  Dim thumbStart{0};  ///< First cell of the thumb
  Dim thumbLength{0}; ///< Number of cells of the thumb; zero when nothing scrolls

  [[nodiscard]] auto operator==(const ScrollBarGeometry &) const -> bool = default;
};

///
/// What a position on the track of a scrollbar hits
enum class ScrollBarHit: u1 {
  none,        ///< Nothing scrolls or the position is outside the track
  trackBefore, ///< The track before the thumb
  thumb,       ///< The thumb itself
  trackAfter   ///< The track after the thumb
};

///
/// Get the visible thumb of a scrollbar
///
/// Integer geometry for a track of @a track cells showing a @a viewport of @a content cells at @a offset. The thumb
/// has at least one cell and reaches the end of the track exactly at the last offset. When everything fits, the
/// thumb has zero length.
///
/// @param[in]  track     Number of cells of the track
/// @param[in]  content   Number of cells of the content
/// @param[in]  viewport  Number of cells visible at a time
/// @param[in]  offset    First visible cell of the content
///
/// @return     The thumb geometry
[[nodiscard]] auto scrollBarGeometry(Dim track, Dim content, Dim viewport, Dim offset) -> ScrollBarGeometry;

///
/// Hit-test a position on the track
///
/// @param[in]  track     Number of cells of the track
/// @param[in]  content   Number of cells of the content
/// @param[in]  viewport  Number of cells visible at a time
/// @param[in]  offset    First visible cell of the content
/// @param[in]  position  Position along the track, in track coordinates
///
/// @return     What the position hits
[[nodiscard]] auto scrollBarHit(
  Dim track,
  Dim content,
  Dim viewport,
  Dim offset,
  Dim position
) -> ScrollBarHit;

///
/// Get the offset while dragging the thumb
///
/// @param[in]  track          Number of cells of the track
/// @param[in]  content        Number of cells of the content
/// @param[in]  viewport       Number of cells visible at a time
/// @param[in]  startOffset    Offset when the drag started
/// @param[in]  pressPosition  Track position where the drag started
/// @param[in]  position       Current track position
///
/// @return     The new offset, clamped to the valid range
[[nodiscard]] auto scrollBarDragOffset(
  Dim track,
  Dim content,
  Dim viewport,
  Dim startOffset,
  Dim pressPosition,
  Dim position
) -> Dim;

///
/// Get the offset after clicking the track outside the thumb
///
/// @param[in]  track     Number of cells of the track
/// @param[in]  content   Number of cells of the content
/// @param[in]  viewport  Number of cells visible at a time
/// @param[in]  offset    Current offset
/// @param[in]  position  Position along the track, in track coordinates
///
/// @return     The new offset, clamped to the valid range
[[nodiscard]] auto scrollBarPageOffset(
  Dim track,
  Dim content,
  Dim viewport,
  Dim offset,
  Dim position
) -> Dim;

///
/// Draw a scrollbar into an existing canvas
///
/// The track and thumb glyphs come from the UI style, the colors from the color style. A bar that has nothing to
/// scroll draws only the track.
///
/// @param      canvas        The canvas to draw into
/// @param[in]  trackArea     The area of the bar, in canvas coordinates
/// @param[in]  orientation   The orientation of the bar
/// @param[in]  content       Number of cells of the content
/// @param[in]  viewport      Number of cells visible at a time
/// @param[in]  offset        First visible cell of the content
/// @param[in]  active        Whether the thumb is being dragged
/// @param[in]  style         The UI style
/// @param[in]  colors        The color style
void paintScrollBar(
  Text &canvas,
  const Rectangle &trackArea,
  ScrollOrientation orientation,
  Dim content,
  Dim viewport,
  Dim offset,
  bool active,
  const UiStyle &style,
  const ColorStyle &colors
);

///
/// Notification that a scrollbar moved the view by user input
struct ScrollEvent: UiEvent {
  ///
  /// Describe the new offset
  /// @param cause Input event that moved the bar.
  /// @param offset First visible cell of the content.
  ScrollEvent(const Cause &cause, Dim offset):
  UiEvent{cause},
  offset_{offset}
  {}

  ///
  /// The first visible cell of the content
  [[nodiscard]] auto offset() const -> Dim {return offset_;}

  private:
  Dim offset_;

  CLASS_ID(ScrollEvent);
};

///
/// A scrollbar widget
///
/// The bar shows the position of a viewport in content that is larger than it. It does not scroll anything itself:
/// the application keeps the content, updates the bar with `set`, and applies the offset of `ScrollEvent` when the
/// user drags the thumb, clicks the track, or turns the wheel. The bar never takes the keyboard focus.
///
/// Widgets that scroll their own content, like list boxes and text areas, draw the same bar with `paintScrollBar`
/// and use the geometry helpers, so they look and behave like this widget.
struct ScrollBar: Widget {
  using Handler = ui::Element::Handler;

  ///
  /// Create ScrollBar with an explicit area
  ///
  /// @param      host       The host Surface and root context
  /// @param      area         The area
  /// @param      orientation  The orientation
  /// @param      background   The background
  ScrollBar(
    SurfaceHost &host,
    const Rectangle &area,
    ScrollOrientation orientation = ScrollOrientation::vertical,
    const Char &background = InheritBackground
  );

  ///
  /// Create ScrollBar with its area assigned by the parent layout (e.g. a Box)
  ///
  /// @param      host       The host Surface and root context
  /// @param      orientation  The orientation
  /// @param      background   The background
  explicit ScrollBar(
    SurfaceHost &host,
    ScrollOrientation orientation = ScrollOrientation::vertical,
    const Char &background = InheritBackground
  );

  ScrollBar(const ScrollBar &) = delete;

  ScrollBar(ScrollBar &&) = delete;

  auto operator=(const ScrollBar &) -> ScrollBar & = delete;

  auto operator=(ScrollBar &&) -> ScrollBar & = delete;

  ~ScrollBar() override = default;

  ///
  /// Get the orientation
  [[nodiscard]] auto orientation() const -> ScrollOrientation {return orientation_;}

  ///
  /// Get the number of cells of the content, as of the last `set`
  [[nodiscard]] auto content() const -> Dim {return content_;}

  ///
  /// Get the number of cells visible at a time, as of the last `set`
  [[nodiscard]] auto viewport() const -> Dim {return viewport_;}

  ///
  /// Get the first visible cell of the content
  [[nodiscard]] auto offset() const -> Dim {return offset_;}

  ///
  /// Set the geometry the bar shows; silent, does not emit a `ScrollEvent`
  ///
  /// @param[in]  content   Number of cells of the content
  /// @param[in]  viewport  Number of cells visible at a time
  /// @param[in]  offset    First visible cell of the content, clamped to the valid range
  void set(Dim content, Dim viewport, Dim offset);

  ///
  /// Whether the content is larger than the viewport
  [[nodiscard]] auto scrollable() const -> bool {return viewport_ > 0 and content_ > viewport_;}

  ///
  /// The thickness of the bar along its cross axis; it has no preference along the main axis
  [[nodiscard]] auto preferredSize() -> Vector override;

  ///
  /// Register a handler for user scrolls
  auto onScroll(const Handler &handler) -> int {return on<ScrollEvent>(handler);}

  protected:
  void render() override;

  private:
  [[nodiscard]] auto trackSize() const -> Dim;

  [[nodiscard]] auto axisPosition(const Vector &position) const -> Dim;

  void registerHandlers();

  auto handleMouseButton(const Event &event) -> bool;

  auto handleMouseMove(const Event &event) -> bool;

  void report(Dim offset, const Event &event);

  ScrollOrientation orientation_;
  Dim content_{0};
  Dim viewport_{0};
  Dim offset_{0};
  bool dragging_{false};
  Dim dragStartOffset_{0};
  Dim dragStartPosition_{0};
};

} // namespace jwezel::ui
