#include <limits.h>
int example(int x) {
  int i = 0;
  while (i < 10) ++i;
  return i + (INT_MAX - 10);
}
