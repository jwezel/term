#pragma once

#include <cmath>
#include <vector>

#include <term/geometry.hh>

namespace jwezel::ui {

///
/// Distribute a total length over slots by relative weight
///
/// Missing entries in `weights` use a weight of 1. If the total weight is non-positive every slot receives zero.
/// Cumulative rounding keeps the sum equal to `total`, matching the distribution used by `Box` and `Grid`.
///
/// @param[in]  weights  Relative weights; missing entries default to 1
/// @param[in]  count    Number of slots
/// @param[in]  total    Total length to distribute
///
/// @return     One length per slot
[[nodiscard]] inline auto weightedLengths(const std::vector<double> &weights, Dim count, Dim total) -> std::vector<Dim> {
  std::vector<Dim> lengths(static_cast<std::size_t>(count), 0);
  auto weightAt{
    [&weights](Dim index) -> double {
      return static_cast<std::size_t>(index) < weights.size()?
        weights[static_cast<std::size_t>(index)]:
        1.;
    }
  };
  auto weightSum{0.};
  for (Dim i{0}; i < count; ++i) {
    weightSum += weightAt(i);
  }
  if (weightSum <= 0.) {
    return lengths;
  }
  auto accumulatedWeight{0.};
  auto previous{Dim{0}};
  for (Dim i{0}; i < count; ++i) {
    accumulatedWeight += weightAt(i);
    const auto end{toDim(std::llround(static_cast<double>(total) * accumulatedWeight / weightSum))};
    lengths[static_cast<std::size_t>(i)] = toDim(end - previous);
    previous = end;
  }
  return lengths;
}

} // namespace jwezel::ui
