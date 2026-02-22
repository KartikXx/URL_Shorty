#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "shortener.h"

static const char* alphabet = "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";

static void generate_code(char* code) {
    for (int i = 0; i < SHORT_CODE_LEN - 1; i++) {
        code[i] = alphabet[rand() % 62];
    }
    code[SHORT_CODE_LEN - 1] = '\0';
}

void shortener_seed(void) {
    srand((unsigned int)time(NULL));
}

char* shortener_create(Shortener* shortener, const char* url) {
    char code[SHORT_CODE_LEN];

    for (int tries = 0; tries < 16; tries++) {
        generate_code(code);
        int exists = db_code_exists(shortener->db, code);
        if (exists == 0) {
            if (db_insert_url(shortener->db, code, url) == 0) {
                cache_put(shortener->cache, code, url);
                return strdup(code);
            }
            return NULL;
        }
        if (exists < 0) {
            return NULL;
        }
    }

    return NULL;
}

char* shortener_expand(Shortener* shortener, const char* code) {
    char* cached = cache_get(shortener->cache, code);
    if (cached) {
        return cached;
    }

    char* url = db_get_url(shortener->db, code);
    if (url) {
        cache_put(shortener->cache, code, url);
    }
    return url;
}