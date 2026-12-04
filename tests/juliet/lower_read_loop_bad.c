/* Juliet 1.3 pilot: select original bad functions without editing their bodies. */
#define OMITGOOD
#include "upstream/CWE127_Buffer_Underread__char_declare_loop_01.c"

/* Minimal implementations of the original output helpers. */
void printIntLine(int value) { printf("%d\n", value); }
void printLine(const char *value) { puts(value); }

int example(int unused) {
    CWE127_Buffer_Underread__char_declare_loop_01_bad();
    return 0;
}
