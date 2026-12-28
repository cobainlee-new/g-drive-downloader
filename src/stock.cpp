/* stock.cpp - see stock.h. (C) Cobain Lee. License: GPL-3.0-or-later. */
#include "stock.h"
#include "consolegames.hpp"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <map>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace std;

namespace {
struct Entry {
    int kind;
    string title, shared, path, safe; // safe: its folder in safe_dir
    string folder;
    vector<string> serials, users;
    int saves, blocks;
};
vector<Entry> all;
string gamesDir, safeDir;

string lower(string s) {
    for (char &c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
string trim(const string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
bool isFile(const string &path) {
    struct stat64 s;
    return stat64(path.c_str(), &s) == 0 && S_ISREG(s.st_mode);
}
bool isDir(const string &path) {
    struct stat64 s;
    return stat64(path.c_str(), &s) == 0 && S_ISDIR(s.st_mode);
}
vector<string> inside(const string &dir) {
    vector<string> names;
    if (DIR *d = opendir(dir.c_str())) {
        while (const dirent *e = readdir(d))
            if (e->d_name[0] != '.')
                names.push_back(e->d_name);
        closedir(d);
    }
    sort(names.begin(), names.end());
    return names;
}

// Game.ini as AutoBleem's IniFile reads it
map<string, string> readIni(const string &path) {
    map<string, string> values;
    ifstream in(path, ios::binary);
    string line;
    while (getline(in, line)) {
        line = trim(line.substr(0, line.find('#')));
        const size_t eq = line.find('=');
        if (eq != string::npos)
            values[lower(line.substr(0, eq))] = trim(line.substr(eq + 1));
    }
    return values;
}

unique_ptr<struct card> readCard(const string &path) {
    ifstream in(path, ios::binary);
    const string bytes((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
    unique_ptr<struct card> c(new struct card);
    if (bytes.size() < 2 || !card_take(c.get(), reinterpret_cast<const unsigned char *>(bytes.data()), static_cast<long>(bytes.size())))
        c.reset();
    return c;
}

// only the directory: a list of hundreds of games is read in a moment
void countSaves(Entry &e) {
    unique_ptr<struct card> c(new struct card);
    memset(c.get(), 0, sizeof(*c));
    struct stat64 s;
    e.saves = e.blocks = 0;
    if (stat64(e.path.c_str(), &s) != 0) {
        e.saves = -1;
        return;
    }
    const long skip = card_header(static_cast<long>(s.st_size));
    ifstream in(e.path, ios::binary);
    if (skip < 0 || !in.seekg(skip) || !in.read(reinterpret_cast<char *>(c->b), 2048) || c->b[0] != 'M' || c->b[1] != 'C') {
        e.saves = -2;
        return;
    }
    e.saves = card_saves(c.get());
    e.blocks = card_used(c.get());
}

void walk(const string &dir, int depth) {
    vector<string> names = inside(dir);
    const auto it = find_if(names.begin(), names.end(), [](const string &n) { return lower(n) == "game.ini"; });
    if (depth > 0 && it != names.end()) {
        map<string, string> ini = readIni(dir + "/" + *it);
        const string folder = dir.substr(dir.rfind('/') + 1);
        Entry e = {};
        e.kind = STOCK_GAME;
        e.title = ini["title"].empty() ? folder : ini["title"];
        e.serials.push_back(ini["serial"]);
        e.folder = folder;
        e.path = gamesDir + "/!SaveStates/" + folder + "/memcards/card1.mcd";
        e.safe = "game - " + folder;
        const string set = ini["memcard"];
        if (!set.empty() && set != "SONY" && set.find('/') == string::npos && isFile(gamesDir + "/!MemCards/" + set + "/card1.mcd")) {
            e.shared = set;
            e.path = gamesDir + "/!MemCards/" + set + "/card1.mcd";
            e.safe = "shared - " + set;
        }
        if (!ini["discs"].empty()) // one AutoBleem has scanned: until then it has no card
            all.push_back(e);
        return;
    }
    if (depth < 8)
        for (const string &name : names)
            if (name[0] != '!' && isDir(dir + "/" + name))
                walk(dir + "/" + name, depth + 1);
}

Entry *entry(int i) {
    return i >= 0 && i < static_cast<int>(all.size()) ? &all[static_cast<size_t>(i)] : nullptr;
}

bool writeWhole(const string &path, const struct card &c) {
    const string fresh = path + ".new";
    FILE *f = fopen(fresh.c_str(), "wb");
    if (!f)
        return false;
    bool ok = fwrite(c.b, 1, CARD_SIZE, f) == CARD_SIZE && fflush(f) == 0 && fsync(fileno(f)) == 0;
    int why = errno;
    if (fclose(f) != 0 && ok)
        ok = false, why = errno;
    if (ok) { // read back before it takes the old one's place
        const unique_ptr<struct card> back = readCard(fresh);
        if (!back || memcmp(back->b, c.b, CARD_SIZE) != 0)
            ok = false, why = EIO;
    }
    if (ok && rename(fresh.c_str(), path.c_str()) != 0)
        ok = false, why = errno;
    if (!ok)
        unlink(fresh.c_str());
    sync();
    errno = why;
    return ok;
}

vector<string> kept(const Entry &e) { // the oldest first
    vector<string> names;
    for (const string &n : inside(safeDir + "/" + e.safe))
        if (n.size() == 10 && n.compare(6, 4, ".mcd") == 0 && all_of(n.begin(), n.begin() + 6, [](char c) { return isdigit(static_cast<unsigned char>(c)); }))
            names.push_back(n);
    return names;
}

bool keep(const Entry &e) {
    const unique_ptr<struct card> now = readCard(e.path);
    if (!now)
        return true; // no card there (a file that is none: stock_save)
    const string dir = safeDir + "/" + e.safe;
    mkdir(safeDir.c_str(), 0755);
    mkdir(dir.c_str(), 0755);
    vector<string> names = kept(e);
    char next[24];
    snprintf(next, sizeof(next), "/%06d.mcd", names.empty() ? 1 : (atoi(names.back().c_str()) + 1) % 1000000);
    if (!writeWhole(dir + next, *now))
        return false;
    for (size_t n = 0; n + 4 < names.size(); n++)
        unlink((dir + "/" + names[n]).c_str());
    return true;
}
} // namespace

extern "C" {

int stock_read(const char *root, const char *safe_dir) {
    all.clear();
    gamesDir = string(root) + "/Games";
    safeDir = safe_dir;
    walk(gamesDir, 0);

    map<int, ConsoleGame> own;
    for (const ConsoleGame &g : console_games(root))
        own[g.id] = g;
    for (int id = 1; id <= 99; id++) {
        const string number = to_string(id);
        Entry e = {};
        e.kind = STOCK_CONSOLE;
        e.path = gamesDir + "/!SaveStates/" + number + "/memcards/card1.mcd";
        // one with a Game.ini is a USB game whose folder is called "7"
        if (any_of(all.begin(), all.end(), [&](const Entry &o) { return o.safe == "game - " + number; }))
            continue;
        // each of the console's games, its card may be still to come; without their names: the cards there are
        if (own.empty() ? !isFile(e.path) : !own.count(id))
            continue;
        e.title = own[id].title.empty() ? "Console game " + number : own[id].title;
        e.serials = own[id].serials;
        e.safe = "console - " + number;
        all.push_back(e);
    }
    sort(all.begin(), all.end(), [](const Entry &a, const Entry &b) {
        if (a.kind != b.kind) // the stick's, then the console's
            return a.kind < b.kind;
        const string x = lower(a.title), y = lower(b.title);
        return x != y ? x < y : a.path < b.path;
    });
    vector<size_t> twins; // two of one title: their folders tell them apart
    for (size_t i = 0; i < all.size(); i++)
        if ((i > 0 && lower(all[i - 1].title) == lower(all[i].title)) || (i + 1 < all.size() && lower(all[i + 1].title) == lower(all[i].title)))
            twins.push_back(i);
    for (const size_t i : twins)
        if (all[i].kind == STOCK_GAME)
            all[i].title += "  [" + all[i].folder + "]";
    vector<Entry> sets;
    for (const string &name : inside(gamesDir + "/!MemCards")) {
        Entry e = {};
        e.kind = STOCK_SHARED;
        e.title = e.shared = name;
        e.path = gamesDir + "/!MemCards/" + name + "/card1.mcd";
        e.safe = "shared - " + name;
        if (!isFile(e.path))
            continue;
        for (const Entry &g : all)
            if (g.shared == name)
                e.users.push_back(g.title);
        sets.push_back(e);
    }
    for (Entry &g : all)
        for (const Entry &s : sets)
            if (!g.shared.empty() && g.shared == s.shared)
                g.users = s.users;
    all.insert(all.begin(), sets.begin(), sets.end());
    for (Entry &e : all)
        countSaves(e);
    return stock_count();
}

int stock_count(void) { return static_cast<int>(all.size()); }
int stock_busy(void) { return isFile(gamesDir + "/!SaveStates/memcard-swap.txt"); }
int stock_kind(int i) { return entry(i) ? entry(i)->kind : STOCK_GAME; }
const char *stock_title(int i) { return entry(i) ? entry(i)->title.c_str() : ""; }
const char *stock_shared(int i) { return entry(i) ? entry(i)->shared.c_str() : ""; }
const char *stock_serial(int i) { return entry(i) && !entry(i)->serials.empty() ? entry(i)->serials[0].c_str() : ""; }
int stock_users(int i) { return entry(i) ? static_cast<int>(entry(i)->users.size()) : 0; }
const char *stock_user(int i, int n) { return n >= 0 && n < stock_users(i) ? entry(i)->users[static_cast<size_t>(n)].c_str() : ""; }
int stock_saves(int i) { return entry(i) ? entry(i)->saves : -1; }
int stock_blocks(int i) { return entry(i) ? entry(i)->blocks : 0; }

int stock_is_of(int i, const char *code) {
    const Entry *e = entry(i);
    const auto digits = [](const string &s) { // "SCUS-94163", "SCUS_941.63": SCUS94163
        string out;
        for (const char c : s)
            if (isalnum(static_cast<unsigned char>(c)))
                out += static_cast<char>(toupper(static_cast<unsigned char>(c)));
        return out.substr(0, 9);
    };
    bool known = false;
    if (!e || !e->shared.empty())
        return 1;
    for (const string &s : e->serials) {
        if (digits(s).size() == 9)
            known = true;
        if (digits(s) == digits(code))
            return 1;
    }
    return !known;
}

int stock_load(int i, struct card *c) {
    const Entry *e = entry(i);
    if (!e)
        return -1;
    if (!isFile(e->path)) {
        card_blank(c);
        return 0;
    }
    const unique_ptr<struct card> got = readCard(e->path);
    if (!got)
        return -1;
    *c = *got;
    return 1;
}

int stock_save(int i, const struct card *c) {
    Entry *e = entry(i);
    if (!e || c->b[0] != 'M' || c->b[1] != 'C') {
        errno = EINVAL;
        return 0;
    }
    const string dir = e->path.substr(0, e->path.rfind('/')); // a game never played may have no folder for it
    mkdir(dir.substr(0, dir.rfind('/')).c_str(), 0755);
    mkdir(dir.c_str(), 0755);
    // a file that is no card is not thrown away either
    const bool damaged = isFile(e->path) && !readCard(e->path);
    if (damaged && rename(e->path.c_str(), (e->path + ".damaged").c_str()) != 0)
        return 0;
    const bool ok = keep(*e) && writeWhole(e->path, *c);
    const int why = errno;
    if (!ok && damaged)
        rename((e->path + ".damaged").c_str(), e->path.c_str());
    for (Entry &o : all)
        if (o.path == e->path)
            countSaves(o);
    errno = why;
    return ok;
}

int stock_undo_there(int i) { return entry(i) && !kept(*entry(i)).empty(); }

int stock_undo(int i, struct card *c) {
    const Entry *e = entry(i);
    const vector<string> names = e ? kept(*e) : vector<string>();
    const unique_ptr<struct card> got = names.empty() ? nullptr : readCard(safeDir + "/" + e->safe + "/" + names.back());
    if (!got)
        return 0;
    *c = *got;
    return 1;
}

int stock_undo_do(int i) {
    unique_ptr<struct card> c(new struct card);
    const Entry *e = entry(i);
    if (!e || !stock_undo(i, c.get())) {
        errno = ENOENT;
        return 0;
    }
    const string used = safeDir + "/" + e->safe + "/" + kept(*e).back();
    if (!stock_save(i, c.get()))
        return 0;
    unlink(used.c_str());
    sync();
    return 1;
}

} // extern "C"
