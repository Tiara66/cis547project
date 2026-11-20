// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  int a[4]={0}; int *p=a+2;
  return p[1]; // CHECK
}
