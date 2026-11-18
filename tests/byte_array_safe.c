// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  char a[4]={0};
  return a[3]; // CHECK
}
