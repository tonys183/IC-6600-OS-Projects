#ifndef HS_H
#define HS_H
#include <stddef.h>
typedef int (*Comparator)(const void *, const void *);

void heap_sort(void *arr, size_t n, size_t size, Comparator cmp);

#endif
