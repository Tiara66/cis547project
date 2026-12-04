// Unlike the safe counterpart, input == 0 reaches the bad access.
int example(int input) {
    int a[4] = {0};
    if (input >= 0) {
        if (input <= 0) {
            return a[4]; // CHECK
        }
    }
    return 0;
}
