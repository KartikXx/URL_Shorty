#ifndef DB_H
#define DB_H

#include <sqlite3.h>
#include <pthread.h>

typedef struct {
    sqlite3* conn;
    pthread_mutex_t mutex;
} Db;

int db_init(Db* db, const char* db_path);
void db_close(Db* db);
int db_insert_url(Db* db, const char* code, const char* url);
char* db_get_url(Db* db, const char* code);
int db_code_exists(Db* db, const char* code);

#endif