/* Original Juliet case body is included unchanged. */
#define OMITBAD
#include "upstream/CWE127_Buffer_Underread__CWE839_negative_01.c"

void printIntLine(int value) { printf("%d\n", value); }
void printLine(const char *value) { puts(value); }

int example(int unused) {
    CWE127_Buffer_Underread__CWE839_negative_01_good();
    return 0;
}
