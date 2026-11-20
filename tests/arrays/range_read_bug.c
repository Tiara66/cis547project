// Variable-index test: range_read.
// The parameter range must be propagated into the array access.
int example(unsigned char input) {
    unsigned char a[256] = {0};
    unsigned int index = input + 256;
    return a[index];
}
