#ifndef ISORT_H
#define ISORT_H
#include <stddef.h>
typedef int (*Comparator)(const void *, const void *);

void sort(void *arr, size_t n, size_t size, Comparator cmp);

#endif
