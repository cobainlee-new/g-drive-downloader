// disc.cpp on its own, with AutoBleem's own reader as the judge: images of every kind, whole and cut, and those named on the
// command line. AutoBleem's sources: autobleem-core/lib_ableem (serial_scanner.cpp, iso_directory.cpp)
#include "../disc.h"
#include "ableem/engine/serial_scanner.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <map>
#include <string>
#include <vector>
using namespace std;
static int failed, passed;
#define CHECK(x) ((x) ? (void)passed++ : (void)(failed++, printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #x)))

typedef vector<pair<string, int>> Dir; // names; the number: the sector of a folder, 0 for a file
static string entry(const string &name, int at, bool folder) {
    string e(33, 0);
    e[2] = static_cast<char>(at & 255), e[3] = static_cast<char>(at >> 8 & 255), e[4] = static_cast<char>(at >> 16);
    e[25] = folder ? 2 : 0, e[32] = static_cast<char>(name.size());
    e += name;
    if (e.size() % 2) e += '\0';
    e[0] = static_cast<char>(e.size());
    return e;
}
struct Disc {
    int header, root; // before the data of a sector: 24 (mode 2), 16 (mode 1), 0 (2048 bytes a sector: AutoBleem cannot read it)
    string volume;
    map<int, Dir> dirs;
};
static string image(const Disc &d, int sectors) {
    map<int, string> data;
    string v(2048, 0);
    v.replace(0, 7, string("\1CD001\1", 7)); v.replace(8, 32, string(32, ' ')); v.replace(8, 11, "PLAYSTATION");
    v.replace(40, 32, string(32, ' ')); v.replace(40, d.volume.size(), d.volume); v.replace(156, 34, entry(string(1, 0), d.root, true));
    data[16] = v;
    for (const auto &dir : d.dirs) {
        string s = entry(string(1, 0), dir.first, true) + entry(string(1, 1), d.root, true);
        int at = dir.first;
        for (const auto &e : dir.second) {
            const string one = entry(e.first, e.second ? e.second : 500, e.second != 0);
            if (s.size() + one.size() > 2048) { data[at++] = s; s.clear(); } // an entry never crosses sectors
            s += one;
        }
        data[at] = s;
    }
    const int size = d.header ? 2352 : 2048;
    string all(static_cast<size_t>(size) * sectors, 0);
    for (auto &s : data) {
        s.second.resize(2048);
        if (s.first < sectors) all.replace(static_cast<size_t>(size) * s.first + d.header, 2048, s.second);
    }
    return all;
}
static string judge(const string &path) { return ableem::SerialScanner::readSerial(ableem::IMAGE_BIN, "", path); }
// read as the App does: the first bytes, and more as long as it asks for them. How much it took is in *took
static string bitByBit(const string &all, double *took) {
    char serial[24]; double need = 1; int r = -1;
    for (int i = 0; i < 40 && r < 0; i++) {
        *took = need;
        ofstream("part.bin", ios::binary) << all.substr(0, static_cast<size_t>(need));
        const double before = need;
        r = disc_serial("part.bin", need >= all.size(), serial, sizeof(serial), &need);
        if (r < 0) CHECK(need > before);
    }
    CHECK(r >= 0); CHECK((r == 1) == (serial[0] != 0));
    return serial;
}
static void both(const char *what, const Disc &d, int sectors, const char *want, double most) {
    const string all = image(d, sectors);
    ofstream("d.bin", ios::binary) << all;
    double took, need; char serial[24];
    const string mine = bitByBit(all, &took), his = judge("d.bin");
    disc_serial("d.bin", 1, serial, sizeof(serial), &need);
    if (mine != want || his != want || mine != serial || took > most) { failed++; printf("FAILED %s: %s, whole %s, AutoBleem %s, wanted %s, took %.0f\n", what, mine.c_str(), serial, his.c_str(), want, took); }
    else passed++;
}
int main(int argc, char **argv) {
    const Dir usual{{"SYSTEM.CNF;1", 0}, {"SLUS_005.94;1", 0}, {"DATA", 30}};
    both("usual", {24, 22, "GAME", {{22, usual}, {30, {{"A.BIN;1", 0}}}}}, 400, "SLUS-00594", 60000);
    both("mode 1", {16, 22, "GAME", {{22, usual}, {30, {}}}}, 400, "SLUS-00594", 60000);
    both("2048 a sector", {0, 22, "GAME", {{22, usual}, {30, {}}}}, 400, "", 60000);
    Dir many; for (int i = 0; i < 90; i++) many.push_back({"FILE" + to_string(100 + i) + ".DAT;1", 0});
    many.push_back({"SLES_012.34;1", 0});
    both("a long root", {24, 22, "", {{22, many}}}, 400, "SLES-01234", 70000);
    both("a far root", {24, 200, "", {{200, usual}, {30, {}}}}, 400, "SLUS-00594", 480000);
    both("volume", {24, 22, "SLPS_000.83", {{22, {{"PSX.EXE;1", 0}}}}}, 400, "SLPS-00083", 60000);
    both("the file before the volume", {24, 22, "SLPS_000.83", {{22, usual}}}, 400, "SLUS-00594", 60000);
    both("in a folder", {24, 22, "X", {{22, {{"PSX.EXE;1", 0}, {"BIN", 24}}}, {24, {{"SCPS_100.01;1", 0}}}}}, 400, "SCPS-10001", 60000);
    both("two folders deep", {24, 22, "X", {{22, {{"BIN", 24}}}, {24, {{"MORE", 25}}}, {25, {{"SLPM_860.01;1", 0}}}}}, 400, "SLPM-86001", 62000);
    both("three folders deep", {24, 22, "X", {{22, {{"BIN", 24}}}, {24, {{"MORE", 25}}}, {25, {{"DEEP", 26}}}, {26, {{"SLPM_860.01;1", 0}}}}}, 400, "", 62000);
    both("none", {24, 22, "DEMO", {{22, {{"PSX.EXE;1", 0}, {"SYSTEM.CNF;1", 0}}}}}, 400, "", 60000);
    both("other writings", {24, 22, "", {{22, {{"SCES-00344;1", 0}}}}}, 400, "SCES-00344", 60000);
    both("no point", {24, 22, "", {{22, {{"SLUS_00594;1", 0}}}}}, 400, "SLUS-00594", 60000);
    both("a short disc", {24, 22, "", {{22, usual}, {30, {}}}}, 24, "SLUS-00594", 60000);
    // further than the App reads: none, and no more than DISC_MOST asked for
    double took; char s[24]; double need;
    CHECK(bitByBit(image({24, 600, "", {{600, usual}}}, 700), &took).empty()); CHECK(took <= DISC_MOST);
    // no image at all
    ofstream("x.bin", ios::binary) << string(100000, 'x'); CHECK(disc_serial("x.bin", 0, s, 24, &need) == 0); CHECK(!s[0]);
    ofstream("x.bin", ios::binary) << "x"; CHECK(disc_serial("x.bin", 0, s, 24, &need) == -1 && need > 37632 && need < 40000); CHECK(disc_serial("x.bin", 1, s, 24, &need) == 0);
    CHECK(disc_serial("not-there.bin", 1, s, 24, &need) == 0); CHECK(disc_serial("not-there.bin", 0, s, 24, &need) == -1);
    // bytes at random where the folders are: it ends, and never reads past the end (the sanitizer)
    unsigned seed = 7;
    for (int n = 0; n < 200; n++) {
        string all = image({24, 22, "GAME", {{22, usual}, {30, {{"A", 31}}}, {31, {}}}}, 60);
        for (int k = 0; k < 40; k++) { seed = seed * 1103515245 + 12345; all[(seed >> 8) % (n % 2 ? 2352 * 2 : 2352 * 60) + (n % 2 ? 2352 * 22 : 0)] = static_cast<char>(seed >> 20); }
        ofstream("r.bin", ios::binary) << all; disc_serial("r.bin", n % 3 == 0, s, 24, &need); passed++;
    }
    // the numbers kept
    remove("n.txt"); serials_load("n.txt"); CHECK(!serial_of("a")); CHECK(serials_save()); CHECK(!ifstream("n.txt"));
    serial_note("a", "SLUS-00594"); serial_note("b", ""); CHECK(serials_save()); serials_load("n.txt");
    CHECK(serial_of("a") && !strcmp(serial_of("a"), "SLUS-00594")); CHECK(serial_of("b") && !*serial_of("b")); CHECK(!serial_of("c"));
    serials_clear(); CHECK(!serial_of("a")); CHECK(serials_save()); serials_load("n.txt"); CHECK(!serial_of("a"));
    ofstream("n.txt") << "\nrubbish\n\tx\na\tSCUS-94900\r\n"; serials_load("n.txt"); CHECK(serial_of("a") && !strcmp(serial_of("a"), "SCUS-94900")); CHECK(!serial_of("rubbish"));
    serials_load("/no/such/folder/n.txt"); serial_note("a", "x"); CHECK(!serials_save());
    for (int i = 1; i < argc; i++) { // real ones
        const string his = judge(argv[i]); const int r = disc_serial(argv[i], 0, s, 24, &need);
        printf("%s: %s, AutoBleem %s\n", argv[i], s, his.c_str()); CHECK(r == 1 && his == s);
    }
    printf("%d ok, %d failed", passed, failed);
    return failed != 0;
}
