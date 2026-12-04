/* Juliet 1.3 pilot: select original bad functions without editing their bodies. */
#define OMITGOOD
#include "upstream/CWE121_Stack_Based_Buffer_Overflow__CWE129_large_01.c"

/* Minimal implementations of the original output helpers. */
void printIntLine(int value) { printf("%d\n", value); }
void printLine(const char *value) { puts(value); }

int example(int unused) {
    CWE121_Stack_Based_Buffer_Overflow__CWE129_large_01_bad();
    return 0;
}
