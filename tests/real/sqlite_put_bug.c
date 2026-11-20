#include "sqlite_bytes.h"
// A 3-byte buffer violates the four-byte precondition.
int example(int unused) {
    unsigned char buffer[3] = {1,2,3};
    sqlite3Put4byte(buffer, 0x01020304u);
    return 0;
}
