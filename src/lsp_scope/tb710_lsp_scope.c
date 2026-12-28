/*
 * TB710FU Minimal Native LSPosed Auto-Enable & Scope Sync Tool (v1.1.0)
 * Links directly against Android's /system/lib64/libsqlite.so + libc.so (~12 KB PIE).
 * Supports both LSPosed 2.x (modules + modules_state + scope) and legacy 1.x (mid) schemas.
 *
 * Usage:
 *   tb710_lsp_scope <db_path> <module_pkg> <apk_path> <scope_pkg1> [scope_pkg2 ...]
 *   tb710_lsp_scope --dump <db_path> <module_pkg>
 */

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

typedef struct sqlite3 sqlite3;
typedef struct sqlite3_stmt sqlite3_stmt;

#define SQLITE_OK             0
#define SQLITE_ROW            100
#define SQLITE_OPEN_READONLY  0x00000001
#define SQLITE_OPEN_READWRITE 0x00000002

/* libc exports */
extern int printf(const char *fmt, ...);
extern int snprintf(char *buf, size_t size, const char *fmt, ...);
extern int strcmp(const char *a, const char *b);
extern size_t strlen(const char *s);
extern void __libc_init(void *raw_args, void (*onexit)(void),
                        int (*slingshot)(int, char **, char **),
                        void *structors);

/* libsqlite.so exports */
extern int sqlite3_open_v2(const char *filename, sqlite3 **ppDb, int flags, const char *zVfs);
extern int sqlite3_busy_timeout(sqlite3 *db, int ms);
extern int sqlite3_exec(sqlite3 *db, const char *sql,
                        int (*callback)(void *, int, char **, char **),
                        void *arg, char **errmsg);
extern int sqlite3_prepare_v2(sqlite3 *db, const char *zSql, int nByte,
                              sqlite3_stmt **ppStmt, const char **pzTail);
extern int sqlite3_step(sqlite3_stmt *stmt);
extern const unsigned char *sqlite3_column_text(sqlite3_stmt *stmt, int iCol);
extern int sqlite3_finalize(sqlite3_stmt *stmt);
extern int sqlite3_close(sqlite3 *db);
extern const char *sqlite3_errmsg(sqlite3 *db);
extern void sqlite3_free(void *ptr);

static bool is_valid_pkg(const char *s) {
    if (!s || !s[0]) return false;
    bool has_dot = false;
    for (size_t i = 0; s[i]; i++) {
        char c = s[i];
        if (c == '.') {
            has_dot = true;
        } else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
                     (c >= '0' && c <= '9') || c == '_')) {
            return false;
        }
    }
    return has_dot || strcmp(s, "system") == 0;
}

static bool is_safe_path(const char *s) {
    if (!s || s[0] != '/') return false;
    for (size_t i = 0; s[i]; i++) {
        char c = s[i];
        if (c == '\'' || c == '\"' || c == ';' || c == '\n' || c == '\r') return false;
    }
    return true;
}

static bool has_table(sqlite3 *db, const char *tbl) {
    char q[256];
    snprintf(q, sizeof(q),
             "SELECT name FROM sqlite_master WHERE type='table' AND name='%s';", tbl);
    sqlite3_stmt *st = NULL;
    if (sqlite3_prepare_v2(db, q, -1, &st, NULL) != SQLITE_OK) return false;
    bool found = (sqlite3_step(st) == SQLITE_ROW);
    sqlite3_finalize(st);
    return found;
}

static int run_sql(sqlite3 *db, const char *sql) {
    char *err = NULL;
    int rc = sqlite3_exec(db, sql, NULL, NULL, &err);
    if (rc != SQLITE_OK) {
        printf("SQL_ERR(%d): %s | %s\n", rc, err ? err : "unknown", sql);
        if (err) sqlite3_free(err);
    }
    return rc;
}

static int dump_module(const char *db_path, const char *mod_pkg) {
    if (!is_valid_pkg(mod_pkg)) {
        printf("INVALID_PKG\n");
        return 2;
    }
    sqlite3 *db = NULL;
    if (sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READONLY, NULL) != SQLITE_OK) {
        printf("OPEN_FAIL: %s\n", db ? sqlite3_errmsg(db) : "oom");
        if (db) sqlite3_close(db);
        return 1;
    }
    sqlite3_busy_timeout(db, 2000);
    bool v2 = has_table(db, "modules_state");
    char q[512];
    sqlite3_stmt *st = NULL;

    if (v2) {
        snprintf(q, sizeof(q),
                 "SELECT enabled FROM modules_state WHERE module_pkg_name='%s' AND user_id=0;",
                 mod_pkg);
    } else {
        snprintf(q, sizeof(q),
                 "SELECT enabled FROM modules WHERE module_pkg_name='%s';", mod_pkg);
    }
    int enabled = -1;
    if (sqlite3_prepare_v2(db, q, -1, &st, NULL) == SQLITE_OK) {
        if (sqlite3_step(st) == SQLITE_ROW) {
            const unsigned char *txt = sqlite3_column_text(st, 0);
            if (txt && txt[0] == '1') enabled = 1;
            else if (txt && txt[0] == '0') enabled = 0;
        }
        sqlite3_finalize(st);
    }
    printf("SCHEMA=%s ENABLED=%d\n", v2 ? "v2" : "v1", enabled);

    if (v2) {
        snprintf(q, sizeof(q),
                 "SELECT app_pkg_name FROM scope WHERE module_pkg_name='%s' AND user_id=0 ORDER BY app_pkg_name;",
                 mod_pkg);
    } else {
        snprintf(q, sizeof(q),
                 "SELECT s.app_pkg_name FROM scope s JOIN modules m ON s.mid=m.mid WHERE m.module_pkg_name='%s' AND s.user_id=0 ORDER BY s.app_pkg_name;",
                 mod_pkg);
    }
    if (sqlite3_prepare_v2(db, q, -1, &st, NULL) == SQLITE_OK) {
        while (sqlite3_step(st) == SQLITE_ROW) {
            const unsigned char *p = sqlite3_column_text(st, 0);
            if (p) printf("SCOPE=%s\n", (const char *)p);
        }
        sqlite3_finalize(st);
    }
    sqlite3_close(db);
    return 0;
}

