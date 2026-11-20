#include <limits.h>

// Propagate a prior addition into the checked addition.
int example(int unused) {
    int base = INT_MAX - 2;
    int near_limit = base + 1;
    return near_limit + 2;
}
