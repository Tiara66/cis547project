#include "sqlite_bytes.h"
// Four-byte put at byte offset 2 in a 5-byte object.
int example(int unused) {
    unsigned char buffer[5] = {0};
    sqlite3Put4byte(buffer + 2, 0x01020304u);
    return 0;
}
