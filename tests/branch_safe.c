// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[4]={0};
  if (flag) return a[3]; return 0; // CHECK
}
