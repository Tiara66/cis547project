// Dynamic CFG integration: phi_index.
int example(int input) {
    int a[4] = {0};
    int index;
    if (input) {
        index = 1;
    } else {
        index = 3;
    }
    return a[index]; // CHECK
}
