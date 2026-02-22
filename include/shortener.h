#ifndef SHORTENER_H
#define SHORTENER_H

#include "db.h"
#include "cache.h"

#define SHORT_CODE_LEN 7

typedef struct {
    Db* db;
    Cache* cache;
} Shortener;

void shortener_seed(void);
char* shortener_create(Shortener* shortener, const char* url);
char* shortener_expand(Shortener* shortener, const char* code);

#endif