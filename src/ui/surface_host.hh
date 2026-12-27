#pragma once

#include <term/geometry.hh>

#include <functional>

namespace jwezel {

struct Surface;

} // namespace jwezel

namespace jwezel::ui {

struct Root;
struct Widget;

///
/// Host of a group of widgets: its Surface, root context, and coordinate mapping
///
/// A SurfaceHost is not a Container. Widgets attach directly to its surface and use it to reach their root and to
/// translate host-relative coordinates to display coordinates. ViewPort and future scrolling hosts implement the
/// same interface; `displayArea()` gives the visible display rectangle for clipping and visibility checks.
struct SurfaceHost {
  using GeometryListener = std::function<void()>;

  virtual ~SurfaceHost() = default;

  /// UI root that owns focus, actions, colors, style, and host window geometry.
  [[nodiscard]] virtual auto root() -> Root * = 0;

  /// Surface that widgets attach to.
  [[nodiscard]] virtual auto surface() -> jwezel::Surface & = 0;

  /// Offset from UI content coordinates (0-based) to raw Surface coordinates.
  [[nodiscard]] virtual auto surfaceOrigin() const -> Vector = 0;

  /// Content area in UI host-relative coordinates.
  [[nodiscard]] virtual auto contentArea() const -> Rectangle = 0;

  /// Convert a raw Surface position to display coordinates.
  [[nodiscard]] virtual auto displayPosition(const Vector &surfacePosition) const -> Vector = 0;

  /// Get the visible display rectangle of this host, clipped by its own hosts
  ///
  /// Widgets hosted by this host are only shown where their mapped fragments intersect this area and the visible
  /// fragments of the host window. A ViewPort clips to its content size; a Root clips to its content area.
  [[nodiscard]] virtual auto displayArea() const -> Rectangle = 0;

  /// Make sure the host can show the given host-relative area.
  virtual void ensure(const Rectangle &area) = 0;

  /// Called once after a widget attaches to this host.
  virtual void widgetAttached(Widget &widget) = 0;

  /// Called when a widget attached to this host is about to be destroyed.
  ///
  /// Hosts that keep weak widget references in local orders use this to forget the widget. The default does nothing.
  virtual void widgetDetached(Widget &/*widget*/) {}

  /// Optional geometry observers for layout helpers.
  virtual auto addGeometryListener(GeometryListener listener) -> int = 0;
  virtual void removeGeometryListener(int listener) = 0;
};

} // namespace jwezel::ui
