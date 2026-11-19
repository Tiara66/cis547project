#include "Interval.h"

#include <algorithm>
#include <ostream>

namespace interval {

Interval Interval::bottom() { return Interval(); }

Interval Interval::top() { return fromBounds(std::nullopt, std::nullopt); }

Interval Interval::constant(int64_t value) { return closed(value, value); }

Interval Interval::closed(int64_t lower, int64_t upper) {
  return fromBounds(lower, upper);
}

Interval Interval::fromBounds(std::optional<int64_t> lower,
                              std::optional<int64_t> upper) {
  if (lower && upper && *lower > *upper)
    return bottom();
  Interval result;
  result.empty_ = false;
  result.lower_ = lower;
  result.upper_ = upper;
  return result;
}

bool Interval::isBottom() const { return empty_; }

bool Interval::isTop() const { return !empty_ && !lower_ && !upper_; }

bool Interval::isBounded() const { return !empty_ && lower_ && upper_; }

bool Interval::isSingleton() const { return isBounded() && lower_ == upper_; }

std::optional<int64_t> Interval::lowerBound() const { return lower_; }

std::optional<int64_t> Interval::upperBound() const { return upper_; }

bool Interval::contains(int64_t value) const {
  return !empty_ && (!lower_ || *lower_ <= value) &&
         (!upper_ || value <= *upper_);
}

bool Interval::isSubsetOf(const Interval &other) const {
  if (empty_)
    return true;
  if (other.empty_)
    return false;
  return (!other.lower_ || (lower_ && *other.lower_ <= *lower_)) &&
         (!other.upper_ || (upper_ && *upper_ <= *other.upper_));
}

Interval Interval::join(const Interval &other) const {
  if (empty_)
    return other;
  if (other.empty_)
    return *this;
  std::optional<int64_t> lower, upper;
  if (lower_ && other.lower_)
    lower = std::min(*lower_, *other.lower_);
  if (upper_ && other.upper_)
    upper = std::max(*upper_, *other.upper_);
  return fromBounds(lower, upper);
}

Interval Interval::meet(const Interval &other) const {
  if (empty_ || other.empty_)
    return bottom();
  auto lower = lower_ ? lower_ : other.lower_;
  auto upper = upper_ ? upper_ : other.upper_;
  if (lower_ && other.lower_)
    lower = std::max(*lower_, *other.lower_);
  if (upper_ && other.upper_)
    upper = std::min(*upper_, *other.upper_);
  return fromBounds(lower, upper);
}

std::string Interval::toString() const {
  if (isBottom())
    return "bottom";
  if (isTop())
    return "top";
  return "[" + (lower_ ? std::to_string(*lower_) : "-inf") + ", " +
         (upper_ ? std::to_string(*upper_) : "+inf") + "]";
}

bool Interval::operator==(const Interval &other) const {
  return empty_ == other.empty_ && lower_ == other.lower_ && upper_ == other.upper_;
}

bool Interval::operator!=(const Interval &other) const { return !(*this == other); }

std::ostream &operator<<(std::ostream &out, const Interval &value) {
  return out << value.toString();
}

} // namespace interval
