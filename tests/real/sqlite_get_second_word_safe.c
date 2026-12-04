#include "sqlite_bytes.h"
// Four-byte get at byte offset 4 in a 8-byte object.
int example(int unused) {
    unsigned char buffer[8] = {0};
    return (int)sqlite3Get4byte(buffer + 4);
}
