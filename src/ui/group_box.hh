#pragma once

#include "box.hh"
#include "container.hh"
#include "frame.hh"
#include "widget.hh"

#include <term/text.hh>

namespace jwezel::ui {

/// A titled frame that groups and lays out related widgets
///
/// A group box is a focus-less Frame: the base Frame paints the border and title (with one space of padding on
/// each side) using the supplied `BorderStyle` (default light solid) and the existing `frame.inactive` /
/// `title.inactive` color roles. It does not derive from `Container` and does not host a Surface: the private `Box`
/// is only a layout helper. Children are ordinary widgets created with the same `SurfaceHost`, added with `add()`,
/// and remain externally owned; declare the group box before its children so they are destroyed first. The border
/// reserves one cell on every side, and the supplied `BoxLayout` padding adds inner spacing.
struct GroupBox: Frame {
  ///
  /// Create GroupBox with an explicit area
  ///
  /// @param      host        The host Surface and root context
  /// @param      area        The area
  /// @param      title       The title shown in the top border
  /// @param      layout      The content layout policy; its padding adds to the border inset
  /// @param      orientation The direction in which children are arranged
  /// @param      background  The background
  /// @param[in]  border      The border style
  GroupBox(
    SurfaceHost &host,
    const Rectangle &area,
    const Text &title = {},
    const BoxLayout &layout = {},
    Orientation orientation = Orientation::vertical,
    const Char &background = InheritBackground,
    const BorderStyle &border = {}
  );

  ///
  /// Create GroupBox with its area assigned by the parent layout (e.g. a Box)
  ///
  /// @param      host        The host Surface and root context
  /// @param      title       The title shown in the top border
  /// @param      layout      The content layout policy; its padding adds to the border inset
  /// @param      orientation The direction in which children are arranged
  /// @param      background  The background
  /// @param[in]  border      The border style
  explicit GroupBox(
    SurfaceHost &host,
    const Text &title = {},
    const BoxLayout &layout = {},
    Orientation orientation = Orientation::vertical,
    const Char &background = InheritBackground,
    const BorderStyle &border = {}
  );

  GroupBox(const GroupBox &) = delete;

  GroupBox(GroupBox &&) = delete;

  auto operator=(const GroupBox &) -> GroupBox & = delete;

  auto operator=(GroupBox &&) -> GroupBox & = delete;

  ~GroupBox() override;

  /// Add a child widget or nested layout to the content layout
  ///
  /// @param      child  The child; declare it after the group box so it is destroyed first
  ///
  /// @return     This group box
  auto add(ui::Element &child) -> GroupBox &;

  /// Remove a child from the content layout
  ///
  /// @param      child  The child
  void remove(ui::Element &child);

  /// Get the area available to children, inside the border and padding
  [[nodiscard]] auto contentArea() -> Rectangle;

  /// The content preferred size plus border padding, widened to fit the title
  [[nodiscard]] auto preferredSize() -> Vector override;

  /// Move the frame and arrange the children in the new area
  ///
  /// @param[in]  area  The new area, relative to the host content
  void move(const Rectangle &area) override;

  private:
  struct LayoutBridge: Container {
    explicit LayoutBridge(GroupBox &group):
    Container{nullptr},
    group_{group}
    {}

    void layoutChanged() override;

    void move(const Rectangle &) override {}

    [[nodiscard]] auto bounds() -> Rectangle override {return Rectangle{};}

    GroupBox &group_;
  };

  void propagateLayoutChanged();

  Dim inset_{1};
  LayoutBridge layoutBridge_;
  Box content_;
};

} // namespace jwezel::ui
