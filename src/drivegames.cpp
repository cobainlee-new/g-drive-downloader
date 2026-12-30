/*
 * drivegames.cpp - the games of a Google Drive folder, see drivelists.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#include "drivelists.h"
#include "drivetree.hpp"

#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <regex>
#include <set>

using namespace std;
using namespace drive;

namespace {
struct Place : Folder {
    // "Game (Disc 1)" and "Game (Disc 2)" next to each other are one game: see joinDiscs()
    string title;     // that game's
    int disc = 0;     // this folder's disc
    vector<int> with; // the first disc's folder: all the folders of the game; empty in the others
};
struct GameFile {
    Entry entry;
    string ext, title;
    int disc = 0;
};
struct Game {
    string title;
    vector<GameFile> files;
};

string listName;
vector<Game> games;
vector<string> problems;
map<int, Place> places; // drive.cpp's folders, while the list is made

// "tar.gz" is not here: AutoBleem's unzip processor reads zip, 7z and rar
bool rarVolume(const string &ext) { // Game.rar, Game.r00, Game.r01, ...
    return ext == "rar" || (ext.size() == 3 && ext[0] == 'r' && isdigit(ext[1]) != 0 && isdigit(ext[2]) != 0);
}
// a whole disc in one file (or one archive), the best first; 0 = not one
int wholeRank(const string &ext) {
    return ext == "chd" ? 1 : ext == "pbp" ? 2 : ext == "zip" ? 3 : ext == "7z" ? 4 : rarVolume(ext) ? 5 : 0;
}
bool isTrack(const string &ext) {
    return ext == "bin" || ext == "img" || ext == "iso" || ext == "ecm";
}

bool isCompanion(const string &ext) { // goes with an image, is none
    return ext == "sbi" || ext == "ccd" || ext == "sub";
}

// "Game (Disc 2) (Rev 1)": 2, and the text before and after the mark; 0 for a name without one
int cutDisc(const string &name, string &before, string &after) {
    static const regex disc(
        R"re((^|[\s._-]*[(\[]|[\s._-]+)(disco|disc|disk|cd)[\s._-]*([0-9]{1,2})(\s*(of|de)\s*[0-9]+)?([)\]]|(?=[\s._-]|$)))re",
        regex::icase);
    smatch m;
    if (!regex_search(name, m, disc))
        return 0;
    before = m.prefix().str();
    after = m.suffix().str();
    return atoi(m[3].str().c_str());
}

// the title and the disc number a file's name says
GameFile readName(const Entry &entry) {
    static const regex track(R"re([\s._-]*[(\[]?(track|faixa)[\s._-]*[0-9]+[)\]]?)re", regex::icase);
    static const regex volume(R"re(\.part[0-9]+$)re", regex::icase);
    GameFile f;
    f.entry = entry;
    f.ext = extensionOf(entry.name);
    string title = entry.name.substr(0, entry.name.size() - f.ext.size() - 1);
    if (f.ext == "ecm" && isTrack(extensionOf(title)))
        title = title.substr(0, title.rfind('.')); // Game.bin.ecm
    if (isTrack(f.ext))
        title = regex_replace(title, track, "");
    if (f.ext == "rar")
        title = regex_replace(title, volume, "");
    string before, after;
    if ((f.disc = cutDisc(title, before, after)) > 0)
        title = before + after;
    f.title = trim(title);
    return f;
}

bool isGameFile(const string &ext) {
    return wholeRank(ext) > 0 || isTrack(ext) || ext == "cue" || isCompanion(ext); // else a picture, a text
}

// The folders "Game (Disc 1)", "Game (Disc 2)" of one place are one game - as AutoBleem's scan makes them one folder,
// but known here before that, so the game is listed once, downloaded whole and recognised in Games/ afterwards.
void joinDiscs() {
    typedef map<string, vector<int>> Groups;
    Groups groups, strict;
    auto add = [](Groups &to, int number, const Place &f, const string &title) {
        to[to_string(f.parent) + "/" + lower(title)].push_back(number);
    };
    auto join = [](const vector<int> &group) { // false: a disc is there twice, so they are not one game
        set<int> discs;
        for (int n : group)
            if (!discs.insert(places[n].disc).second)
                return false;
        if (group.size() > 1) {
            for (int n : group)
                places[n].title = places[group[0]].title;
            places[group[0]].with = group;
        } else {
            places[group[0]].disc = 0; // alone: a folder like any other
        }
        return true;
    };
    for (auto &read : places) {
        Place &f = read.second;
        string before, after;
        f.with.clear();
        f.disc = 0;
        if (none_of(f.files.begin(), f.files.end(), [](const Entry &e) { return isGameFile(extensionOf(e.name)); }))
            continue;
        const int disc = cutDisc(f.name, before, after);
        f.title = trim(before);
        if (disc == 0 || f.title.empty())
            continue;
        f.disc = disc;
        add(groups, read.first, f, f.title); // what follows the mark may differ: "(Disc 1) (Leon)", "(Disc 2) (Claire)"
    }
    for (auto &g : groups) {
        if (join(g.second))
            continue;
        for (int n : g.second) { // "(Disc 1)" and "(Disc 1) (Rev 1)": then it has to agree
            Place &f = places[n];
            string before, after;
            cutDisc(f.name, before, after);
            f.title = trim(before + after);
            add(strict, n, f, f.title);
        }
    }
    for (auto &g : strict)
        if (!join(g.second))
            for (int n : g.second)
                places[n].disc = 0;
}

void gather() {
    joinDiscs();
    games.clear();
    problems.clear();
    set<string> titles;
    vector<int> order;
    for (const auto &read : places)
        order.push_back(read.first);
    for (int number : order) {
        const Place &folder = places[number];
        const bool top = folder.parent == 0; // the folder chosen itself, not one in it
        const bool joined = !folder.with.empty();
        if (folder.disc > 0 && !joined)
            continue; // a later disc: it is with the first
        vector<GameFile> files;
        set<string> all;
        bool sameNames = false;
        int cues = 0, whole = 0;
        for (int part : joined ? folder.with : vector<int>{number}) {
            const Place &from = places[part];
            set<string> names;
            for (const Entry &e : from.files) {
                const string ext = extensionOf(e.name);
                if (!isGameFile(ext))
                    continue;
                if (!names.insert(lower(e.name)).second) {
                    problems.push_back(e.name + ": there twice, the first one is used");
                    continue; // Drive allows two files of one name
                }
                sameNames = !all.insert(lower(e.name)).second || sameNames;
                files.push_back(readName(e));
                if (joined)
                    files.back().disc = from.disc;
                cues += ext == "cue" ? 1 : 0;
                whole += wholeRank(ext) > 0 ? 1 : 0;
            }
        }
        if (sameNames) // "game.bin" in every disc's folder; the program mends the .cue files the same way
            for (GameFile &f : files)
                f.entry.name = "Disc " + to_string(f.disc) + " - " + f.entry.name;
        // a folder with a game's .bin, .cue or .img files is that game, and its name is the game's - whatever the
        // files are called. In the folder chosen itself, a lone .cue has every track there.
        const bool ownFolder = joined || (!top && whole == 0 && !files.empty());
        if (ownFolder) {
            for (GameFile &f : files)
                f.title = joined ? folder.title : folder.name;
        } else if (cues == 1 && whole == 0) {
            const GameFile cue = *find_if(files.begin(), files.end(), [](const GameFile &f) { return f.ext == "cue"; });
            for (GameFile &f : files) {
                f.title = cue.title;
                f.disc = cue.disc;
            }
        }
        map<string, vector<GameFile>> byTitle;
        for (const GameFile &f : files)
            byTitle[lower(f.title)].push_back(f);
        for (auto &group : byTitle) {
            vector<GameFile> &parts = group.second;
            // a disc there in two forms (Game.chd and Game.zip): the best one alone
            map<int, int> best;
            for (const GameFile &f : parts) {
                const int rank = wholeRank(f.ext);
                if (rank > 0 && (best[f.disc] == 0 || rank < best[f.disc]))
                    best[f.disc] = rank;
            }
            parts.erase(remove_if(parts.begin(), parts.end(),
                                  [&](const GameFile &f) {
                                      return best[f.disc] > 0 && !isCompanion(f.ext) && wholeRank(f.ext) != best[f.disc];
                                  }),
                        parts.end());
            if (none_of(parts.begin(), parts.end(),
                        [](const GameFile &f) { return wholeRank(f.ext) > 0 || isTrack(f.ext); })) {
                problems.push_back(parts.front().entry.name + ": no disc image with it");
                continue;
            }
            // "disc1.chd", "1.bin": the folder says which game it is
            Game game;
            game.title = parts.front().title;
            const bool wordless = none_of(game.title.begin(), game.title.end(),
                                          [](unsigned char c) { return c >= 128 || isalpha(c) != 0; });
            if (game.title.empty() || (wordless && !top && byTitle.size() == 1))
                game.title = folder.name;
            if (titles.count(lower(game.title)) > 0 && !ownFolder)
                game.title += " (" + folder.name + ")";
            const string base = game.title;
            for (int i = 2; !titles.insert(lower(game.title)).second; i++)
                game.title = base + " #" + to_string(i);
            stable_sort(parts.begin(), parts.end(),
                        [](const GameFile &a, const GameFile &b) { return a.disc < b.disc; });
            game.files = parts;
            games.push_back(game);
        }
    }
    sort(games.begin(), games.end(), [](const Game &a, const Game &b) { return lower(a.title) < lower(b.title); });
}

const Game *gameAt(int i) {
    return i >= 0 && i < static_cast<int>(games.size()) ? &games[i] : nullptr;
}
const GameFile *fileAt(int game, int file) {
    const Game *g = gameAt(game);
    return g != nullptr && file >= 0 && file < static_cast<int>(g->files.size()) ? &g->files[file] : nullptr;
}
} // namespace

extern "C" {

void dgames_make(void) {
    places.clear();
    for (const auto &read : folders)
        static_cast<Folder &>(places[read.first]) = read.second;
    listName = places.count(1) > 0 ? places[1].name : "";
    gather();
    places.clear();
}
void dgames_clear(void) {
    listName.clear();
    games.clear();
    problems.clear();
}

const char *dgames_name(void) {
    return listName.c_str();
}
int dgames_count(void) {
    return static_cast<int>(games.size());
}
const char *dgame_title(int game) {
    const Game *g = gameAt(game);
    return g ? g->title.c_str() : "";
}
int dgame_files(int game) {
    const Game *g = gameAt(game);
    return g ? static_cast<int>(g->files.size()) : 0;
}
int dgame_discs(int game) {
    const Game *g = gameAt(game);
    set<int> discs;
    for (size_t i = 0; g && i < g->files.size(); i++)
        discs.insert(g->files[i].disc);
    return max(1, static_cast<int>(discs.size()));
}
int dgame_file_disc(int game, int file) {
    const GameFile *f = fileAt(game, file);
    return f ? f->disc : 0;
}
const char *dgame_file_name(int game, int file) {
    const GameFile *f = fileAt(game, file);
    return f ? f->entry.name.c_str() : "";
}
const char *dgame_file_id(int game, int file) {
    const GameFile *f = fileAt(game, file);
    return f ? f->entry.id.c_str() : "";
}
const char *dgame_kind(int game) {
    static string kind;
    const Game *g = gameAt(game);
    kind.clear();
    bool cue = false, bin = false;
    for (size_t i = 0; g && i < g->files.size(); i++) {
        const string &ext = g->files[i].ext;
        cue = cue || ext == "cue";
        bin = bin || isTrack(ext);
        if (wholeRank(ext) > 0 && kind.empty())
            kind = rarVolume(ext) ? "rar" : ext;
    }
    if (kind.empty())
        kind = cue && bin ? "cue/bin" : "bin";
    for (char &c : kind)
        c = static_cast<char>(toupper(static_cast<unsigned char>(c)));
    return kind.c_str();
}
int dgame_disc_file(int game) {
    static const regex track(R"re((track|faixa)[\s._-]*([0-9]+))re", regex::icase);
    const Game *g = gameAt(game);
    int first = -1, lowest = 0;
    for (size_t i = 0; g && i < g->files.size() && g->files[i].disc == g->files[0].disc; i++) { // (they are by disc)
        const GameFile &f = g->files[i];
        smatch m;
        if (wholeRank(f.ext) > 0 || f.ext == "ecm")
            return -1;
        if (!isTrack(f.ext))
            continue;
        const int number = regex_search(f.entry.name, m, track) ? atoi(m[2].str().c_str()) : 0;
        if (first < 0 || number < lowest) {
            first = static_cast<int>(i);
            lowest = number;
        }
    }
    return first;
}
int dgame_packed(int game) {
    const Game *g = gameAt(game);
    return g && any_of(g->files.begin(), g->files.end(), [](const GameFile &f) { return wholeRank(f.ext) > 2; });
}
int dgames_problems(void) {
    return static_cast<int>(problems.size());
}
const char *dgames_problem(int i) {
    return i >= 0 && i < static_cast<int>(problems.size()) ? problems[i].c_str() : "";
}

// one file a line: title, disc, name, id, key - the names have no tabs (plainText)
int dgames_save(const char *path) {
    ofstream out(path, ios::binary | ios::trunc);
    out << "#\t" << listName << "\n";
    for (const Game &g : games)
        for (const GameFile &f : g.files)
            out << g.title << "\t" << f.disc << "\t" << f.entry.name << "\t" << f.entry.id << "\t" << f.entry.key
                << "\n";
    out.close();
    return out.good() ? 1 : 0;
}

int dgames_load(const char *path) {
    ifstream in(path, ios::binary);
    string line;
    if (!in || !getline(in, line) || line.compare(0, 2, "#\t") != 0)
        return 0;
    listName = line.substr(2);
    games.clear();
    problems.clear();
    while (getline(in, line)) {
        const vector<string> f = fields(line);
        if (f.size() != 5 || f[0].empty() || !isId(f[3]))
            continue;
        GameFile file;
        file.entry.name = f[2];
        file.entry.id = f[3];
        file.entry.key = f[4];
        file.ext = extensionOf(f[2]);
        file.disc = atoi(f[1].c_str());
        if (games.empty() || games.back().title != f[0]) {
            games.push_back(Game());
            games.back().title = f[0];
        }
        games.back().files.push_back(file);
    }
    return 1;
}

void dgame_url(int game, int file, int confirmed, char *url, int size) {
    const GameFile *f = fileAt(game, file);
    copyOut(f ? fileUrl(f->entry, confirmed != 0) : "", url, size);
}

void dgame_folder_name(const char *title, char *out, int size) {
    string name;
    for (const char *p = title; *p; p++) {
        if (static_cast<unsigned char>(*p) < 32 || strchr("<>\"/\\|?*", *p) != nullptr)
            continue;
        name += *p == ':' ? string(" -") : string(1, *p);
    }
    name = trim(name);
    while (!name.empty() && (name.back() == '.' || name.back() == ' '))
        name.pop_back();
    copyOut(name.empty() ? "Game" : name, out, size);
}

} // extern "C"
