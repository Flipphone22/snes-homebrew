// Before every source file
#pragma once
// Writes here go nowhere on the console; the test runner takes them. 0: a byte of the log, 1: of a
// record, 2: the end of one, 3: a picture is ready
#define DEBUG_PORT(n) (*(volatile unsigned char*)(0x0022F0 + (n)))
