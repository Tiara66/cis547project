#include "sqlite_bytes.h"
// Four-byte get at byte offset 2 in a 5-byte object.
int example(int unused) {
    unsigned char buffer[5] = {0};
    return (int)sqlite3Get4byte(buffer + 2);
}