int main(int argc, char **argv) {
    if (argc == 4 && strcmp(argv[1], "--dump") == 0) {
        return dump_module(argv[2], argv[3]);
    }
    if (argc < 5) {
        printf("Usage: tb710_lsp_scope <db> <mod_pkg> <apk_path> <scope1> [scope2 ...]\n");
        return 2;
    }

    const char *db_path = argv[1];
    const char *mod_pkg = argv[2];
    const char *apk_path = argv[3];

    if (!is_valid_pkg(mod_pkg) || !is_safe_path(apk_path)) {
        printf("INVALID_ARGS\n");
        return 2;
    }

    sqlite3 *db = NULL;
    int rc = sqlite3_open_v2(db_path, &db, SQLITE_OPEN_READWRITE, NULL);
    if (rc != SQLITE_OK || !db) {
        printf("OPEN_FAIL(%d): %s\n", rc, db ? sqlite3_errmsg(db) : "oom");
        if (db) sqlite3_close(db);
        return 1;
    }
    sqlite3_busy_timeout(db, 3000);

    bool v2 = has_table(db, "modules_state");
    char sql[1024];

    if (run_sql(db, "PRAGMA foreign_keys=ON;") != SQLITE_OK ||
        run_sql(db, "BEGIN IMMEDIATE;") != SQLITE_OK) {
        sqlite3_close(db);
        return 1;
    }

    int ok = 1;
    if (v2) {
        snprintf(sql, sizeof(sql),
                 "INSERT INTO modules (module_pkg_name, apk_path) VALUES ('%s', '%s') "
                 "ON CONFLICT(module_pkg_name) DO UPDATE SET apk_path=excluded.apk_path;",
                 mod_pkg, apk_path);
        if (run_sql(db, sql) != SQLITE_OK) ok = 0;

        if (ok) {
            snprintf(sql, sizeof(sql),
                     "INSERT INTO modules_state (module_pkg_name, user_id, enabled, scope_request_blocked) "
                     "VALUES ('%s', 0, 1, 0) "
                     "ON CONFLICT(module_pkg_name, user_id) DO UPDATE SET enabled=1;",
                     mod_pkg);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
        }
        if (ok) {
            snprintf(sql, sizeof(sql),
                     "DELETE FROM scope WHERE module_pkg_name='%s' AND user_id=0;",
                     mod_pkg);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
        }
        int added = 0;
        for (int i = 4; ok && i < argc; i++) {
            if (!is_valid_pkg(argv[i])) continue;
            snprintf(sql, sizeof(sql),
                     "INSERT OR IGNORE INTO scope (module_pkg_name, app_pkg_name, user_id) "
                     "VALUES ('%s', '%s', 0);",
                     mod_pkg, argv[i]);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
            else added++;
        }
        if (ok && run_sql(db, "COMMIT;") == SQLITE_OK) {
            printf("OK schema=v2 enabled=1 scopes=%d\n", added);
        } else {
            run_sql(db, "ROLLBACK;");
            sqlite3_close(db);
            return 1;
        }
    } else {
        snprintf(sql, sizeof(sql),
                 "INSERT OR IGNORE INTO modules (module_pkg_name, apk_path, enabled, auto_include) "
                 "VALUES ('%s', '%s', 1, 0);",
                 mod_pkg, apk_path);
        if (run_sql(db, sql) != SQLITE_OK) ok = 0;
        if (ok) {
            snprintf(sql, sizeof(sql),
                     "UPDATE modules SET enabled=1, apk_path='%s' WHERE module_pkg_name='%s';",
                     apk_path, mod_pkg);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
        }
        if (ok) {
            snprintf(sql, sizeof(sql),
                     "DELETE FROM scope WHERE mid=(SELECT mid FROM modules WHERE module_pkg_name='%s') AND user_id=0;",
                     mod_pkg);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
        }
        int added = 0;
        for (int i = 4; ok && i < argc; i++) {
            if (!is_valid_pkg(argv[i])) continue;
            snprintf(sql, sizeof(sql),
                     "INSERT OR IGNORE INTO scope (mid, app_pkg_name, user_id) "
                     "SELECT mid, '%s', 0 FROM modules WHERE module_pkg_name='%s';",
                     argv[i], mod_pkg);
            if (run_sql(db, sql) != SQLITE_OK) ok = 0;
            else added++;
        }
        if (ok && run_sql(db, "COMMIT;") == SQLITE_OK) {
            printf("OK schema=v1 enabled=1 scopes=%d\n", added);
        } else {
            run_sql(db, "ROLLBACK;");
            sqlite3_close(db);
            return 1;
        }
    }

    sqlite3_close(db);
    return 0;
}

/* Minimal AArch64 Bionic PIE entry point (zero NDK crtbegin_dynamic.o required) */
static void *g_structors[4] __attribute__((used)) = {0, 0, 0, 0};

__attribute__((visibility("default"), naked))
void _start(void) {
    __asm__ volatile(
        "mov x0, sp\n"
        "mov x1, #0\n"
        "adrp x2, main\n"
        "add x2, x2, :lo12:main\n"
        "adrp x3, g_structors\n"
        "add x3, x3, :lo12:g_structors\n"
        "b __libc_init\n"
    );
}
