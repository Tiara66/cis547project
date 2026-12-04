/* Original Juliet case body is included unchanged. */
#define OMITGOOD
#include "upstream/CWE126_Buffer_Overread__char_declare_loop_01.c"

void printIntLine(int value) { printf("%d\n", value); }
void printLine(const char *value) { puts(value); }

int example(int unused) {
    CWE126_Buffer_Overread__char_declare_loop_01_bad();
    return 0;
}
