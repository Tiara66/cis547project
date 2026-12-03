#include <limits.h>
unsigned example(unsigned char input) {
  unsigned scaled = input * 2U;
  return (UINT_MAX - 510U) + scaled;
}
