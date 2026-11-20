// Variable-index test: signed_index.
// The parameter range must be propagated into the array access.
int example(signed char input) {
    unsigned char a[256] = {0};
    int index = input + 127;
    return a[index];
}
