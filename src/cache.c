#include <stdlib.h>
#include <string.h>

#include "cache.h"

int cache_init(Cache* cache) {
    memset(cache, 0, sizeof(*cache));
    return pthread_mutex_init(&cache->mutex, NULL);
}

void cache_destroy(Cache* cache) {
    pthread_mutex_destroy(&cache->mutex);
}

char* cache_get(Cache* cache, const char* code) {
    char* result = NULL;

    pthread_mutex_lock(&cache->mutex);
    for (int i = 0; i < CACHE_CAPACITY; i++) {
        if (cache->entries[i].valid && strcmp(cache->entries[i].code, code) == 0) {
            cache->clock++;
            cache->entries[i].stamp = cache->clock;
            result = strdup(cache->entries[i].url);
            break;
        }
    }
    pthread_mutex_unlock(&cache->mutex);

    return result;
}

void cache_put(Cache* cache, const char* code, const char* url) {
    int free_index = -1;
    int lru_index = 0;
    unsigned long lru_stamp = (unsigned long)-1;

    pthread_mutex_lock(&cache->mutex);
    cache->clock++;

    for (int i = 0; i < CACHE_CAPACITY; i++) {
        if (cache->entries[i].valid && strcmp(cache->entries[i].code, code) == 0) {
            strncpy(cache->entries[i].url, url, CACHE_URL_LEN - 1);
            cache->entries[i].url[CACHE_URL_LEN - 1] = '\0';
            cache->entries[i].stamp = cache->clock;
            pthread_mutex_unlock(&cache->mutex);
            return;
        }
        if (!cache->entries[i].valid && free_index == -1) {
            free_index = i;
        }
        if (cache->entries[i].valid && cache->entries[i].stamp < lru_stamp) {
            lru_stamp = cache->entries[i].stamp;
            lru_index = i;
        }
    }

    int idx = free_index != -1 ? free_index : lru_index;
    cache->entries[idx].valid = 1;
    strncpy(cache->entries[idx].code, code, CACHE_CODE_LEN - 1);
    cache->entries[idx].code[CACHE_CODE_LEN - 1] = '\0';
    strncpy(cache->entries[idx].url, url, CACHE_URL_LEN - 1);
    cache->entries[idx].url[CACHE_URL_LEN - 1] = '\0';
    cache->entries[idx].stamp = cache->clock;

    pthread_mutex_unlock(&cache->mutex);
}