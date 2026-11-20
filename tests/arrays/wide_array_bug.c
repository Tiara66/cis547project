// Hand-written labeled microbenchmark; object-boundary semantics.
int example(int flag) {
  long long a[4]={0};
  return (int)a[4]; // CHECK
}
