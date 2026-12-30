#ifndef CS_STDLIB_H
#define CS_STDLIB_H
#include <stddef.h>
void *malloc(size_t);
void free(void *);
int (abs)(int);
long labs(long);
#include <stdint.h>
uint16_t rand(void);
void srand(unsigned);
int atoi(const char *);
#endif
