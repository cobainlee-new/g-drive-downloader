// consolegames.cpp - see consolegames.hpp. (C) Cobain Lee. License: GPL-3.0-or-later.
#include "consolegames.hpp"

#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <map>

using namespace std;

namespace {
string lower(string s) {
    for (char &c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
string trim(const string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}

// System/Databases/internal.db is an SQLite file. Only what it takes to read
// two small tables of it: pages, cells and records (sqlite.org/fileformat2.html)
class Sqlite {
public:
    explicit Sqlite(const string &path) {
        ifstream in(path, ios::binary);
        data.assign(istreambuf_iterator<char>(in), istreambuf_iterator<char>());
        if (data.size() < 512 || data.compare(0, 15, "SQLite format 3") != 0)
            return;
        page = at(16) << 8 | at(17);
        if (page == 1)
            page = 65536;
        table(1, [this](long long, const vector<string> &r) {
            if (r.size() >= 4 && r[0] == "table")
                roots[lower(r[1])] = atoi(r[3].c_str());
        });
    }
    template <typename F> void rows(const string &name, F use) {
        const auto it = roots.find(name);
        if (it != roots.end())
            table(it->second, use);
    }

private:
    string data;
    size_t page = 0;
    map<string, int> roots;
    unsigned at(size_t i) const { return i < data.size() ? static_cast<unsigned char>(data[i]) : 0; }
    unsigned long long varint(size_t &i) const {
        unsigned long long v = 0;
        for (int n = 0; n < 8; n++) {
            const unsigned b = at(i++);
            v = v << 7 | (b & 0x7f);
            if (!(b & 0x80))
                return v;
        }
        return v << 8 | at(i++);
    }
    template <typename F> void table(size_t number, F use, int depth = 0) {
        if (page < 512 || number < 1 || number > data.size() / page || depth > 12)
            return;
        const size_t start = (number - 1) * page, head = start + (number == 1 ? 100 : 0);
        const unsigned kind = at(head), cells = at(head + 3) << 8 | at(head + 4);
        if (kind != 5 && kind != 13)
            return;
        for (unsigned n = 0; n < cells && n < page / 4; n++) {
            const size_t slot = head + (kind == 5 ? 12 : 8) + 2 * n;
            size_t i = start + (at(slot) << 8 | at(slot + 1));
            if (kind == 5) {
                table(static_cast<size_t>(at(i)) << 24 | at(i + 1) << 16 | at(i + 2) << 8 | at(i + 3), use, depth + 1);
                continue;
            }
            const unsigned long long size = varint(i);
            const long long rowid = static_cast<long long>(varint(i));
            if (size <= page) // (one that goes on in other pages: no title is that long)
                use(rowid, record(i, static_cast<size_t>(size)));
        }
        if (kind == 5)
            table(static_cast<size_t>(at(head + 8)) << 24 | at(head + 9) << 16 | at(head + 10) << 8 | at(head + 11), use, depth + 1);
    }
    vector<string> record(size_t i, size_t size) const { // every value as text; NULL is ""
        vector<string> values;
        const size_t from = i, headEnd = from + static_cast<size_t>(varint(i));
        size_t body = headEnd;
        while (i < headEnd && headEnd <= from + size) {
            const unsigned long long type = varint(i);
            static const int width[] = {0, 1, 2, 3, 4, 6, 8, 8, 0, 0, 0, 0};
            if (type >= 12) {
                const size_t n = static_cast<size_t>((type - 12) / 2);
                if (body > data.size() || n > size)
                    break;
                values.push_back(data.substr(body, n));
                body += n;
            } else {
                long long v = type == 9 ? 1 : 0;
                for (int k = 0; k < width[type]; k++)
                    v = v << 8 | at(body++);
                values.push_back(type == 0 ? "" : to_string(v));
            }
        }
        return values;
    }
};
} // namespace

vector<ConsoleGame> console_games(const string &root) {
    map<int, ConsoleGame> found;
    map<int, map<int, string>> discs;
    Sqlite db(root + "/System/Databases/internal.db");
    db.rows("game", [&](long long rowid, const vector<string> &r) {
        const int id = r.empty() || r[0].empty() ? static_cast<int>(rowid) : atoi(r[0].c_str());
        if (r.size() > 1 && id >= 1 && id <= 99) {
            found[id].id = id;
            found[id].title = trim(r[1]);
        }
    });
    db.rows("disc", [&](long long, const vector<string> &r) {
        if (r.size() > 2)
            discs[atoi(r[0].c_str())][atoi(r[1].c_str())] = r[2];
    });
    vector<ConsoleGame> games;
    for (auto &g : found) {
        for (const auto &d : discs[g.first])
            g.second.serials.push_back(d.second);
        games.push_back(g.second);
    }
    return games;
}
