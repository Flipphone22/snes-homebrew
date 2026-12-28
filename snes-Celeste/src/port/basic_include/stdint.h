// For compilers that come without the standard headers: the Genesis and the Neo Geo's Z80.
#ifndef BASIC_STDINT_H
#define BASIC_STDINT_H

#if defined(__SDCC) || defined(__NGP__)
typedef signed char int8_t;
typedef unsigned char uint8_t;
typedef int int16_t;
typedef unsigned int uint16_t;
typedef long int32_t;
typedef unsigned long uint32_t;
typedef unsigned int uintptr_t;
#else
typedef __INT8_TYPE__ int8_t;
typedef __UINT8_TYPE__ uint8_t;
typedef __INT16_TYPE__ int16_t;
typedef __UINT16_TYPE__ uint16_t;
typedef __INT32_TYPE__ int32_t;
typedef __UINT32_TYPE__ uint32_t;
typedef __UINTPTR_TYPE__ uintptr_t;
#endif

// Tells SGDK not to define its own.
#define __int8_t_defined
#define __int16_t_defined
#define __int32_t_defined

#endif // BASIC_STDINT_H
