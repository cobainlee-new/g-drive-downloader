/*
 * usbgames.cpp - see usbgames.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#include "usbgames.h"
#include "consolegames.hpp"
#include "sqlite/sqlite3ab.h"

#include <algorithm>
#include <cctype>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <dirent.h>
#include <fstream>
#include <iterator>
#include <map>
#include <string>
#include <strings.h>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>

using namespace std;

namespace {
struct Game {
    string title, folder, serial, thumbnail;
    string stem; // its cover file without .png
    string name; // its overlay's
    int console = 0;
};
vector<Game> games;
string gamesDir;
int unscanned;
const char *const Extensions[] = {".png", ".jpg", ".jpeg"}; // the order AutoBleem looks in
const char NoCoverMark[] = "Comment\0G-Drive Covers: no cover"; // a PNG text chunk: keyword, 0, text
const size_t NoCoverMarkSize = sizeof(NoCoverMark) - 1, ChunkFrame = 12; // a chunk's length, type and CRC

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

// Game.ini as AutoBleem's IniFile reads it
bool readIni(const string &path, map<string, string> &values) {
    ifstream in(path, ios::binary);
    string line;
    if (!in)
        return false;
    while (getline(in, line)) {
        line = trim(line.substr(0, line.find('#')));
        const size_t eq = line.find('=');
        if (eq != string::npos)
            values[lower(line.substr(0, eq))] = line.substr(eq + 1);
    }
    return true;
}
// the first of "discs": the names are separated by commas, a comma in a name is written |@ and a | is ||
string firstDisc(const string &discs) {
    string name = discs.substr(0, discs.find(','));
    for (size_t at = 0; (at = name.find("|@", at)) != string::npos; at++)
        name.replace(at, 2, ",");
    for (size_t at = 0; (at = name.find("||", at)) != string::npos; at++)
        name.replace(at, 2, "|");
    return name;
}

// a scanned game's folder; false: its Game.ini names no disc
bool readGame(const string &dir, map<string, string> &ini, Game &g) {
    const string base = firstDisc(ini["discs"]);
    g.folder = dir;
    g.name = dir.substr(dir.rfind('/') + 1);
    g.stem = dir + "/" + base;
    g.title = trim(ini["title"]);
    g.serial = trim(ini["serial"]);
    g.thumbnail = trim(ini["cached_cover_path"]);
    if (g.title.empty())
        g.title = g.name;
    return !base.empty() && base.find('/') == string::npos;
}
Game consoleGame(const ConsoleGame &c, const string &gaadata, const string &coversDir) {
    const string number = to_string(c.id);
    Game g;
    g.console = c.id;
    g.title = c.title.empty() ? "Console game " + number : c.title;
    g.serial = c.serials[0];
    g.folder = gaadata + "/" + number;
    g.thumbnail = g.folder + "/" + g.serial + ".png";
    g.stem = coversDir + "/" + g.serial;
    return g;
}
bool hasSerial(const ConsoleGame &c) {
    return !c.serials.empty() && !c.serials[0].empty() && c.serials[0].find('/') == string::npos;
}
string coverOf(const Game &g) { // its cover file
    for (const char *ext : Extensions)
        if (isFile(g.stem + ext))
            return g.stem + ext;
    return "";
}
string shownOf(const Game &g) {
    const string own = coverOf(g);
    return !own.empty() ? own : !g.thumbnail.empty() && isFile(g.thumbnail) ? g.thumbnail : "";
}

void walk(const string &dir, int depth) {
    vector<string> inside;
    if (DIR *d = opendir(dir.c_str())) {
        while (const dirent *e = readdir(d))
            if (e->d_name[0] != '.' && e->d_name[0] != '!') // !SaveStates, !MemCards
                inside.push_back(e->d_name);
        closedir(d);
    }
    map<string, string> ini;
    const auto it = find_if(inside.begin(), inside.end(), [](const string &n) { return lower(n) == "game.ini"; });
    if (depth > 0 && it != inside.end() && readIni(dir + "/" + *it, ini)) {
        Game g;
        if (readGame(dir, ini, g))
            games.push_back(g);
        else
            unscanned++;
        return;
    }
    if (depth >= 8)
        return;
    for (const string &name : inside) {
        struct stat64 s;
        const string path = dir + "/" + name;
        if (stat64(path.c_str(), &s) == 0 && S_ISDIR(s.st_mode))
            walk(path, depth + 1);
    }
}

void sortGames() { // the stick's, then the console's
    sort(games.begin(), games.end(), [](const Game &a, const Game &b) {
        if ((a.console != 0) != (b.console != 0))
            return b.console != 0;
        const string x = lower(a.title), y = lower(b.title);
        return x != y ? x < y : a.folder < b.folder;
    });
}

// the Game.ini of a folder, however it is written; "" when there is none
string iniOf(const string &folder) {
    string name;
    if (DIR *d = opendir(folder.c_str())) {
        while (const dirent *e = readdir(d))
            if (lower(e->d_name) == "game.ini")
                name = e->d_name;
        closedir(d);
    }
    return name.empty() ? "" : folder + "/" + name;
}
// one line, and no #: the rest of the line would be a remark to AutoBleem
string iniValue(const char *text) {
    string out;
    for (const char *c = text; *c; c++)
        if (*c == '#')
            out += "No.";
        else
            out += static_cast<unsigned char>(*c) < 32 ? ' ' : *c;
    return trim(out);
}
// the title in AutoBleem's list of games, which its menu reads again when an App closes. Its paths end with a /
bool listTitle(const string &root, const string &folder, const string &title) {
    const string file = root + "/System/Databases/regional.db", path = folder + "/";
    sqlite3 *db = nullptr;
    sqlite3_stmt *s = nullptr;
    int rc = sqlite3_open_v2(file.c_str(), &db, SQLITE_OPEN_READWRITE, nullptr), games = 0; // never made here
    if (rc == SQLITE_OK) {
        sqlite3_busy_timeout(db, 2000);
        rc = sqlite3_prepare_v2(db, "UPDATE GAME SET GAME_TITLE_STRING=?1 WHERE PATH=?2 COLLATE NOCASE", -1, &s, nullptr);
    }
    if (rc == SQLITE_OK) {
        sqlite3_bind_text(s, 1, title.c_str(), -1, SQLITE_TRANSIENT);
        sqlite3_bind_text(s, 2, path.c_str(), -1, SQLITE_TRANSIENT);
        rc = sqlite3_step(s);
        games = rc == SQLITE_DONE ? sqlite3_changes(db) : 0;
    }
    if (games == 0)
        fprintf(stderr, "%s: %s\n", file.c_str(), rc == SQLITE_DONE ? "the game is not in it" : db ? sqlite3_errmsg(db) : "no memory");
    sqlite3_finalize(s);
    sqlite3_close(db);
    return games > 0;
}

// "Oddworld: Abe's Oddysee(R)" as a file's name: "Oddworld - Abe's Oddysee"
string plainName(const string &title) {
    string out;
    for (size_t i = 0; i < title.size(); i++) {
        const unsigned char c = static_cast<unsigned char>(title[i]);
        if (title.compare(i, 3, "\xE2\x80\x99") == 0) // a curly apostrophe
            out += '\'';
        else if (c == ':')
            out += " -";
        else if (c >= 32 && c < 127 && strchr("<>\"/\\|?*", c) == nullptr && !(c == ' ' && (out.empty() || out.back() == ' ')))
            out += title[i];
    }
    while (!out.empty() && (out.back() == ' ' || out.back() == '.'))
        out.pop_back();
    return out;
}

const Game *gameAt(int i) {
    return i >= 0 && i < static_cast<int>(games.size()) ? &games[i] : nullptr;
}

unsigned long crcOf(const string &s) {
    unsigned long c = 0xFFFFFFFFul;
    for (unsigned char b : s) {
        c ^= b;
        for (int k = 0; k < 8; k++)
            c = (c & 1) ? 0xEDB88320ul ^ (c >> 1) : c >> 1;
    }
    return c ^ 0xFFFFFFFFul;
}
string bigEndian(unsigned long n) {
    string s;
    for (int shift = 24; shift >= 0; shift -= 8)
        s += static_cast<char>((n >> shift) & 0xFF);
    return s;
}
string noCoverChunk() {
    const string body = "tEXt" + string(NoCoverMark, NoCoverMarkSize);
    return bigEndian(NoCoverMarkSize) + body + bigEndian(crcOf(body));
}
// the remark is the chunk before the last one, IEND
bool hasNoCoverMark(const string &path) {
    const string chunk = noCoverChunk();
    string end(chunk.size(), 0);
    ifstream in(path, ios::binary);
    in.seekg(-static_cast<streamoff>(chunk.size() + ChunkFrame), ios::end);
    return in && in.read(&end[0], static_cast<streamsize>(end.size())) && end == chunk;
}

bool copyFile(const string &from, const string &to) {
    FILE *in = fopen(from.c_str(), "rb");
    if (!in)
        return false;
    FILE *out = fopen(to.c_str(), "wb");
    bool ok = out != nullptr;
    int why = errno;
    vector<char> buffer(65536);
    size_t n;
    while (ok && (n = fread(buffer.data(), 1, buffer.size(), in)) > 0)
        if (fwrite(buffer.data(), 1, n, out) != n)
            ok = false, why = errno;
    if (ok && ferror(in))
        ok = false, why = EIO;
    if (ok && (fflush(out) != 0 || fsync(fileno(out)) != 0))
        ok = false, why = errno;
    fclose(in);
    if (out && fclose(out) != 0 && ok)
        ok = false, why = errno;
    if (!ok && out)
        unlink(to.c_str());
    errno = why;
    return ok;
}
bool writeFile(const string &bytes, const string &to) {
    FILE *out = fopen(to.c_str(), "wb");
    if (!out)
        return false;
    bool ok = fwrite(bytes.data(), 1, bytes.size(), out) == bytes.size() && fflush(out) == 0 && fsync(fileno(out)) == 0;
    int why = errno;
    if (fclose(out) != 0 && ok)
        ok = false, why = errno;
    if (!ok)
        unlink(to.c_str());
    errno = why;
    return ok;
}
// whole on the stick before it takes the old one's place
bool replaceFile(const string &bytes, const string &path) {
    const string fresh = path + ".new";
    if (!writeFile(bytes, fresh))
        return false;
    if (rename(fresh.c_str(), path.c_str()) == 0)
        return true;
    const int why = errno;
    unlink(fresh.c_str());
    errno = why;
    return false;
}
// the folder of the console games' covers is made with the first one
bool coverFolder(const Game &g) {
    return !g.console || mkdir(g.stem.substr(0, g.stem.rfind('/')).c_str(), 0777) == 0 || errno == EEXIST;
}
// <target>.new, whole on the stick by now, becomes the game's only cover file: a stick pulled or full before that
// leaves the old cover as it was
bool takeCover(const Game &g, const string &target) {
    const string fresh = target + ".new";
    if (rename(fresh.c_str(), target.c_str()) != 0) {
        const int why = errno;
        unlink(fresh.c_str());
        errno = why;
        return false;
    }
    // a .png there before would still be the one shown over a new .jpg
    for (const char *ext : Extensions)
        if (g.stem + ext != target && unlink((g.stem + ext).c_str()) != 0 && errno != ENOENT)
            return false;
    sync();
    return true;
}
} // namespace

extern "C" {

int games_read(const char *games_dir) {
    games.clear();
    unscanned = 0;
    gamesDir = games_dir;
    walk(games_dir, 0);
    sortGames();
    return games_count();
}
int games_add_console(const char *root, const char *gaadata, const char *covers_dir) {
    for (const ConsoleGame &c : console_games(root)) {
        if (!hasSerial(c))
            continue;
        Game g = consoleGame(c, gaadata, covers_dir);
        g.name = plainName(g.title);
        if (g.name.empty())
            g.name = "Console game " + to_string(c.id);
        games.push_back(g);
    }
    sortGames();
    return games_count();
}
int folder_title(const char *folder, char *title, int size) {
    map<string, string> ini;
    const string path = iniOf(folder);
    title[0] = 0;
    if (path.empty() || !readIni(path, ini) || firstDisc(ini["discs"]).empty())
        return 0;
    string now = trim(ini["title"]);
    if (now.empty()) // as AutoBleem does
        now = string(folder).substr(string(folder).rfind('/') + 1);
    snprintf(title, static_cast<size_t>(size), "%s", now.c_str());
    return 1;
}
int folder_rename(const char *root, const char *folder, const char *title) {
    const string path = iniOf(folder), name = iniValue(title);
    if (name.empty()) {
        errno = EINVAL;
        return 0;
    }
    char old[2];
    if (!folder_title(folder, old, sizeof(old))) {
        errno = ENOENT;
        return 0;
    }
    ifstream in(path, ios::binary);
    const string all((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
    const string end = all.find("\r\n") != string::npos ? "\r\n" : "\n";
    string now;
    bool there = false;
    for (size_t at = 0, next; at < all.size(); at = next) {
        next = all.find('\n', at);
        next = next == string::npos ? all.size() : next + 1;
        const string line = all.substr(at, next - at);
        if (lower(trim(line.substr(0, line.find('=')))) == "title" && line.find('=') != string::npos) {
            now += "Title=" + name + end;
            there = true;
        } else {
            now += line;
        }
    }
    if (!there) {
        if (!now.empty() && now.back() != '\n')
            now += end;
        now += "Title=" + name + end;
    }
    if (now != all && !replaceFile(now, path))
        return 0;
    const bool listed = listTitle(root, folder, name);
    sync();
    return listed ? 1 : 2;
}
static vector<ConsoleGame> consoleGames;
int console_titles(const char *root) {
    static bool there = false;
    if (!there) {
        there = true;
        consoleGames = console_games(root);
        for (ConsoleGame &c : consoleGames)
            if (c.title.empty())
                c.title = "Console game " + to_string(c.id);
        sort(consoleGames.begin(), consoleGames.end(),
             [](const ConsoleGame &a, const ConsoleGame &b) { return strcasecmp(a.title.c_str(), b.title.c_str()) < 0; });
    }
    return static_cast<int>(consoleGames.size());
}
const char *console_title(int i) {
    return i >= 0 && i < static_cast<int>(consoleGames.size()) ? consoleGames[static_cast<size_t>(i)].title.c_str() : "";
}
static int tellShown(const Game &g, char *path, int size, char *serial, int serial_size) {
    snprintf(path, static_cast<size_t>(size), "%s", shownOf(g).c_str());
    snprintf(serial, static_cast<size_t>(serial_size), "%s", g.serial.c_str());
    return 1;
}
int folder_shown(const char *folder, char *path, int size, char *serial, int serial_size) {
    map<string, string> ini;
    const string file = iniOf(folder);
    Game g;
    path[0] = serial[0] = 0;
    return !file.empty() && readIni(file, ini) && readGame(folder, ini, g) ? tellShown(g, path, size, serial, serial_size) : 0;
}
int console_shown(int i, const char *gaadata, const char *covers_dir, char *path, int size, char *serial, int serial_size) {
    path[0] = serial[0] = 0;
    if (i < 0 || i >= static_cast<int>(consoleGames.size()) || !hasSerial(consoleGames[static_cast<size_t>(i)]))
        return 0;
    return tellShown(consoleGame(consoleGames[static_cast<size_t>(i)], gaadata, covers_dir), path, size, serial, serial_size);
}
int games_count(void) {
    return static_cast<int>(games.size());
}
int games_unscanned(void) {
    return unscanned;
}
const char *game_title(int i) {
    const Game *g = gameAt(i);
    return g ? g->title.c_str() : "";
}
const char *game_folder(int i) {
    const Game *g = gameAt(i);
    return g ? g->folder.c_str() : "";
}
int game_console(int i) {
    const Game *g = gameAt(i);
    return g ? g->console : 0;
}
const char *game_serial(int i) {
    const Game *g = gameAt(i);
    return g ? g->serial.c_str() : "";
}

int game_cover(int i, char *path, int size) {
    const Game *g = gameAt(i);
    snprintf(path, static_cast<size_t>(size), "%s", g ? coverOf(*g).c_str() : "");
    return path[0] != 0;
}

int game_no_cover(int i) {
    const Game *g = gameAt(i);
    return g && hasNoCoverMark(g->stem + ".png") ? 1 : 0;
}

int game_shown(int i, char *path, int size) {
    const Game *g = gameAt(i);
    snprintf(path, static_cast<size_t>(size), "%s", g ? shownOf(*g).c_str() : "");
    return path[0] != 0;
}

int game_set_cover(int i, const char *picture, int kind) {
    const Game *g = gameAt(i);
    if (!g || (kind != PICTURE_PNG && (kind != PICTURE_JPEG || g->console))) {
        errno = EINVAL;
        return 0;
    }
    if (!coverFolder(*g))
        return 0;
    const string target = g->stem + (kind == PICTURE_PNG ? ".png" : ".jpg");
    return copyFile(picture, target + ".new") && takeCover(*g, target) ? 1 : 0;
}

int game_set_no_cover(int i, const char *picture) {
    const Game *g = gameAt(i);
    const string last = string(4, 0) + "IEND\xAE\x42\x60\x82";
    ifstream in(picture, ios::binary);
    if (!g || !in) {
        errno = g ? ENOENT : EINVAL;
        return 0;
    }
    string png((istreambuf_iterator<char>(in)), istreambuf_iterator<char>());
    if (png.compare(0, 8, "\x89PNG\r\n\x1a\n") != 0 || png.size() < 8 + last.size() || png.compare(png.size() - last.size(), last.size(), last) != 0) {
        errno = EINVAL;
        return 0;
    }
    png.insert(png.size() - last.size(), noCoverChunk());
    if (!coverFolder(*g))
        return 0;
    const string target = g->stem + ".png";
    return writeFile(png, target + ".new") && takeCover(*g, target) ? 1 : 0;
}

int game_delete_cover(int i) {
    const Game *g = gameAt(i);
    int deleted = 0, why = ENOENT;
    for (const char *ext : Extensions) {
        if (g && unlink((g->stem + ext).c_str()) == 0)
            deleted++;
        else if (g && errno != ENOENT)
            why = errno;
    }
    sync();
    errno = why;
    return deleted > 0 && why == ENOENT ? 1 : 0;
}

int game_overlay(int i, const char *dir, char *path, int size) {
    const Game *g = gameAt(i);
    const string file = g ? string(dir) + "/" + g->name + ".png" : "";
    snprintf(path, static_cast<size_t>(size), "%s", file.c_str());
    return g && isFile(file) ? 1 : 0;
}

int game_set_overlay(int i, const char *dir, const char *picture) {
    char path[1200];
    game_overlay(i, dir, path, sizeof(path));
    if (!path[0]) {
        errno = EINVAL;
        return 0;
    }
    if (mkdir(dir, 0777) != 0 && errno != EEXIST)
        return 0;
    // whole on the stick before it takes the place of the one there is; the emulator lists no .new
    const string fresh = string(path) + ".new";
    if (!copyFile(picture, fresh))
        return 0;
    if (rename(fresh.c_str(), path) != 0) {
        const int why = errno;
        unlink(fresh.c_str());
        errno = why;
        return 0;
    }
    sync();
    return 1;
}

int game_delete_overlay(int i, const char *dir) {
    char path[1200];
    if (!game_overlay(i, dir, path, sizeof(path))) {
        errno = ENOENT;
        return 0;
    }
    const int ok = unlink(path) == 0;
    const int why = errno;
    sync();
    errno = why;
    return ok;
}

// Two files in the game's save folder, Games/!SaveStates/<folder, or a console game's number>. The first is this App's,
// and our emulator reads it (its ab_overlay.h); not pcsx.custom.cfg, because AutoBleem locks the settings of a game that
// has one. But where the emulator's menu saved one with an overlay in it, that has the last word: so it is told as well.
int game_use_overlay(int i, int on) {
    const Game *g = gameAt(i);
    if (!g || gamesDir.empty()) {
        errno = EINVAL;
        return 0;
    }
    const string states = gamesDir + "/!SaveStates", folder = states + "/" + (g->console ? to_string(g->console) : g->name);
    const string own = folder + "/pcsx.overlay.cfg", saved = folder + "/pcsx.custom.cfg", png = g->name + ".png";
    bool ok;
    if (on) {
        if ((mkdir(states.c_str(), 0777) != 0 && errno != EEXIST) || (mkdir(folder.c_str(), 0777) != 0 && errno != EEXIST))
            return 0;
        ok = replaceFile("ab_ovl_on = 1\nab_overlay = " + png + "\n", own);
    } else {
        ok = unlink(own.c_str()) == 0 || errno == ENOENT;
    }
    int why = errno;
    ifstream in(saved, ios::binary);
    if (in) {
        string all((istreambuf_iterator<char>(in)), istreambuf_iterator<char>()), now;
        const bool its = all.find("\nab_overlay = " + png) != string::npos;
        // one saved before there were overlays says nothing of them; one with another overlay keeps it when this one goes
        if (all.find("\nab_ovl_on = ") != string::npos && (on || its)) {
            for (size_t at = 0, end; at < all.size(); at = end) {
                end = min(all.find('\n', at), all.size() - 1) + 1;
                const string line = all.substr(at, end - at);
                if (line.compare(0, 12, "ab_ovl_on = ") == 0)
                    now += on ? "ab_ovl_on = 1\n" : "ab_ovl_on = 0\n";
                else if (on && line.compare(0, 13, "ab_overlay = ") == 0)
                    now += "ab_overlay = " + png + "\n";
                else if (on && line.compare(0, 15, "ab_ovl_level = ") == 0 && strtoul(line.c_str() + 15, nullptr, 16) == 0)
                    now += "ab_ovl_level = 0x64\n"; // it would not be seen
                else
                    now += line;
            }
            if (now != all && !replaceFile(now, saved))
                ok = false, why = errno;
        }
    }
    sync();
    errno = why;
    return ok ? 1 : 0;
}

int picture_kind(const char *path, int *w, int *h) {
    ifstream in(path, ios::binary);
    unsigned char b[24] = {0};
    *w = *h = 0;
    in.read(reinterpret_cast<char *>(b), sizeof(b));
    const streamsize got = in.gcount();
    if (got >= 24 && memcmp(b, "\x89PNG\r\n\x1a\n", 8) == 0) {
        *w = (b[16] & 0x7f) << 24 | b[17] << 16 | b[18] << 8 | b[19];
        *h = (b[20] & 0x7f) << 24 | b[21] << 16 | b[22] << 8 | b[23];
        return PICTURE_PNG;
    }
    if (got < 4 || b[0] != 0xFF || b[1] != 0xD8 || b[2] != 0xFF)
        return PICTURE_NONE;
    // a JPEG: from mark to mark, to the one with the size (SOF)
    in.clear();
    for (streamoff at = 2;;) {
        unsigned char m[9];
        in.seekg(at);
        if (!in.read(reinterpret_cast<char *>(m), 4) || m[0] != 0xFF)
            break;
        if (m[1] == 0xFF) { // padding
            at++;
            continue;
        }
        if (m[1] >= 0xC0 && m[1] <= 0xCF && m[1] != 0xC4 && m[1] != 0xC8 && m[1] != 0xCC) {
            if (in.read(reinterpret_cast<char *>(m + 4), 5)) {
                *h = m[5] << 8 | m[6];
                *w = m[7] << 8 | m[8];
            }
            break;
        }
        if (m[1] == 0xDA || m[1] == 0xD9)
            break;
        at += 2 + (m[1] == 0x01 || (m[1] >= 0xD0 && m[1] <= 0xD8) ? 0 : (m[2] << 8 | m[3]));
    }
    return PICTURE_JPEG;
}

} // extern "C"
