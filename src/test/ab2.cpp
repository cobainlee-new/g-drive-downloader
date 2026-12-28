// AutoBleem's own reading of a card (its memcard_image.cpp, compiled as it is) as the judge of ours, and the parts on their own.
//   ab2 list <card>            its saves, one a line: name, blocks, a sum of the data
//   ab2 units <cards> <root>   the checks
#include "ableem/engine/memcard_image.h"
#include "../card.h"
#include "../stock.h"
#include <algorithm>
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <memory>
#include <string>
#include <sys/stat.h>
#include <unistd.h>
#include <vector>
using namespace std;
using ableem::MemcardImage;
static int failed, passed;
#define CHECK(x) ((x) ? (void)passed++ : (void)(failed++, printf("  FAILED %s:%d  %s\n", __FILE__, __LINE__, #x)))
static string bytesOf(const string &p) { ifstream in(p, ios::binary); return string((istreambuf_iterator<char>(in)), istreambuf_iterator<char>()); }
static string listOf(const MemcardImage &m) {
    vector<string> lines; string out;
    for (int i = 0; i < 15; i++) if (m.isTop(i)) {
        vector<uint8_t> b(m.exportSize(i)); m.exportGame(i, b.data()); unsigned long sum = 5381;
        for (size_t k = 128; k < b.size(); k++) sum = (sum * 33 + b[k]) & 0xffffffff;
        lines.push_back(m.productCode(i) + m.gameId(i) + " " + to_string(m.gameSlots(i).size()) + " " + to_string(sum) + "\n"); }
    sort(lines.begin(), lines.end()); for (auto &l : lines) out += l; return out;
}
static string listOf(const struct card &c) { MemcardImage m; m.setBytes(c.b); return listOf(m); }
static struct card take(const string &p) { struct card c; const string b = bytesOf(p); CHECK(card_take(&c, (const unsigned char *)b.data(), (long)b.size())); return c; }
static bool sums(const struct card &c) { for (int i = 0; i < 16; i++) { int x = 0; for (int k = 0; k < 128; k++) x ^= c.b[128 * i + k]; if (x) return false; } return true; }
static string title(const struct card &c, int s) { char t[100]; card_title(&c, s, t, sizeof(t)); return t; }
static int find(const char *t) { for (int i = 0; i < stock_count(); i++) if (!strcmp(stock_title(i), t)) return i; return -1; }
int main(int argc, char **argv) {
    if (argc == 3) { MemcardImage m; if (!m.load(argv[2])) return 1; fputs(listOf(m).c_str(), stdout); return 0; }
    const string C = string(argv[2]) + "/", R = argv[3];
    const vector<string> good{"mine-crash.mcd", "drive-crash.mcd", "drive-ff7.mcd", "shared.mcd", "full.mcd", "empty.mcd"};
    // a formatted card is AutoBleem's own template, byte for byte
    { struct card c; card_blank(&c); const string t = bytesOf("/tmp/card1.mcd"); CHECK(t.size() == CARD_SIZE); int d = 0; for (int i = 0; i < CARD_SIZE; i++) d += (unsigned char)t[i] != c.b[i]; if (d) printf("  template: %d bytes differ\n", d); CHECK(d == 0 || d <= 128); }
    for (const string &a : good) {
        const struct card from = take(C + a); MemcardImage mf; mf.setBytes(from.b);
        for (int s = 0; s < 15; s++) {
            CHECK(mf.isFree(s) == (card_slot(&from, s) == SLOT_FREE)); CHECK(mf.isTop(s) == (card_slot(&from, s) == SLOT_SAVE));
            CHECK(mf.iconFrameCount(s) == card_frames(&from, s) || !mf.isTop(s));
            if (mf.isTop(s)) for (int k = 0; k < 3; k++) { uint32_t p[256]; MemcardImage::Pixel q[256]; card_icon(&from, s, k, p); mf.iconPixels(s, k, q); bool same = true; for (int i = 0; i < 256; i++) if (q[i].a ? p[i] != (0xff000000u | q[i].r << 16 | q[i].g << 8 | q[i].b) : p[i] != 0) same = false; CHECK(same); }
            if (mf.isTop(s)) { char n[21]; card_name(&from, s, n); CHECK(mf.productCode(s) + mf.gameId(s) == n + 2); }
        }
        for (const string &b : good) for (int s = 0; s < 15; s++) if (mf.isTop(s)) { // the same copy by both
            struct card to = take(C + b); const struct card was = to; MemcardImage mt; mt.setBytes(to.b);
            vector<uint8_t> buf(mf.exportSize(s)); mf.exportGame(s, buf.data()); mt.importGame(buf.data(), (int)buf.size());
            const int n = card_copy(&from, s, &to); int slots[15];
            CHECK(listOf(to) == listOf(mt)); CHECK((n > 0) == (listOf(was) != listOf(to))); CHECK(n || !memcmp(&was, &to, sizeof(to))); CHECK(sums(to));
            for (int i = 0; i < 15; i++) CHECK(card_slot(&to, i) != SLOT_SAVE || card_chain(&to, i, slots) > 0);
        }
        for (int s = 0; s < 15; s++) if (mf.isUsed(s)) { struct card c = from; MemcardImage m; m.setBytes(c.b); const int f = card_first(&c, s); card_delete(&c, s); m.deleteGame(f); CHECK(listOf(c) == listOf(m)); CHECK(sums(c)); CHECK(card_free(&c) > card_free(&from)); }
        struct card c = from; CHECK(card_compact(&c)); CHECK(listOf(c) == listOf(from)); CHECK(sums(c)); for (int i = 0; i < 15; i++) CHECK((card_slot(&c, i) != SLOT_FREE) == (i < card_used(&from)));
    }
    { const struct card d = take(C + "drive-crash.mcd"); CHECK(title(d, 0) == "CRASH BANDICOOT 99%"); CHECK(title(d, 3) == "Rayman (plain title)"); CHECK(title(d, 2) == "BISLPS-00001JAPAN"); CHECK(card_first(&d, 7) == 3 && card_first(&d, 5) == -1);
      CHECK(title(take(C + "drive-ff7.mcd"), 13) == "FF7 SAVE01 TIME 01:12"); const struct card g = take(C + "drive.gme"); CHECK(title(g, 0) == "TEKKEN 3 ALL"); char k[12]; card_code(&g, 0, k); CHECK(!strcmp(k, "SLUS-00402")); }
    { struct card b = take(C + "broken.mcd"); const struct card was = b; int s[15]; CHECK(card_chain(&b, 0, s) == 0); CHECK(card_chain(&b, 5, s) == 1); CHECK(!card_compact(&b)); CHECK(!card_copy(&b, 0, &b)); CHECK(!memcmp(&b, &was, sizeof(b))); card_delete(&b, 0); CHECK(card_slot(&b, 0) == SLOT_FREE && card_saves(&b) == 1); }
    { struct card c; unsigned char t[200] = {0}; CHECK(!card_take(&c, t, 200)); vector<unsigned char> z(CARD_SIZE); CHECK(!card_take(&c, z.data(), CARD_SIZE)); }
    { unsigned seed = 7; const string s = bytesOf(C + "drive-crash.mcd"); struct card c, o; char t[100], n[21], k[12]; uint32_t p[256]; int sl[15]; // rubbish in the directory: no crash, no loop
      for (int r = 0; r < 3000; r++) { memcpy(c.b, s.data(), CARD_SIZE); for (int i = 0; i < 12; i++) { seed = seed * 1103515245 + 12345; c.b[128 + (seed >> 8) % 1920] = (unsigned char)(i % 2 ? 0x50 + (seed >> 24) % 5 : seed >> 24); }
        o = c; for (int i = 0; i < 15; i++) { card_title(&c, i, t, sizeof(t)); card_name(&c, i, n); card_code(&c, i, k); card_icon(&c, i, 0, p); card_chain(&c, i, sl); card_copy(&c, i, &o); card_delete(&o, i); } card_compact(&c); } passed++; }
    // the stick
    const string safe = R + "/Apps/g-drive-downloader/kept-cards"; CHECK(stock_read(R.c_str(), safe.c_str()) == 9);
    CHECK(!strcmp(stock_title(0), "Old") && !strcmp(stock_title(1), "Shared")); CHECK(stock_users(0) == 0 && stock_users(1) == 2);
    const int crash = find("Crash Bandicoot"), ff = find("Final Fantasy VII"), ray = find("Rayman"), zero = find("Zero Divide"), odd = find("Odd"); CHECK(crash > 0 && ff > 0 && ray > 0 && zero > 0 && odd > 0);
    CHECK(stock_saves(crash) == 1 && stock_saves(ff) == 0 && stock_saves(ray) == 2 && stock_blocks(ray) == 3 && stock_saves(zero) == -1 && stock_saves(odd) == -2); CHECK(!strcmp(stock_shared(ray), "Shared") && !*stock_shared(crash));
    { int console = 0; for (int i = 0; i < stock_count(); i++) if (stock_kind(i) == STOCK_CONSOLE) { console++; printf("  console: %s (%s)\n", stock_title(i), stock_serial(i)); CHECK(*stock_serial(i)); } CHECK(console == 1); }
    CHECK(stock_is_of(crash, "SCUS-94900") && !stock_is_of(crash, "SCUS-94163") && stock_is_of(ray, "x"));
    { struct card c, u; CHECK(stock_load(zero, &c) == 0 && card_used(&c) == 0); CHECK(stock_load(odd, &c) == -1); CHECK(stock_load(crash, &c) == 1); const struct card first = c;
      CHECK(!stock_undo_there(crash)); for (int i = 0; i < 8; i++) { c.b[131000] = (unsigned char)(i + 1); CHECK(stock_save(crash, &c)); }
      CHECK(!system(("[ $(ls '" + safe + "/game - Crash' | wc -l) = 5 ]").c_str())); CHECK(stock_undo(crash, &u) && u.b[131000] == 7);
      CHECK(stock_undo_do(crash) && stock_load(crash, &u) == 1 && u.b[131000] == 7); CHECK(stock_undo_do(crash) && stock_load(crash, &u) == 1 && u.b[131000] == 8); CHECK(stock_save(crash, &first));
      CHECK(stock_save(zero, &c) && stock_saves(zero) == 1); CHECK(stock_save(odd, &c) && stock_saves(odd) == 1 && access((R + "/Games/!SaveStates/Odd/memcards/card1.mcd.damaged").c_str(), F_OK) == 0);
      const struct card g = take(C + "drive.gme"); CHECK(stock_save(ray, &g) && stock_saves(find("Tekken 3")) == 1 && stock_saves(1) == 1);
      mkdir((R + "/Games/!SaveStates/FF7/memcards/card1.mcd.new").c_str(), 0755); CHECK(!stock_save(ff, &g) && errno == EISDIR && stock_saves(ff) == 0); }
    CHECK(!stock_busy()); ofstream(R + "/Games/!SaveStates/memcard-swap.txt") << "x\n"; CHECK(stock_busy());
    ofstream(R + "/System/Databases/internal.db", ios::binary) << bytesOf("/tmp/big.db"); stock_read(R.c_str(), safe.c_str()); CHECK(find("Game number 9") > 0); // a table over many pages
    { string d = bytesOf("/tmp/big.db"); unsigned seed = 3; for (int r = 0; r < 60; r++) { string e = d; for (int i = 0; i < 40; i++) { seed = seed * 1103515245 + 12345; e[(seed >> 4) % (i < 20 ? 3000 : e.size())] = (char)(seed >> 24); } ofstream(R + "/System/Databases/internal.db", ios::binary | ios::trunc) << e; stock_read(R.c_str(), safe.c_str()); } passed++; }
    unlink((R + "/System/Databases/internal.db").c_str()); stock_read(R.c_str(), safe.c_str()); CHECK(find("Console game 9") > 0);
    printf("  units: %d passed, %d failed\n", passed, failed); return failed != 0;
}
