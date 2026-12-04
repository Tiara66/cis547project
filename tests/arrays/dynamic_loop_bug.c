// Dynamic CFG integration: dynamic_loop.
int example(int input) {
    int a[4] = {0};
    for (int i = 0; i <= 4; ++i) {
        a[i] = i; // CHECK
    }
    return 0;
}
