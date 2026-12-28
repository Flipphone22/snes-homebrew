// For compilers that come without the standard headers: the Genesis and the Neo Geo's Z80.
#ifndef BASIC_STDBOOL_H
#define BASIC_STDBOOL_H

#ifdef __NGP__
typedef unsigned char bool; // python/plainC.py looks for this name
#else
#define bool _Bool
#endif
#define true 1
#define false 0

#endif // BASIC_STDBOOL_H
