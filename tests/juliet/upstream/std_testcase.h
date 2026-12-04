/* Local compatibility header, not the original Juliet support header.
 * Only headers and output-helper declarations needed by these cases are supplied.
 * Upstream case bodies remain byte-for-byte unchanged.
 */
#ifndef JULIET_PILOT_STD_TESTCASE_H
#define JULIET_PILOT_STD_TESTCASE_H
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
void printIntLine(int value);
void printLine(const char *value);
#endif
