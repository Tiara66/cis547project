// Dynamic CFG integration: loop_exit.
int example(int input) {
    int a[5] = {0};
    int i = 0;
    while (i < 4) {
        ++i;
    }
    return a[i]; // CHECK
}
