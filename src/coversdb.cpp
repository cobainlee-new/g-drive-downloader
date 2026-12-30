/*
 * coversdb.cpp - see coversdb.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#include "coversdb.h"
#include "drivelists.h"
#include "drivetree.hpp"
#include "sqlite/sqlite3ab.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstring>
#include <map>
#include <set>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace std;

namespace {
const struct {
    const char *file, *region;
} Bases[] = {{"coversU.db", "USA"}, {"coversP.db", "Europe"}, {"coversJ.db", "Japan"}}; // the order AutoBleem asks them in
const int BaseCount = 3;

struct Cover {
    string title;
    vector<string> serials;
    int base = 0;
    sqlite3_int64 id = 0;
};
vector<Cover> covers;
map<string, set<int>> byName; // their names' keys, made when a name is looked for the first time
string folder;
int files;

string pathOf(int base) {
    return folder + "/" + Bases[base].file;
}
// a database for reading; nullptr when it is not there or no database
sqlite3 *openBase(int base) {
    struct stat64 s;
    sqlite3 *db = nullptr;
    if (stat64(pathOf(base).c_str(), &s) != 0)
        return nullptr;
    if (sqlite3_open_v2(pathOf(base).c_str(), &db, SQLITE_OPEN_READONLY, nullptr) != SQLITE_OK) {
        fprintf(stderr, "%s: %s\n", pathOf(base).c_str(), db ? sqlite3_errmsg(db) : "no memory");
        sqlite3_close(db);
        return nullptr;
    }
    return db;
}
string text(sqlite3_stmt *s, int column) {
    const unsigned char *t = sqlite3_column_text(s, column);
    return t ? reinterpret_cast<const char *>(t) : "";
}
string letters(const char *s) { // "SLUS_005.94" and "SLUS-00594" are one serial
    string out;
    for (; *s; s++)
        if (isalnum(static_cast<unsigned char>(*s)) != 0)
            out += static_cast<char>(tolower(static_cast<unsigned char>(*s)));
    return out;
}
// 1 read, 0 not a covers database, -1 stopped
int readBase(sqlite3 *db, int base, int (*step)(int)) {
    map<sqlite3_int64, vector<string>> serials;
    sqlite3_stmt *s = nullptr;
    int rc = sqlite3_prepare_v2(db, "SELECT GAME, SERIAL FROM SERIALS", -1, &s, nullptr);
    while (rc == SQLITE_OK && (rc = sqlite3_step(s)) == SQLITE_ROW) {
        serials[sqlite3_column_int64(s, 0)].push_back(text(s, 1));
        rc = SQLITE_OK;
    }
    sqlite3_finalize(s);
    s = nullptr;
    // length() of a blob is in the row's head: the pictures themselves are not read
    if (rc == SQLITE_DONE)
        rc = sqlite3_prepare_v2(db, "SELECT ID, TITLE FROM GAME WHERE length(COVER) > 0", -1, &s, nullptr);
    bool stopped = false;
    while (rc == SQLITE_OK && !stopped && (rc = sqlite3_step(s)) == SQLITE_ROW) {
        Cover c;
        c.id = sqlite3_column_int64(s, 0);
        c.title = text(s, 1);
        c.base = base;
        c.serials = serials[c.id];
        sort(c.serials.begin(), c.serials.end());
        if (c.title.empty())
            c.title = c.serials.empty() ? "?" : c.serials[0];
        covers.push_back(c);
        stopped = step && !step(static_cast<int>(covers.size()));
        rc = SQLITE_OK;
    }
    if (!stopped && rc != SQLITE_DONE)
        fprintf(stderr, "%s: %s\n", pathOf(base).c_str(), sqlite3_errmsg(db));
    sqlite3_finalize(s);
    return stopped ? -1 : rc == SQLITE_DONE;
}
// the databases a name's brackets tell: "(USA)", "(Europe, Australia)", "(J)"; empty when they tell nothing
set<int> regionsOf(const string &title) {
    static const map<string, int> regions{
        {"usa", 0},    {"us", 0},      {"u", 0},      {"canada", 0},      {"ntsc-u", 0}, {"europe", 1},  {"eu", 1},     {"e", 1},
        {"pal", 1},    {"uk", 1},      {"france", 1}, {"germany", 1},     {"italy", 1},  {"spain", 1},   {"sweden", 1}, {"netherlands", 1},
        {"norway", 1}, {"finland", 1}, {"denmark", 1}, {"portugal", 1},   {"russia", 1}, {"poland", 1},  {"greece", 1}, {"australia", 1},
        {"japan", 2},  {"jp", 2},      {"j", 2},      {"ntsc-j", 2}};
    set<int> found;
    string word;
    int depth = 0;
    for (char c : title + " ") {
        if (depth > 0 && (isalpha(static_cast<unsigned char>(c)) != 0 || c == '-')) {
            word += static_cast<char>(tolower(static_cast<unsigned char>(c)));
            continue;
        }
        const auto region = regions.find(word);
        if (region != regions.end())
            found.insert(region->second);
        word.clear();
        depth += c == '(' || c == '[' ? 1 : (c == ')' || c == ']') && depth > 0 ? -1 : 0;
    }
    return found;
}
const Cover *coverAt(int i) {
    return i >= 0 && i < static_cast<int>(covers.size()) ? &covers[i] : nullptr;
}
} // namespace

extern "C" {

int coversdb_read(const char *dir, int (*step)(int)) {
    folder = dir;
    covers.clear();
    byName.clear();
    files = 0;
    for (int base = 0; base < BaseCount; base++) {
        sqlite3 *db = openBase(base);
        if (!db)
            continue;
        const int got = readBase(db, base, step);
        sqlite3_close(db);
        if (got < 0) {
            covers.clear();
            return -1;
        }
        files += got;
    }
    stable_sort(covers.begin(), covers.end(), [](const Cover &a, const Cover &b) {
        const int c = strcasecmp(a.title.c_str(), b.title.c_str());
        return c != 0 ? c < 0 : a.base < b.base;
    });
    return coversdb_count();
}
int coversdb_files(void) {
    return files;
}
int coversdb_count(void) {
    return static_cast<int>(covers.size());
}
const char *coversdb_title(int i) {
    const Cover *c = coverAt(i);
    return c ? c->title.c_str() : "";
}
const char *coversdb_region(int i) {
    const Cover *c = coverAt(i);
    return c ? Bases[c->base].region : "";
}
const char *coversdb_serial(int i) {
    const Cover *c = coverAt(i);
    return c && !c->serials.empty() ? c->serials[0].c_str() : "";
}

int coversdb_match(const char *title, const char *serial) {
    const string number = letters(serial);
    if (number.size() >= 8)
        for (size_t i = 0; i < covers.size(); i++)
            for (const string &s : covers[i].serials)
                if (letters(s.c_str()).compare(0, number.size(), number) == 0) // "SLUS-00594-1" too, as AutoBleem does
                    return static_cast<int>(i);
    int best = -1;
    double most = 0.5; // less than that is another game
    for (size_t i = 0; i < covers.size(); i++) {
        const double score = name_likeness(title, covers[i].title.c_str());
        if (score > most) {
            most = score;
            best = static_cast<int>(i);
        }
    }
    return best;
}

int coversdb_by_serial(const char *serial) {
    const string number = serial;
    int best = -1;
    for (size_t i = 0; i < covers.size() && !number.empty(); i++)
        for (const string &s : covers[i].serials) // "SLUS-00594", or "SLUS-00594-1"
            if (strncasecmp(s.c_str(), serial, number.size()) == 0 && (s.size() == number.size() || s[number.size()] == '-') &&
                (best < 0 || covers[i].base < covers[static_cast<size_t>(best)].base))
                best = static_cast<int>(i);
    return best;
}

int coversdb_by_name(const char *title) {
    if (byName.empty())
        for (size_t i = 0; i < covers.size(); i++)
            for (const string &key : drive::nameKeys(covers[i].title))
                byName[key].insert(static_cast<int>(i));
    const set<int> regions = regionsOf(title);
    set<int> found;
    for (const string &key : drive::nameKeys(title)) {
        const auto same = byName.find(key);
        if (same == byName.end())
            continue;
        for (int i : same->second)
            if (regions.empty() || regions.count(covers[static_cast<size_t>(i)].base) > 0)
                found.insert(i);
    }
    return found.size() == 1 ? *found.begin() : -1;
}

int coversdb_near(const char *title) {
    const auto at = find_if(covers.begin(), covers.end(), [&](const Cover &c) { return strcasecmp(c.title.c_str(), title) >= 0; });
    return covers.empty() ? 0 : static_cast<int>(min<size_t>(at - covers.begin(), covers.size() - 1));
}

int coversdb_extract(int i, const char *path) {
    const Cover *c = coverAt(i);
    sqlite3 *db = c ? openBase(c->base) : nullptr;
    sqlite3_stmt *s = nullptr;
    bool ok = false;
    if (!db)
        return 0;
    if (sqlite3_prepare_v2(db, "SELECT COVER FROM GAME WHERE ID=?", -1, &s, nullptr) == SQLITE_OK &&
        sqlite3_bind_int64(s, 1, c->id) == SQLITE_OK && sqlite3_step(s) == SQLITE_ROW) {
        const void *bytes = sqlite3_column_blob(s, 0);
        const size_t size = static_cast<size_t>(sqlite3_column_bytes(s, 0));
        FILE *out = bytes && size > 0 ? fopen(path, "wb") : nullptr;
        if (out) {
            ok = fwrite(bytes, 1, size, out) == size;
            ok = fclose(out) == 0 && ok;
            if (!ok)
                unlink(path);
        }
    } else {
        fprintf(stderr, "%s: %s\n", pathOf(c->base).c_str(), sqlite3_errmsg(db));
    }
    sqlite3_finalize(s);
    sqlite3_close(db);
    return ok ? 1 : 0;
}

} // extern "C"
