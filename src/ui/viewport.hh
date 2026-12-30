#pragma once

#include "focus_scope.hh"
#include "surface_host.hh"

#include <term/element_device.hh>
#include <term/geometry.hh>
#include <term/text.hh>
#include <term/update.hh>

#include <functional>
#include <utility>
#include <vector>

namespace jwezel::ui {

struct Root;
struct Widget;

///
/// A visibility-oriented view into a content surface, backed by a content-coordinate text buffer
///
/// ViewPort is dumb: it hosts widget TextElements on its inherited ElementDevice content surface, applies their
/// updates to `buffer_`, exposes a background-padded `crop()`, and owns no visibility flag or scroll state. Its
/// content widgets are not root focus-chain entries; ViewPort exposes them as a local FocusScope over its weak
/// attachment order so an owner control can attach the scope to itself in the root. `displayArea()` maps the view
/// port's visible content rectangle to the display and clips it to the host chain.
struct ViewPort: jwezel::ElementDevice, SurfaceHost, FocusScope {
  using UpdateHandler = std::function<void(ViewPort &, const std::vector<Rectangle> &)>;

  /// Create a view port on a staging surface
  ///
  /// @param      hostSurface    The staging surface that owns this element; must outlive the view port
  /// @param      area           Display area on the staging surface (local size is the visible content size)
  /// @param      background     Background cell
  /// @param      updateHandler  Called after the buffer changed, with content-coordinate changed areas
  /// @param      displayHost    SurfaceHost used for root lookup and display coordinate mapping; weak reference,
  ///                            must outlive the view port or be null. A null host uses identity display mapping
  ///                            without clipping and makes root() throw.
  /// @param      displayOrigin  Host-content position of this view port's content origin
  ViewPort(
    jwezel::Surface *hostSurface,
    const Rectangle &area,
    const Char &background = Space,
    UpdateHandler updateHandler = {},
    SurfaceHost *displayHost = nullptr,
    const Vector &displayOrigin = Vector{}
  );

  ~ViewPort() override = default;

  ViewPort(const ViewPort &) = delete;
  ViewPort(ViewPort &&) = delete;
  auto operator=(const ViewPort &) -> ViewPort & = delete;
  auto operator=(ViewPort &&) -> ViewPort & = delete;

  // SurfaceHost
  /// Get the root of the display host
  /// @return root of the display host
  /// @throws std::logic_error if the view port has no display host
  [[nodiscard]] auto root() -> Root * override;
  [[nodiscard]] auto surface() -> jwezel::Surface & override;
  [[nodiscard]] auto surfaceOrigin() const -> Vector override;
  [[nodiscard]] auto contentArea() const -> Rectangle override;
  [[nodiscard]] auto displayPosition(const Vector &surfacePosition) const -> Vector override;
  [[nodiscard]] auto displayArea() const -> Rectangle override;
  void ensure(const Rectangle &area) override;
  void widgetAttached(Widget &widget) override;
  void widgetDetached(Widget &widget) override;
  [[nodiscard]] auto addGeometryListener(GeometryListener listener) -> int override;
  void removeGeometryListener(int listener) override;

  // FocusScope
  [[nodiscard]] auto first() -> Widget * override;
  [[nodiscard]] auto last() -> Widget * override;
  [[nodiscard]] auto next(Widget &current) -> Widget * override;
  [[nodiscard]] auto previous(Widget &current) -> Widget * override;
  [[nodiscard]] auto contains(const Widget *widget) const -> bool override;

  /// Apply content-surface updates to the buffer and notify the update handler
  void update(const jwezel::Updates &updates) override;

  /// Get a background-padded crop of the whole content area
  /// @param area crop area; RectangleMax selects the visible content area
  /// @return background-padded text for the selected area
  [[nodiscard]] auto text(const Rectangle &area = RectangleMax) const -> Text override;

  /// Get a background-padded crop of the content buffer
  /// @param area crop area in content coordinates
  /// @return background-padded text, clipping parts outside the buffer
  [[nodiscard]] auto crop(const Rectangle &area) const -> Text;

  /// Get the content-coordinate buffer
  [[nodiscard]] auto buffer() const -> const Text & {return buffer_;}

  /// Get the size of the content-coordinate buffer
  [[nodiscard]] auto bufferSize() const -> Vector {return buffer_.size();}

  /// Set the display-host content position of the content origin
  void displayOrigin(const Vector &origin);

  /// Get the display-host content position of the content origin
  [[nodiscard]] auto displayOrigin() const -> Vector {return displayOrigin_;}

  /// Handle a move of the view port's display area
  /// @return true, because the view port reclips and relays its contents
  auto moveEvent(const Rectangle &area) -> bool override;

  private:
  void layout();

  Text buffer_;
  UpdateHandler updateHandler_;
  SurfaceHost *displayHost_; // weak reference, must outlive the view port
  Vector displayOrigin_;
  std::vector<Widget *> focusOrder_; // weak references, in widget attachment order
  std::vector<std::pair<int, GeometryListener>> geometryListeners_;
  int nextGeometryListener_{1};
};

} // namespace jwezel::ui
