#pragma once

#include <cstdint>
#include <iosfwd>
#include <optional>
#include <string>

namespace interval {

// A convex set of mathematical integers, independent of LLVM and machine types.
// Finite endpoints use int64_t; missing lower/upper endpoints mean -/+ infinity.
// Bottom is the empty set (unreachable); top is all integers (unknown).
// A default-constructed interval is bottom. Unknown inputs must use top().
class Interval {
public:
  Interval() = default;

  static Interval bottom();
  static Interval top();
  static Interval constant(int64_t value);
  // Inclusive bounds. Reversed finite bounds produce bottom, not a reordered range.
  static Interval closed(int64_t lower, int64_t upper);
  static Interval fromBounds(std::optional<int64_t> lower,
                             std::optional<int64_t> upper);

  bool isBottom() const;
  bool isTop() const;
  bool isBounded() const;
  bool isSingleton() const;

  // Check isBottom() first: bottom has no endpoints and also returns nullopt.
  std::optional<int64_t> lowerBound() const;
  std::optional<int64_t> upperBound() const;

  bool contains(int64_t value) const;
  bool isSubsetOf(const Interval &other) const;

  // Least interval containing both operands; gaps between operands are included.
  Interval join(const Interval &other) const;
  // Exact intersection; disjoint operands produce bottom.
  Interval meet(const Interval &other) const;

  std::string toString() const;
  bool operator==(const Interval &other) const;
  bool operator!=(const Interval &other) const;

private:
  bool empty_ = true;
  std::optional<int64_t> lower_;
  std::optional<int64_t> upper_;
};

std::ostream &operator<<(std::ostream &out, const Interval &value);

} // namespace interval
