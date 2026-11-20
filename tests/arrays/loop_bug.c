// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[4]={0};
  for (int i=0;i<2;i++) a[4]=i; return 0; // CHECK
}
