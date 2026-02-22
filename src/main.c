#include <stdio.h>

#include "cache.h"
#include "db.h"
#include "server.h"
#include "shortener.h"

int main(void) {
    Db db = {0};
    Cache cache;
    Shortener shortener;

    shortener_seed();

    if (db_init(&db, "urls.db") != 0) {
        return 1;
    }

    if (cache_init(&cache) != 0) {
        db_close(&db);
        fprintf(stderr, "Failed to initialize cache\n");
        return 1;
    }

    shortener.db = &db;
    shortener.cache = &cache;

    int rc = server_run("0.0.0.0", 8080, &shortener);

    cache_destroy(&cache);
    db_close(&db);
    return rc;
}