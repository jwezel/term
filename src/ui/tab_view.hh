#pragma once

#include "focus_scope.hh"
#include "list_event.hh"
#include "viewport.hh"
#include "widget.hh"

#include <deque>
#include <term/device.hh>
#include <term/geometry.hh>
#include <term/surface.hh>
#include <utility>
#include <vector>

namespace jwezel::ui {

///
/// A widget that paints a tab strip and shows one page ViewPort at a time
///
/// Pages are created with `add()`, which returns the page's ViewPort host. Page widgets are ordinary widgets
/// constructed with that SurfaceHost and must be destroyed before the TabView; TabView owns the ViewPorts and the
/// staging surface behind them. Only the selected ViewPort is cropped and painted; inactive pages still update their
/// offscreen buffers. The tab bar is one focusable stop and the selected page's widgets follow it as a pluggable
/// `FocusScope`; switching pages changes the selected scope without editing the root focus order. A TabView can
/// itself live on a page: its scope is then nested in the hosting page's scope and traversed in place. Page mouse
/// input is translated once into page content coordinates and forwarded to the selected page's widgets. User
/// changes emit SelectEvent; programmatic select() is silent. Switching pages exposes the target page's widgets;
/// widgets on the initially selected page are current from the start and are not exposed automatically, so call
/// `select(selected())` (which also exposes the current page) or `Widget::expose()` when they need the event.
/// When a page widget has focus, switching pages returns focus to the tab bar.
struct TabView: Widget, FocusScope {
  TabView(SurfaceHost &host, const Rectangle &area, const Char &background = InheritBackground);
  explicit TabView(SurfaceHost &host, const Char &background = InheritBackground);
  TabView(const TabView &) = delete;
  TabView(TabView &&) = delete;
  auto operator=(const TabView &) -> TabView & = delete;
  auto operator=(TabView &&) -> TabView & = delete;
  ~TabView() override;

  /// Add a page with a title and return its ViewPort host
  ///
  /// @param[in]  title  The tab title
  /// @return     The page view port; construct page layouts and widgets with it as SurfaceHost
  auto add(const Text &title) -> ViewPort &;

  /// Number of pages in the tab view
  [[nodiscard]] auto pageCount() const -> Dim;

  /// Index of the selected page, or -1 before any page is added
  [[nodiscard]] auto selected() const -> Dim;

  /// Get a page ViewPort by index
  /// @param[in]  index  The tab index
  /// @return     The page view port
  /// @throws     std::out_of_range if there is no such tab
  [[nodiscard]] auto viewPort(Dim index) -> ViewPort &;

  /// Select a tab without emitting an event and expose its widgets
  ///
  /// Selecting the already selected tab again exposes the current page's widgets without changing the selection.
  /// If a page widget had focus, switching pages returns focus to the tab bar.
  ///
  /// @param[in]  index  The tab index
  /// @throws     std::out_of_range if there is no such tab
  void select(Dim index);

  /// Get the area below the tab strip in TabView-host content coordinates; before any page is added, this is the
  /// full bounds
  [[nodiscard]] auto contentArea() -> Rectangle;

  /// Get the rendered area of a tab header in TabView-host content coordinates
  [[nodiscard]] auto tabArea(Dim index) -> Rectangle;

  /// Register a handler for SelectEvent emitted by user tab changes
  auto onSelect(const Handler &handler) -> int {return this->template on<SelectEvent>(handler);}

  /// The tab strip width covers all tab titles; the height is the tab row plus the largest page content preferred
  /// extent (including explicit widget bounds, so fit and aligned layouts leave room for the page)
  [[nodiscard]] auto preferredSize() -> Vector override;
  void move(const Rectangle &area) override;
  /// Whether the position shows on the selected page through the owner widget
  [[nodiscard]] auto shows(const Vector &position, const Surface::Element *owner) const -> bool override;
  /// Propagate restyling to every page widget and repaint the tab view
  void restyle() override;

  // FocusScope: the selected page's local widget order
  [[nodiscard]] auto first() -> Widget * override;
  [[nodiscard]] auto last() -> Widget * override;
  [[nodiscard]] auto next(Widget &current) -> Widget * override;
  [[nodiscard]] auto previous(Widget &current) -> Widget * override;

  /// Whether a widget belongs to any page (traversal still visits only the selected page)
  [[nodiscard]] auto contains(const Widget *widget) const -> bool override;

  /// Whether a widget is on the currently selected page
  [[nodiscard]] auto active(const Widget *widget) const -> bool override;

  protected:
  void render() override;

  private:
  struct StagingDevice: jwezel::Device {
    void update(const jwezel::Updates &) override {}
  };

  struct StagingBackdrop: Surface::Element {
    explicit StagingBackdrop(Surface *surface): Element{surface} {surface->addElement(this);}
    [[nodiscard]] auto area() const -> Rectangle override {return Rectangle{Vector{0, 0}, VectorMax};}
    [[nodiscard]] auto text(const Rectangle &) const -> Text override {return Text{};}
    void move(const Rectangle &) override {}
  };

  struct Page {
    Page(
      jwezel::Surface *stagingSurface,
      const Rectangle &area,
      const Char &background,
      const Text &title,
      ViewPort::UpdateHandler updateHandler,
      SurfaceHost *displayHost,
      const Vector &displayOrigin
    );
    Page(const Page &) = delete;
    Page(Page &&) = delete;
    auto operator=(const Page &) -> Page & = delete;
    auto operator=(Page &&) -> Page & = delete;

    Text title;
    ViewPort viewport;
  };

  void pageUpdated(Dim index);
  void exposePage(ViewPort &viewport);
  void activate(Dim index, const Event &event);
  [[nodiscard]] auto tabState(Dim index) -> WidgetState;
  [[nodiscard]] auto tabBracketWidths() -> std::pair<Dim, Dim>;
  [[nodiscard]] auto tabWidth(Dim index, Dim left, Dim right) -> Dim;
  [[nodiscard]] auto tabAt(const Vector &position) -> Dim;
  [[nodiscard]] auto pageTarget(const Vector &rootContentPosition) -> Widget *;
  [[nodiscard]] auto liveWidget(Widget *widget) -> bool;
  [[nodiscard]] auto page(Dim index) -> Page &;
  [[nodiscard]] auto page(Dim index) const -> const Page &;
  [[nodiscard]] auto selectedViewPort() -> ViewPort &;
  [[nodiscard]] auto selectedViewPort() const -> const ViewPort &;

  struct PageUpdateGuard {
    explicit PageUpdateGuard(bool &suppressed): suppressed_{suppressed}, previous_{suppressed} {
      suppressed_ = true;
    }
    ~PageUpdateGuard() {
      suppressed_ = previous_;
    }
    bool &suppressed_;
    bool previous_;
  };

  StagingDevice stagingDevice_;
  jwezel::Surface stagingSurface_{&stagingDevice_};
  StagingBackdrop stagingBackdrop_{&stagingSurface_};
  std::deque<Page> pages_;
  Dim selected_{-1};
  Dim armedTab_{-1};
  Widget *pageGrab_{}; // weak reference to a widget on the selected page
  bool suppressPageUpdates_{false};
};

} // namespace jwezel::ui
