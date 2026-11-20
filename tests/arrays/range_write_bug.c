// Variable-index test: range_write.
// The parameter range must be propagated into the array access.
int example(unsigned char input) {
    unsigned char a[256] = {0};
    unsigned int index = input + 1;
    a[index] = 1;
    return 0;
}
