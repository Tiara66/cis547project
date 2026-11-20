// Variable-index test: cross_block.
// The parameter range must be propagated into the array access.
int example(unsigned char input) {
    unsigned char a[511] = {0};
    unsigned int index = input * 2 + 1;
    if (input) {
        return a[index];
    }
    return 0;
}
