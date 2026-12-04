// Dynamic CFG integration: narrow_phi.
int example(int input) {
    int a[2] = {0};
    int i = 0;
    while (input) {
        i = 1;
        input = 0;
    }
    return a[i + 1]; // CHECK
}
