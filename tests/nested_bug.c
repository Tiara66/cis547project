// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[2][3]={{0}};
  return a[2][0]; // CHECK
}
