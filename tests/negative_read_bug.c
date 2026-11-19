// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[4]={0};
  return a[-1]; // CHECK
}
