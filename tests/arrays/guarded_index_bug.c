// Dynamic CFG integration: guarded_index.
int example(int input) {
    int a[4] = {0};
    if (input >= 0 && input <= 4) {
        return a[input]; // CHECK
    }
    return 0;
}
