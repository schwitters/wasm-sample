#ifndef MOCK_STDLIB_H
#define MOCK_STDLIB_H

#include <stddef.h>

void *realloc(void *ptr, size_t size);
void abort(void);

#endif // MOCK_STDLIB_H
