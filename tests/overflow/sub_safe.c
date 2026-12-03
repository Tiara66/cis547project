#include <limits.h>
int example(unsigned char x) {
  int base = INT_MIN + 255;
  return base - x;
}
