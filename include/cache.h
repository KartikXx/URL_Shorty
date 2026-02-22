#ifndef CACHE_H
#define CACHE_H

#include <pthread.h>

#define CACHE_CAPACITY 128
#define CACHE_CODE_LEN 16
#define CACHE_URL_LEN 2048

typedef struct {
    int valid;
    char code[CACHE_CODE_LEN];
    char url[CACHE_URL_LEN];
    unsigned long stamp;
} CacheEntry;

typedef struct {
    CacheEntry entries[CACHE_CAPACITY];
    unsigned long clock;
    pthread_mutex_t mutex;
} Cache;

int cache_init(Cache* cache);
void cache_destroy(Cache* cache);
char* cache_get(Cache* cache, const char* code);
void cache_put(Cache* cache, const char* code, const char* url);

#endif