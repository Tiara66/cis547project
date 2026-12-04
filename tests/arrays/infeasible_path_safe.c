// Structurally reachable, but contradictory conditions make the access infeasible.
int example(int input) {
    int a[4] = {0};
    if (input >= 0) {
        if (input < 0) {
            return a[4]; // CHECK
        }
    }
    return 0;
}
