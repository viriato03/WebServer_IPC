#ifndef CACHE_H
#define CACHE_H

#include <stddef.h>

void cache_init(size_t max_size_mb);
char *cache_get(const char *filename, size_t *out_size);
void cache_put(const char *filename, const char *data, size_t size);
void cache_destroy();

#endif