#include <limits.h>
int example(int x) {
  if (x > INT_MAX / 2) return 0;
  if (x < INT_MIN / 2) return 0;
  return x * 2;
}
