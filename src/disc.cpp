/*
 * disc.cpp - see disc.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 *
 * The same steps as AutoBleem's (autobleem-core, lib_ableem: cd_image_reader.h, iso_directory.cpp, serial_scanner.cpp), odd
 * ones too: a cover shown here must be the one its scan takes.
 */
#include "disc.h"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <fstream>
#include <map>
#include <set>
#include <string>
#include <vector>

using namespace std;

namespace {
const long long Raw = 2352; // a sector in the image, and the data in it
const int Data = 2048;

struct Need { // thrown: so much of the file is wanted
    long long bytes;
};

class Image {
public:
    explicit Image(const string &bytes) : d(bytes) {}
    // where a sector's data begin, by the mark of an ISO 9660 disc in sector 16; false: it is none
    bool calibrate() {
        for (int at = 0; at < 1000; at += 2)
            if (d.compare(static_cast<size_t>(want(16 * Raw + at, 6)), 6, "\1CD001") == 0) {
                offset = at;
                return true;
            }
        return false;
    }
    void select(long long number) {
        sector = number;
        pos = 0;
    }
    unsigned char get() {
        const unsigned char c = static_cast<unsigned char>(d[static_cast<size_t>(want(sector * Raw + offset + pos, 1))]);
        skip(1);
        return c;
    }
    void skip(int n) {
        pos += n;
        while (pos >= Data) {
            pos -= Data;
            sector++;
        }
    }
    string text(int n) {
        string s;
        for (int i = 0; i < n; i++)
            s += static_cast<char>(get());
        return s.c_str(); // up to a 0
    }
    unsigned dword() {
        unsigned n = 0;
        for (int shift = 0; shift < 32; shift += 8)
            n |= static_cast<unsigned>(get()) << shift;
        return n;
    }
    long long sector = 0;
    int pos = 0;

private:
    long long want(long long at, int n) const {
        if (at + n > static_cast<long long>(d.size()))
            throw Need{((at + n - 1) / Raw + 1) * Raw}; // whole sectors
        return at;
    }
    const string &d;
    int offset = 0;
};

void readDir(Image &in, vector<string> &names, long long at, int levels) {
    if (levels == 0)
        return;
    in.select(at);
    for (int i = 0; i < 200; i++) {
        const long long sector = in.sector;
        const int start = in.pos, length = in.get();
        if (length == 0) {
            const int last = in.pos;
            in.select(sector + 1);
            if (last < Data - 62)
                break;
            continue;
        }
        in.skip(1);
        const unsigned extent = in.dword();
        in.skip(4 + 8 + 7);
        const int flags = in.get();
        in.skip(6);
        const int letters = in.get();
        if (letters >= 2) {
            const string name = in.text(letters);
            names.push_back(name.substr(0, name.find(';')));
            if (flags & 2)
                readDir(in, names, extent, levels - 1);
        }
        in.select(sector);
        in.skip(start + length);
        if (letters == 0)
            break;
    }
}

string trim(const string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// "SLUS_005.94" -> "SLUS-00594"; "" when it is no number of a PlayStation disc
string serialIn(const string &name) {
    static const char *const prefixes[] = {"CPCS", "ESPM", "HPS",  "LPS",  "LSP",  "SCAJ", "SCED", "SCES",
                                           "SCPS", "SCUS", "SIPS", "SLES", "SLKA", "SLPM", "SLPS", "SLUS"};
    string letters, digits;
    const size_t most = !name.empty() && name[0] == 'L' ? 3 : 4;
    for (char c : name) {
        if (isdigit(static_cast<unsigned char>(c)) != 0)
            digits += c;
        else if (digits.empty() && c != '-' && c != '_' && c != '.' && letters.size() < most)
            letters += c;
    }
    for (const char *prefix : prefixes)
        if (letters.compare(0, string(prefix).size(), prefix) == 0)
            return letters + "-" + digits;
    return "";
}

string find(Image &in) {
    if (!in.calibrate())
        return "";
    in.select(16); // what the disc is, and where its first folder is
    in.skip(8 + 32);
    const string volume = serialIn(trim(in.text(32)));
    in.select(16);
    in.skip(8 + 32 + 32 + 86);
    const long long root = in.dword();
    for (int levels = 1; levels < 4; levels++) { // the folders in it only when it says nothing itself
        vector<string> names;
        readDir(in, names, root, levels);
        for (const string &name : names)
            if (!serialIn(name).empty())
                return serialIn(name);
        if (names.empty() || !volume.empty())
            return names.empty() ? "" : volume;
    }
    return "";
}

map<string, string> serials;
string serialsFile;
bool fresh;
} // namespace

extern "C" {

int disc_serial(const char *path, int whole, char *serial, int size, double *need) {
    ifstream in(path, ios::binary);
    string bytes(DISC_MOST, 0);
    in.read(&bytes[0], DISC_MOST);
    bytes.resize(in.gcount() > 0 ? static_cast<size_t>(in.gcount()) : 0);
    serial[0] = 0;
    *need = 0;
    try {
        Image image(bytes);
        snprintf(serial, static_cast<size_t>(size), "%s", find(image).c_str());
    } catch (const Need &more) {
        if (whole || more.bytes > DISC_MOST)
            return 0;
        *need = static_cast<double>(more.bytes);
        return -1;
    }
    return serial[0] != 0;
}

void serials_load(const char *path) {
    ifstream in(path, ios::binary);
    string line;
    serialsFile = path;
    serials.clear();
    fresh = false;
    while (getline(in, line)) {
        const size_t tab = line.find('\t');
        if (tab != string::npos && tab > 0)
            serials[line.substr(0, tab)] = trim(line.substr(tab + 1));
    }
}
int serials_save(void) {
    if (!fresh)
        return 1;
    ofstream out(serialsFile, ios::binary | ios::trunc);
    for (const auto &s : serials)
        out << s.first << "\t" << s.second << "\n";
    out.close();
    fresh = !out.good();
    return out.good() ? 1 : 0;
}
static set<string> refused; // (never saved)
void serial_refuse(const char *id) {
    refused.insert(id);
}
int serial_refused(const char *id) {
    return refused.count(id) > 0;
}
void serials_clear(void) {
    refused.clear();
    fresh = fresh || !serials.empty();
    serials.clear();
}
const char *serial_of(const char *id) {
    const auto it = serials.find(id);
    return it == serials.end() ? nullptr : it->second.c_str();
}
void serial_note(const char *id, const char *serial) {
    const auto it = serials.find(id);
    if (it != serials.end() && it->second == serial)
        return;
    serials[id] = serial;
    fresh = true;
}

} // extern "C"
