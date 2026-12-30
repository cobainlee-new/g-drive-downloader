/*
 * drivefiles.cpp - the pictures, the memory cards and the overlays of Google Drive folders, see drivelists.h.
 * (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#include "drivelists.h"
#include "drivetree.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <set>

using namespace std;
using namespace drive;

namespace {
struct File {
    Entry entry;
    string title;
    string folder; // the folder it is in, "" for the one chosen itself
};
struct List {
    string name;
    vector<File> files;
} lists[DF_LISTS];

bool wanted(int list, const string &ext) {
    static const set<string> known[DF_LISTS] = {
        {"png", "jpg", "jpeg"}, // the three AutoBleem takes for a cover (its isCoverImageName)
        // a card of 15 blocks as emulators and card readers keep it (card_take() looks at what is in it)
        {"mcd", "mcr", "mc", "srm", "gme", "vmp", "vgs", "mem", "ddf"},
        {"png"}}; // the emulator lists only these
    return known[list].count(ext) > 0;
}
bool isList(int list) {
    return list >= 0 && list < DF_LISTS;
}
void add(int list, const Entry &e, const string &folder) {
    const string ext = extensionOf(e.name);
    if (!wanted(list, ext))
        return;
    File f;
    f.entry = e;
    f.title = trim(e.name.substr(0, e.name.size() - ext.size() - 1));
    if (f.title.empty())
        f.title = e.name;
    f.folder = folder;
    lists[list].files.push_back(f);
}
void sortFiles(int list) {
    stable_sort(lists[list].files.begin(), lists[list].files.end(), [](const File &a, const File &b) {
        const string x = lower(a.title), y = lower(b.title);
        return x != y ? x < y : lower(a.folder) < lower(b.folder);
    });
}
const File *fileAt(int list, int i) {
    return i >= 0 && i < dfiles_count(list) ? &lists[list].files[static_cast<size_t>(i)] : nullptr;
}

// ---- which file is a game's: the words the two names share

// "Final Fantasy VII (USA)": final fantasy 7 usa. A word in brackets counts little, in either name
struct Words {
    map<string, double> weight;
    string joined; // the words outside the brackets, without spaces
};
Words wordsOf(int list, const string &name) {
    static const map<string, string> numbers{{"ii", "2"}, {"iii", "3"}, {"iv", "4"},  {"vi", "6"},
                                             {"vii", "7"}, {"viii", "8"}, {"ix", "9"}};
    static const set<string> small[DF_LISTS] = {
        {"the", "a", "an", "of", "and", "cover", "front", "disc", "cd"},
        {"the", "a", "an", "of", "and", "disc", "cd", "memory", "memcard", "card", "card1", "card2", "save", "saves", "backup"},
        {"the", "a", "an", "of", "and", "disc", "cd", "overlay", "overlays", "bezel", "bezels", "frame", "border"}};
    Words w;
    string word;
    int depth = 0;
    const string s = lower(name) + " ";
    for (size_t i = 0; i < s.size(); i++) {
        const unsigned char c = static_cast<unsigned char>(s[i]);
        if (c == '\'')
            continue; // Tony Hawk's, Tony Hawks
        if (c >= 128 || isalnum(c) != 0) {
            word += s[i];
            continue;
        }
        if (!word.empty()) {
            const auto n = numbers.find(word);
            if (n != numbers.end())
                word = n->second;
            const double value = depth > 0 || small[list].count(word) > 0 ? 0.1 : 1.0;
            w.weight[word] = max(w.weight[word], value);
            if (depth == 0)
                w.joined += word;
            word.clear();
        }
        if (c == '(' || c == '[')
            depth++;
        else if ((c == ')' || c == ']') && depth > 0)
            depth--;
    }
    return w;
}
double likeness(const Words &a, const Words &b) {
    double common = 0, all = 0;
    for (const auto &w : a.weight) {
        all += w.second;
        const auto it = b.weight.find(w.first);
        if (it != b.weight.end())
            common += w.second + it->second;
    }
    for (const auto &w : b.weight)
        all += w.second;
    const double score = all > 0 ? common / all : 0;
    return !a.joined.empty() && a.joined == b.joined ? max(score, 0.95) : score; // "crashbandicoot"
}
string letters(const string &s) { // "SLUS_005.94" and "SLUS-00594" are one serial
    string out;
    for (char c : lower(s))
        if (isalnum(static_cast<unsigned char>(c)) != 0)
            out += c;
    return out;
}
} // namespace

vector<string> drive::nameKeys(const string &title) {
    const Words w = wordsOf(DF_PICTURES, title);
    string words;
    for (const auto &word : w.weight)
        if (word.second == 1.0)
            words += word.first + " ";
    vector<string> keys;
    if (!w.joined.empty())
        keys.push_back(w.joined);
    if (!words.empty())
        keys.push_back(words);
    return keys;
}

extern "C" {

void dfiles_clear(int list) {
    if (isList(list))
        lists[list] = List();
}

void dfiles_make(int list) {
    if (!isList(list))
        return;
    dfiles_clear(list);
    if (folders.count(1) > 0)
        lists[list].name = folders[1].name;
    for (const auto &read : folders)
        for (const Entry &e : read.second.files)
            add(list, e, read.second.parent == 0 ? "" : read.second.name);
    sortFiles(list);
}

int dfiles_count(int list) {
    return isList(list) ? static_cast<int>(lists[list].files.size()) : 0;
}
const char *dfile_title(int list, int i) {
    const File *f = fileAt(list, i);
    return f ? f->title.c_str() : "";
}
const char *dfile_folder(int list, int i) {
    const File *f = fileAt(list, i);
    return f ? f->folder.c_str() : "";
}
const char *dfile_id(int list, int i) {
    const File *f = fileAt(list, i);
    return f ? f->entry.id.c_str() : "";
}

double name_likeness(const char *a, const char *b) {
    return likeness(wordsOf(DF_PICTURES, a), wordsOf(DF_PICTURES, b));
}

int dfile_match(int list, const char *title, const char *serial) {
    if (!isList(list))
        return -1;
    const Words game = wordsOf(list, title);
    const string number = letters(serial);
    int best = -1;
    double most = 0.5; // less than that is another game
    for (int i = 0; i < dfiles_count(list); i++) {
        const File &f = *fileAt(list, i);
        if (number.size() >= 8 && letters(f.title).compare(0, number.size(), number) == 0)
            return i;
        // "Rayman/front.jpg", "Rayman/card1.mcd": the folder may be what names the game
        const double score = max(likeness(game, wordsOf(list, f.title)), f.folder.empty() ? 0 : likeness(game, wordsOf(list, f.folder)));
        if (score > most) {
            most = score;
            best = i;
        }
    }
    return best;
}

// one file a line: its name, folder, id, key - the names have no tabs (drive.cpp's plainText)
int dfiles_save(int list, const char *path) {
    ofstream out(path, ios::binary | ios::trunc);
    if (!isList(list))
        return 0;
    out << "#\t" << lists[list].name << "\n";
    for (const File &f : lists[list].files)
        out << f.entry.name << "\t" << f.folder << "\t" << f.entry.id << "\t" << f.entry.key << "\n";
    out.close();
    return out.good() ? 1 : 0;
}

int dfiles_load(int list, const char *path) {
    ifstream in(path, ios::binary);
    string line;
    if (!isList(list) || !in || !getline(in, line) || line.compare(0, 2, "#\t") != 0)
        return 0;
    dfiles_clear(list);
    lists[list].name = line.substr(2);
    while (getline(in, line)) {
        const vector<string> f = fields(line);
        if (f.size() != 4 || !isId(f[2]) || !all_of(f[3].begin(), f[3].end(), idChar)) // an id is a file's name in RAM
            continue;
        Entry e;
        e.name = f[0];
        e.id = f[2];
        e.key = f[3];
        add(list, e, f[1]);
    }
    sortFiles(list);
    return 1;
}

void dfile_url(int list, int i, char *url, int size) {
    const File *f = fileAt(list, i);
    copyOut(f ? fileUrl(f->entry, true) : "", url, size);
}

} // extern "C"
