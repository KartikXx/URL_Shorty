#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "db.h"

int db_init(Db* db, const char* db_path) {
    int rc = sqlite3_open(db_path, &db->conn);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "Can't open database: %s\n", sqlite3_errmsg(db->conn));
        return 1;
    }

    if (pthread_mutex_init(&db->mutex, NULL) != 0) {
        fprintf(stderr, "Failed to initialize DB mutex\n");
        sqlite3_close(db->conn);
        db->conn = NULL;
        return 1;
    }

    const char* sql =
        "CREATE TABLE IF NOT EXISTS urls ("
        "code TEXT PRIMARY KEY,"
        "url TEXT NOT NULL,"
        "created INTEGER NOT NULL"
        ");";

    char* err = NULL;
    rc = sqlite3_exec(db->conn, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "SQL error: %s\n", err);
        sqlite3_free(err);
        pthread_mutex_destroy(&db->mutex);
        sqlite3_close(db->conn);
        db->conn = NULL;
        return 1;
    }

    return 0;
}

void db_close(Db* db) {
    if (!db) {
        return;
    }
    pthread_mutex_destroy(&db->mutex);
    if (db->conn) {
        sqlite3_close(db->conn);
        db->conn = NULL;
    }
}

int db_code_exists(Db* db, const char* code) {
    sqlite3_stmt* stmt = NULL;
    const char* query = "SELECT 1 FROM urls WHERE code = ? LIMIT 1;";

    pthread_mutex_lock(&db->mutex);
    int prepare_ok = sqlite3_prepare_v2(db->conn, query, -1, &stmt, NULL);
    if (prepare_ok != SQLITE_OK) {
        pthread_mutex_unlock(&db->mutex);
        return -1;
    }

    sqlite3_bind_text(stmt, 1, code, -1, SQLITE_STATIC);
    int step_rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&db->mutex);

    return step_rc == SQLITE_ROW ? 1 : 0;
}

int db_insert_url(Db* db, const char* code, const char* url) {
    sqlite3_stmt* stmt = NULL;
    const char* sql = "INSERT INTO urls (code, url, created) VALUES (?, ?, ?);";

    pthread_mutex_lock(&db->mutex);
    int rc = sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL);
    if (rc != SQLITE_OK) {
        pthread_mutex_unlock(&db->mutex);
        return 1;
    }

    sqlite3_bind_text(stmt, 1, code, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, url, -1, SQLITE_STATIC);
    sqlite3_bind_int64(stmt, 3, (sqlite3_int64)time(NULL));

    rc = sqlite3_step(stmt);
    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&db->mutex);

    return rc == SQLITE_DONE ? 0 : 1;
}

char* db_get_url(Db* db, const char* code) {
    sqlite3_stmt* stmt = NULL;
    const char* sql = "SELECT url FROM urls WHERE code = ?;";
    char* url = NULL;

    pthread_mutex_lock(&db->mutex);
    if (sqlite3_prepare_v2(db->conn, sql, -1, &stmt, NULL) != SQLITE_OK) {
        pthread_mutex_unlock(&db->mutex);
        return NULL;
    }

    sqlite3_bind_text(stmt, 1, code, -1, SQLITE_STATIC);
    if (sqlite3_step(stmt) == SQLITE_ROW) {
        const char* result = (const char*)sqlite3_column_text(stmt, 0);
        if (result) {
            url = strdup(result);
        }
    }

    sqlite3_finalize(stmt);
    pthread_mutex_unlock(&db->mutex);
    return url;
}