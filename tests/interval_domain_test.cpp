#include "Interval.h"

#include <cstdlib>
#include <iostream>
#include <limits>
#include <sstream>
#include <vector>

using interval::Interval;

// Do not use assert: these checks must also run in Release builds with NDEBUG.
static void require(bool condition, const char *message) {
  if (!condition) {
    std::cerr << "FAIL: " << message << '\n';
    std::exit(EXIT_FAILURE);
  }
}

int main() {
  const auto bottom = Interval::bottom();
  const auto top = Interval::top();
  const auto a = Interval::closed(1, 3);
  const auto b = Interval::closed(5, 7);
  const auto lowerOnly = Interval::fromBounds(0, std::nullopt);
  const auto upperOnly = Interval::fromBounds(std::nullopt, 3);
  const auto minimum = std::numeric_limits<int64_t>::min();
  const auto maximum = std::numeric_limits<int64_t>::max();
  const auto fullFinite = Interval::closed(minimum, maximum);

  require(Interval() == bottom, "default state is unreachable");
  require(top != bottom && top.isTop() && bottom.isBottom(), "top differs from bottom");
  require(!bottom.isBounded() && !bottom.isSingleton(), "bottom is not a finite interval");
  require(!top.isBounded() && !top.isSingleton(), "top is not a finite interval");
  require(Interval::closed(4, 3) == bottom, "reversed bounds normalize to bottom");
  require(Interval::constant(-2).isSingleton(), "constant is a singleton");
  require(a.lowerBound() == 1 && a.upperBound() == 3, "finite endpoint access");
  require(!lowerOnly.upperBound() && !upperOnly.lowerBound(), "infinite endpoint access");
  require(a.contains(1) && a.contains(3) && !a.contains(0) && !a.contains(4),
          "closed interval includes its endpoints");
  require(!bottom.contains(0), "bottom has no members");
  require(a.join(b) == Interval::closed(1, 7), "join fills the gap");
  require(a.meet(b) == bottom, "disjoint intersection is unreachable");
  require(a.meet(Interval::closed(3, 5)) == Interval::constant(3),
          "touching intervals intersect at one point");
  require(lowerOnly.meet(upperOnly) == Interval::closed(0, 3),
          "intersect opposing infinite bounds");
  require(lowerOnly.join(upperOnly) == top, "join opposing infinite bounds");
  require(lowerOnly.contains(maximum) && !lowerOnly.contains(-1), "lower-only membership");
  require(upperOnly.contains(minimum) && !upperOnly.contains(4), "upper-only membership");
  require(fullFinite.isBounded() && fullFinite != top, "finite machine limits are not infinity");
  require(top.contains(minimum) && top.contains(maximum), "top includes machine limits");
  require(Interval::constant(minimum).join(Interval::constant(maximum)) == fullFinite,
          "extreme endpoints do not overflow");
  require(fullFinite.meet(Interval::constant(maximum)) == Interval::constant(maximum),
          "intersection at maximum endpoint");
  require(bottom.toString() == "bottom" && top.toString() == "top", "special state printing");
  require(lowerOnly.toString() == "[0, +inf]" && upperOnly.toString() == "[-inf, 3]",
          "infinite endpoint printing");
  std::ostringstream text;
  text << Interval::closed(-2, 5);
  require(text.str() == "[-2, 5]", "stream printing");

  // Concrete-set oracle for all finite intervals over [-3, 3]. This checks
  // membership, intersection, inclusion and the convex hull independently.
  std::vector<Interval> finite{bottom};
  for (int lo = -3; lo <= 3; ++lo)
    for (int hi = lo; hi <= 3; ++hi)
      finite.push_back(Interval::closed(lo, hi));
  for (const auto &x : finite) {
    for (const auto &y : finite) {
      bool subset = true, any = false;
      int first = 0, last = 0;
      for (int value = -4; value <= 4; ++value) {
        const bool inX = x.contains(value), inY = y.contains(value);
        if (inX && !inY)
          subset = false;
        require(x.meet(y).contains(value) == (inX && inY), "concrete intersection oracle");
        if (inX || inY) {
          if (!any)
            first = value;
          last = value;
          any = true;
        }
      }
      const auto hull = any ? Interval::closed(first, last) : bottom;
      require(x.join(y) == hull, "concrete convex-hull oracle");
      require(x.isSubsetOf(y) == subset, "concrete inclusion oracle");
    }
  }

  // Lattice laws cover finite intervals, both infinities and int64_t extremes.
  auto values = finite;
  values.insert(values.end(), {top, lowerOnly, upperOnly, fullFinite,
                              Interval::constant(minimum), Interval::constant(maximum)});
  for (const auto &x : values) {
    require(x.join(bottom) == x && x.meet(top) == x, "lattice identities");
    require(x.join(top) == top && x.meet(bottom) == bottom, "lattice extrema");
    require(x.join(x) == x && x.meet(x) == x, "idempotence");
    for (const auto &y : values) {
      require(x.join(y) == y.join(x) && x.meet(y) == y.meet(x), "commutativity");
      require(x.meet(x.join(y)) == x && x.join(x.meet(y)) == x, "absorption");
      require(x.isSubsetOf(y) == (x.join(y) == y), "order agrees with join");
      require(x.isSubsetOf(y) == (x.meet(y) == x), "order agrees with meet");
      for (const auto &z : values) {
        require(x.join(y).join(z) == x.join(y.join(z)), "join associativity");
        require(x.meet(y).meet(z) == x.meet(y.meet(z)), "meet associativity");
        if (x.isSubsetOf(y)) {
          require(x.join(z).isSubsetOf(y.join(z)), "join monotonicity");
          require(x.meet(z).isSubsetOf(y.meet(z)), "meet monotonicity");
        }
      }
    }
  }
  std::cout << "Interval domain tests passed (concrete oracle and lattice laws)\n";
}
