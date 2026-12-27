#pragma once

#include <term/event.hh>

namespace jwezel::ui {

///
/// Notification that a widget's ViewPort became current and it can refresh
///
/// ExposeEvent has no input cause and is separate from input-driven `UiEvent`s and from any widget visibility
/// state. A controller (`TabView`) emits it through `Widget::expose()` on the widgets of the page whose ViewPort
/// became current.
struct ExposeEvent: jwezel::BaseEvent {
  ExposeEvent() = default;

  CLASS_ID(ExposeEvent);
};

} // namespace jwezel::ui
