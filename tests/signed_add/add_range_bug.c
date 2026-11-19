#include <limits.h>

int example(unsigned char input) {
  int offset = input * 2;
  return (INT_MAX - 509) + offset;
}
