#include "ui/layout_weights.hh"

#include <doctest/doctest.h>

#include <vector>

TEST_CASE("Layout weights") {
  CHECK_EQ(
    jwezel::ui::weightedLengths({1., 2., 3.}, 3, 10),
    (std::vector<jwezel::Dim>{2, 3, 5})
  );
  CHECK_EQ(
    jwezel::ui::weightedLengths({1.}, 3, 12),
    (std::vector<jwezel::Dim>{4, 4, 4})
  );
  CHECK_EQ(
    jwezel::ui::weightedLengths({0., 0.}, 2, 10),
    (std::vector<jwezel::Dim>{0, 0})
  );
  CHECK_EQ(
    jwezel::ui::weightedLengths({1., 1.}, 2, 5),
    (std::vector<jwezel::Dim>{3, 2})
  );
}
