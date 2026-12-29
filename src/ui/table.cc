#include "table.hh"

#include "root.hh"

namespace jwezel::ui {

auto tableBackground(const Char &background, SurfaceHost &host) -> Char {
  return background == InheritBackground? host.root()->host().background(): background;
}

} // namespace jwezel::ui
