// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[4]={0};
  a[-1]=1; return 0; // CHECK
}
