#pragma once
#include "../third_party/sqlite/sqlite3.h"
#include "model.h"
#include <string>
#include <vector>
struct Record {
    sqlite3_int64 id;
    std::string start, end, source, direction, note, kind;
    int incoming, outgoing;
    Record() : id(0), incoming(0), outgoing(0) {}
};
class Log {
    sqlite3 *db;
    Log(const Log &);
    Log &operator=(const Log &);
    bool bindText(sqlite3_stmt *s, int pos, const std::string &value) {
        return sqlite3_bind_text(s, pos, value.c_str(), -1, SQLITE_TRANSIENT) == SQLITE_OK;
    }

  public:
    Log() : db(NULL) {}
    ~Log() { sqlite3_close(db); }
    bool open(const char *path) {
        if (sqlite3_open(path, &db) != SQLITE_OK)
            return false;
        sqlite3_busy_timeout(db, 1500);
        if (sqlite3_exec(db,
                         "CREATE TABLE IF NOT EXISTS runs(id INTEGER PRIMARY KEY AUTOINCREMENT,"
                         "start_utc TEXT,end_utc TEXT,source TEXT,direction TEXT,incoming "
                         "INTEGER,outgoing INTEGER,note TEXT,kind TEXT NOT NULL);"
                         "PRAGMA foreign_keys=ON;"
                         "CREATE TABLE IF NOT EXISTS classes(id INTEGER PRIMARY KEY,name TEXT NOT NULL "
                         "UNIQUE COLLATE NOCASE,note TEXT NOT NULL);"
                         "CREATE TABLE IF NOT EXISTS samples(class_id INTEGER REFERENCES classes(id) ON "
                         "DELETE CASCADE,w INTEGER,h INTEGER,pixels BLOB NOT NULL)",
                         0, 0, 0) != SQLITE_OK)
            return false;
        // Old samples contain just the 6x6 color template. Preserve them.
        return sqlite3_table_column_metadata(db, NULL, "samples", "yolo11_p3", NULL, NULL, NULL, NULL,
                                             NULL) == SQLITE_OK ||
               exec("ALTER TABLE samples ADD COLUMN yolo11_p3 BLOB");
    }
    bool write(const Record &r, bool remove = false) {
        sqlite3_stmt *s = 0;
        const char *sql = remove ? "DELETE FROM runs WHERE id=?1"
                          : r.id ? "UPDATE runs SET incoming=?2,outgoing=?3,note=?4 WHERE id=?1"
                                 : "INSERT INTO runs VALUES(NULL,?5,?6,?7,?8,?2,?3,?4,?9)";
        if (sqlite3_prepare_v2(db, sql, -1, &s, NULL) != SQLITE_OK)
            return false;
        bool ok = (!r.id || sqlite3_bind_int64(s, 1, r.id) == SQLITE_OK) &&
                  (remove || (sqlite3_bind_int(s, 2, r.incoming) == SQLITE_OK &&
                              sqlite3_bind_int(s, 3, r.outgoing) == SQLITE_OK && bindText(s, 4, r.note))) &&
                  (remove || r.id ||
                   (bindText(s, 5, r.start) && bindText(s, 6, r.end) && bindText(s, 7, r.source) &&
                    bindText(s, 8, r.direction) && bindText(s, 9, r.kind))) &&
                  sqlite3_step(s) == SQLITE_DONE && sqlite3_changes(db) == 1;
        sqlite3_finalize(s);
        return ok;
    }
    bool read(std::vector<Record> &rows) {
        rows.clear();
        sqlite3_stmt *s = 0;
        if (sqlite3_prepare_v2(db, "SELECT * FROM runs ORDER BY id DESC", -1, &s, NULL) != SQLITE_OK)
            return false;
        int rc;
        while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
            Record r;
            r.id = sqlite3_column_int64(s, 0);
            r.start = (const char *)sqlite3_column_text(s, 1);
            r.end = (const char *)sqlite3_column_text(s, 2);
            r.source = (const char *)sqlite3_column_text(s, 3);
            r.direction = (const char *)sqlite3_column_text(s, 4);
            r.incoming = sqlite3_column_int(s, 5);
            r.outgoing = sqlite3_column_int(s, 6);
            r.note = (const char *)sqlite3_column_text(s, 7);
            r.kind = (const char *)sqlite3_column_text(s, 8);
            rows.push_back(r);
        }
        sqlite3_finalize(s);
        return rc == SQLITE_DONE;
    }
    bool exec(const char *sql) { return sqlite3_exec(db, sql, NULL, NULL, NULL) == SQLITE_OK; }
    bool complete(bool ok) {
        if (ok && exec("COMMIT"))
            return true;
        exec("ROLLBACK");
        return false;
    }
    bool saveSession(const Record &base, const std::vector<Category> &list, const Session &session) {
        if (list.empty() || list.size() != session.counters.size() || !exec("BEGIN IMMEDIATE"))
            return false;
        for (size_t i = 0; i < list.size(); i++) {
            Record r = base;
            r.id = 0;
            r.kind = list[i].name;
            r.incoming = session.counters[i].in;
            r.outgoing = session.counters[i].out;
            if (!write(r))
                return complete(false);
        }
        return complete(true);
    }
    bool saveCategory(const Category &item, const Sample *extra) {
        if (item.name.empty() || (!item.id && !extra) || (extra && !extra->valid()) ||
            !exec("BEGIN IMMEDIATE"))
            return false;
        sqlite3_stmt *s = NULL;
        const char *sql = item.id ? "UPDATE classes SET name=?1,note=?2 WHERE id=?3"
                                  : "INSERT INTO classes(name,note) VALUES(?1,?2)";
        bool ok = sqlite3_prepare_v2(db, sql, -1, &s, NULL) == SQLITE_OK && bindText(s, 1, item.name) &&
                  bindText(s, 2, item.note) && (!item.id || sqlite3_bind_int(s, 3, item.id) == SQLITE_OK) &&
                  sqlite3_step(s) == SQLITE_DONE && sqlite3_changes(db) == 1;
        sqlite3_finalize(s);
        if (ok && extra) {
            int id = item.id ? item.id : (int)sqlite3_last_insert_rowid(db);
            s = NULL;
            ok =
                sqlite3_prepare_v2(db, "INSERT INTO samples(class_id,w,h,pixels,yolo11_p3) VALUES(?,?,?,?,?)",
                                   -1, &s, NULL) == SQLITE_OK &&
                sqlite3_bind_int(s, 1, id) == SQLITE_OK && sqlite3_bind_int(s, 2, extra->w) == SQLITE_OK &&
                sqlite3_bind_int(s, 3, extra->h) == SQLITE_OK &&
                sqlite3_bind_blob(s, 4, extra->pixels, Sample::Length, SQLITE_TRANSIENT) == SQLITE_OK &&
                (extra->embedding.empty() ||
                 (extra->embedding.size() == Sample::Embedding &&
                  sqlite3_bind_blob(s, 5, &extra->embedding[0], Sample::Embedding * sizeof(float),
                                    SQLITE_TRANSIENT) == SQLITE_OK)) &&
                sqlite3_step(s) == SQLITE_DONE;
            sqlite3_finalize(s);
        }
        return complete(ok);
    }
    bool eraseCategory(int id) {
        sqlite3_stmt *s = NULL;
        bool ok = sqlite3_prepare_v2(db, "DELETE FROM classes WHERE id=?", -1, &s, NULL) == SQLITE_OK &&
                  sqlite3_bind_int(s, 1, id) == SQLITE_OK && sqlite3_step(s) == SQLITE_DONE &&
                  sqlite3_changes(db) == 1;
        sqlite3_finalize(s);
        return ok;
    }
    bool load(std::vector<Category> &list) {
        std::vector<Category> temp;
        sqlite3_stmt *s = NULL;
        if (sqlite3_prepare_v2(
                db,
                "SELECT id,name,note,w,h,pixels,yolo11_p3 FROM classes JOIN samples ON id=class_id "
                "ORDER BY id,samples.rowid",
                -1, &s, NULL) != SQLITE_OK)
            return false;
        int rc;
        while ((rc = sqlite3_step(s)) == SQLITE_ROW) {
            int id = sqlite3_column_int(s, 0);
            if (temp.empty() || temp.back().id != id) {
                Category c;
                c.id = id;
                c.name = (const char *)sqlite3_column_text(s, 1);
                c.note = (const char *)sqlite3_column_text(s, 2);
                temp.push_back(c);
            }
            Sample a;
            a.w = sqlite3_column_int(s, 3);
            a.h = sqlite3_column_int(s, 4);
            if (!a.valid() || sqlite3_column_bytes(s, 5) != Sample::Length)
                break;
            memcpy(a.pixels, sqlite3_column_blob(s, 5), Sample::Length);
            if (sqlite3_column_type(s, 6) != SQLITE_NULL) {
                if (sqlite3_column_bytes(s, 6) != Sample::Embedding * sizeof(float))
                    break;
                a.embedding.resize(Sample::Embedding);
                memcpy(&a.embedding[0], sqlite3_column_blob(s, 6), Sample::Embedding * sizeof(float));
            }
            temp.back().samples.push_back(a);
        }
        sqlite3_finalize(s);
        if (rc != SQLITE_DONE)
            return false;
        list.swap(temp);
        return true;
    }
};
