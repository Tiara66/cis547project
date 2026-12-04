/* Juliet 1.3 pilot: select original good functions without editing their bodies. */
#define OMITBAD
#include "upstream/CWE121_Stack_Based_Buffer_Overflow__CWE129_large_01.c"

/* Minimal implementations of the original output helpers. */
void printIntLine(int value) { printf("%d\n", value); }
void printLine(const char *value) { puts(value); }

int example(int unused) {
    CWE121_Stack_Based_Buffer_Overflow__CWE129_large_01_good();
    return 0;
}
