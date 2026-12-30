// drive.cpp on its own: links, listing pages (Google's own markup), the files made into games, the answers.
#include "../drive.h"
#include "../drivelists.h"
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <utility>
#include <vector>
using namespace std;
static int failed, passed;
#define CHECK(x) ((x) ? (void)passed++ : (void)(failed++, printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #x)))
static string page(const string &title, const vector<pair<string, string>> &entries) {
    string h = "<!DOCTYPE html><html><head><title>" + title + "</title></head><div id=\"flip-contents\" class=\"x\">";
    for (auto &e : entries)
        h += "<div class=\"flip-entry\" id=\"entry-1\" tabindex=\"0\"><a href=\"https://" + e.first +
             "\" target=\"_blank\"><div class=\"flip-entry-title\">" + e.second + "</div></a></div>";
    return h + "</div></html>";
}
static void put(const char *path, const string &s) { ofstream(path, ios::binary) << s; }
static int counter;
static pair<string, string> file(const string &name) {
    return {"drive.google.com/file/d/file-id-" + to_string(1000 + counter++) + "/view?usp=drive_web", name};
}
static int now; // the number of the page asked for last
static bool feed(const string &html) { put("t.html", html); return drive_feed(now, "t.html") != 0; }
static int find(const char *title) {
    for (int i = 0; i < dgames_count(); i++) if (!strcmp(dgame_title(i), title)) return i;
    return -1;
}
static const char *Link = "https://drive.google.com/drive/folders/root-folder-0001";
// the file with the number of the disc; "-": it cannot be read there
static string numberFile(const char *title) { const int g = find(title), f = g < 0 ? -1 : dgame_disc_file(g); return f < 0 ? "-" : dgame_file_name(g, f); }
int main() {
    char s[600]; double b;
    CHECK(drive_clean_link(" https://drive.google.com/drive/folders/1AbCdEfGhIjKlMnOpQrStUvWxYz012345?usp=sharing\r\n", s, 600));
    CHECK(!strcmp(s, "https://drive.google.com/drive/folders/1AbCdEfGhIjKlMnOpQrStUvWxYz012345"));
    CHECK(drive_clean_link("\xEF\xBB\xBF" "drive.google.com/drive/u/0/folders/0B_abcdefghijk?resourcekey=0-Ab_c&usp=x", s, 600));
    CHECK(!strcmp(s, "https://drive.google.com/drive/folders/0B_abcdefghijk?resourcekey=0-Ab_c"));
    CHECK(drive_clean_link("1AbCdEfGhIjKlMnOpQrStUvWxYz012345", s, 600));
    CHECK(!drive_clean_link("https://drive.google.com/file/d/1abcdefghijklmn/view", s, 600));
    CHECK(!drive_clean_link("https://drive.google.com.example.org/drive/folders/1abcdefghijklmn", s, 600));
    CHECK(!drive_clean_link("https://drive.google.com/drive/folders/", s, 600));
    CHECK(!drive_clean_link("----------------------------------", s, 600)); CHECK(!drive_clean_link("Minhas_pastas_de_jogos_do_drive", s, 600));
    CHECK(drive_clean_link("https://drive.google.com/drive/folders/1AbCdEfGhIjKlMnOpQrStUvWxYz012345   RPGs", s, 600));

    CHECK(drive_begin(Link, 1));
    CHECK((now = drive_next(s, 600)) && !strcmp(s, "https://drive.google.com/embeddedfolderview?id=root-folder-0001"));
    CHECK(!feed("<html><title>Sign in</title></html>"));
    CHECK(feed(page("Jogos &amp; Cia", {
        {"drive.google.com/drive/folders/sub-folder-0002", "Resident Evil 2"}, {"drive.google.com/drive/folders/sub-folder-0003", "Europe"},
        {"drive.google.com/drive/folders/sub-folder-0004", "Wild Arms"}, {"drive.google.com/drive/folders/root-folder-0001", "loop"},
        {"docs.google.com/document/d/1TFYNzuZJTgNGzGm/edit", "Notes.chd"},
        file("Final Fantasy VII (USA) (Disc 2).chd"), file("Final Fantasy VII (USA) (Disc 1).chd"),
        file("Tekken 3 (USA).cue"), file("Tekken 3 (USA) (Track 1).bin"), file("Tekken 3 (USA) (Track 2).bin"),
        file("Tom &amp; Jerry&#39;s Caf&#xE9;.chd"), file("1942.chd"), file("readme.txt"),
        file("Ridge Racer.zip"), file("Ridge Racer.chd"), file("Ridge Racer.chd"),
        file("Big.part1.rar"), file("Big.part2.rar"), file("../../evil.chd")})));
    CHECK((now = drive_next(s, 600)) && strstr(s, "sub-folder-0002")); CHECK(feed(page("Resident Evil 2", {file("disc1.chd"), file("disc2.chd"), file("cover.png")})));
    CHECK((now = drive_next(s, 600))); CHECK(feed(page("Europe", {file("Tekken 3 (USA).chd"), file("Alone.cue"), file("Spyro.7z")})));
    CHECK((now = drive_next(s, 600))); CHECK(feed(page("Wild Arms", {file("Wild Arms.cue"), file("SCUS_946.08.bin")})));
    CHECK(!(now = drive_next(s, 600)));
    CHECK(drive_folders_read() == 4);
    dgames_make();
    for (int round = 0; round < 2; round++) { // as read, then saved and loaded
        CHECK(!strcmp(dgames_name(), "Jogos & Cia"));
        CHECK(dgames_count() == 11);
        int g = find("Final Fantasy VII (USA)");
        CHECK(g >= 0 && dgame_files(g) == 2 && dgame_discs(g) == 2 && strstr(dgame_file_name(g, 0), "Disc 1"));
        g = find("Tekken 3 (USA)"); CHECK(g >= 0 && dgame_files(g) == 3 && dgame_discs(g) == 1 && !strcmp(dgame_kind(g), "CUE/BIN"));
        g = find("Resident Evil 2"); CHECK(g >= 0 && dgame_files(g) == 2);
        g = find("Wild Arms"); CHECK(g >= 0 && dgame_files(g) == 2);
        g = find("Tekken 3 (USA) (Europe)"); CHECK(g >= 0 && !strcmp(dgame_kind(g), "CHD"));
        g = find("Ridge Racer"); CHECK(g >= 0 && dgame_files(g) == 1 && !dgame_packed(g));
        g = find("Big"); CHECK(g >= 0 && dgame_files(g) == 2 && dgame_packed(g) && !strcmp(dgame_kind(g), "RAR")); CHECK(numberFile("Big") == "-" && numberFile("Tekken 3 (USA) (Europe)") == "-" && dgame_disc_file(-1) == -1 && dgame_disc_file(999) == -1);
        g = find("Spyro"); CHECK(g >= 0 && dgame_packed(g));
        CHECK(find("1942") >= 0);
        CHECK(find("Tom & Jerry's Caf\xC3\xA9") >= 0);
        bool path = false;
        for (int i = 0; i < dgames_count(); i++) for (int f = 0; f < dgame_files(i); f++) path = path || strchr(dgame_file_name(i, f), '/');
        CHECK(!path);
        if (round == 0) { CHECK(dgames_problems() == 2); CHECK(dgames_save("t.list")); CHECK(dgames_load("t.list")); }
    }
    // the user's own way: a folder for each game, .bin + .cue or .img in it; the pages come back in any order
    CHECK(drive_begin(Link, 1)); CHECK((now = drive_next(s, 600)) == 1);
    vector<pair<string, string>> dirs;
    for (const char *n : {"Rayman", "Final Fantasy VII", "Ridge Racer", "Homebrew: Demo", "Empty", "Castlevania - SOTN", "FF 8", "Two cues"})
        dirs.push_back({"drive.google.com/drive/folders/game-folder-" + to_string(100 + dirs.size()), n});
    CHECK(feed(page("PSC", dirs)));
    vector<int> numbers; while ((now = drive_next(s, 600))) numbers.push_back(now);
    CHECK(numbers.size() == 8);
    vector<pair<string, string>> tracks = {file("Ridge Racer (USA).cue")};
    for (int i = 1; i <= 13; i++) tracks.push_back(file("Ridge Racer (USA) (Track " + to_string(i) + ").bin"));
    const vector<string> own = {
        page("Rayman", {file("SLUS_000.05.bin"), file("rayman-usa.cue"), file("cover.jpg"), file("Leia-me.txt")}),
        page("Final Fantasy VII", {file("FF7 CD3.cue"), file("FF7 CD1.bin"), file("FF7 CD1.cue"), file("FF7 CD2.bin"), file("FF7 CD2.cue"), file("FF7 CD3.bin")}),
        page("Ridge Racer", tracks), page("Homebrew: Demo", {file("demo.img")}), page("Empty", {}),
        page("Castlevania - SOTN", {file("CV.IMG"), file("CV.CCD"), file("CV.SUB"), file("CV.CUE")}),
        page("FF 8", {file("d1 (Disc 1).cue"), file("other name (Disc 1).bin"), file("d2 (Disc 2).cue"), file("b (Disc 2).bin")}),
        page("Two cues", {file("a.cue"), file("a.bin"), file("b.cue"), file("b.bin")})};
    for (int i = 7; i >= 0; i--) { now = numbers[i]; CHECK(feed(own[i])); }
    CHECK(!drive_next(s, 600)); dgames_make();
    CHECK(dgames_count() == 7);
    int g = find("Rayman"); CHECK(g >= 0 && dgame_files(g) == 2 && !strcmp(dgame_kind(g), "CUE/BIN") && dgame_discs(g) == 1);
    g = find("Final Fantasy VII"); CHECK(g >= 0 && dgame_files(g) == 6 && dgame_discs(g) == 3 && strstr(dgame_file_name(g, 0), "CD1") && strstr(dgame_file_name(g, 5), "CD3"));
    CHECK(numberFile("Final Fantasy VII") == "FF7 CD1.bin"); CHECK(numberFile("Ridge Racer") == "Ridge Racer (USA) (Track 1).bin"); CHECK(numberFile("Rayman") == "SLUS_000.05.bin");
    CHECK(numberFile("Homebrew: Demo") == "demo.img"); CHECK(numberFile("Castlevania - SOTN") == "CV.IMG"); CHECK(numberFile("FF 8") == "other name (Disc 1).bin"); CHECK(numberFile("Two cues") == "a.bin");
    g = find("Ridge Racer"); CHECK(g >= 0 && dgame_files(g) == 14 && dgame_discs(g) == 1);
    g = find("Homebrew: Demo"); CHECK(g >= 0 && dgame_files(g) == 1); dgame_folder_name(dgame_title(g), s, 600); CHECK(!strcmp(s, "Homebrew - Demo"));
    g = find("Castlevania - SOTN"); CHECK(g >= 0 && dgame_files(g) == 4);
    g = find("FF 8"); CHECK(g >= 0 && dgame_files(g) == 4 && dgame_discs(g) == 2);
    g = find("Two cues"); CHECK(g >= 0 && dgame_files(g) == 4);
    // a folder for each disc
    CHECK(drive_begin(Link, 1)); CHECK((now = drive_next(s, 600)) == 1);
    dirs.clear();
    const string re2 = "Resident Evil 2 - Dual Shock Ver. (USA)";
    for (const string &n : {re2 + " (Disc 2)", re2 + " (Disc 1)", string("Img Game (Disc 1)"), string("Img Game (Disc 2)"),
                            string("Same (Disc 1)"), string("Same (Disc 2)"), string("Alone (USA) (Disc 1)"),
                            string("RE2 (Disc 1) (Leon)"), string("RE2 (Disc 2) (Claire)"),
                            string("Rev (Disc 1)"), string("Rev (Disc 2)"), string("Rev (Disc 1) (Rev 1)"), string("Rev (Disc 2) (Rev 1)"),
                            string("Hole (Disc 1)"), string("Hole (Disc 2)")})
        dirs.push_back({"drive.google.com/drive/folders/disc-folder-" + to_string(100 + dirs.size()), n});
    CHECK(feed(page("PSC", dirs)));
    for (size_t i = 0; i < dirs.size(); i++) {
        const string &n = dirs[i].second;
        CHECK((now = drive_next(s, 600)));
        CHECK(feed(page(n, n == "Hole (Disc 2)" ? vector<pair<string, string>>{file("notes.txt")}
                         : n.compare(0, 3, "Img") == 0 ? vector<pair<string, string>>{file(n + ".img")}
                         : n.compare(0, 4, "Same") == 0 ? vector<pair<string, string>>{file("game.cue"), file("Game.bin")}
                         : vector<pair<string, string>>{file(n + ".bin"), file(n + ".cue")})));
    }
    dgames_make();
    for (int round = 0; round < 2; round++) {
        CHECK(dgames_count() == 8);
        g = find(re2.c_str()); CHECK(g >= 0 && dgame_files(g) == 4 && dgame_discs(g) == 2 && strstr(dgame_file_name(g, 0), "(Disc 1)") && dgame_file_disc(g, 3) == 2);
        g = find("Img Game"); CHECK(g >= 0 && dgame_files(g) == 2 && dgame_discs(g) == 2);
        g = find("Same"); CHECK(g >= 0 && dgame_files(g) == 4 && !strcmp(dgame_file_name(g, 0), "Disc 1 - game.cue") && !strcmp(dgame_file_name(g, 3), "Disc 2 - Game.bin")); CHECK(numberFile("Same") == "Disc 1 - Game.bin" && numberFile("Img Game") == "Img Game (Disc 1).img");
        g = find("Alone (USA) (Disc 1)"); CHECK(g >= 0 && dgame_discs(g) == 1);
        g = find("RE2"); CHECK(g >= 0 && dgame_discs(g) == 2);
        g = find("Rev"); CHECK(g >= 0 && dgame_discs(g) == 2 && dgame_files(g) == 4);
        g = find("Rev (Rev 1)"); CHECK(g >= 0 && dgame_discs(g) == 2 && dgame_files(g) == 4);
        CHECK(find("Hole (Disc 1)") >= 0);
        if (round == 0) { CHECK(dgames_save("t2.list")); CHECK(dgames_load("t2.list")); remove("t2.list"); }
    }
    // the main folder alone, for Settings: the folders directly in it, by name
    CHECK(!drive_begin("https://example.org/", 0)); CHECK(!drive_next(s, 600));
    CHECK(drive_begin("https://drive.google.com/drive/folders/root-folder-0001?resourcekey=0-ab", 0));
    CHECK((now = drive_next(s, 600)) == 1 && strstr(s, "id=root-folder-0001&resourcekey=0-ab"));
    CHECK(feed(page("My &amp; PSC", {{"drive.google.com/drive/folders/main-memory-01", "Memory Cards"}, {"drive.google.com/drive/folders/main-games-001?resourcekey=0-k", "games"},
        {"drive.google.com/drive/folders/main-covers-01", "Covers"}, {"drive.google.com/drive/folders/main-covers-01", "Covers"}, {"drive.google.com/drive/folders/root-folder-0001", "loop"}, file("Loose.chd")})));
    CHECK(!drive_next(s, 600)); CHECK(!strcmp(drive_main_name(), "My & PSC")); CHECK(drive_subfolders() == 3);
    CHECK(!strcmp(drive_subfolder_name(0), "Covers") && !strcmp(drive_subfolder_name(1), "games") && !strcmp(drive_subfolder_name(2), "Memory Cards"));
    CHECK(!strcmp(drive_subfolder_link(1), "https://drive.google.com/drive/folders/main-games-001?resourcekey=0-k")); CHECK(!*drive_subfolder_link(3) && !*drive_subfolder_name(-1));
    CHECK(drive_same_folder(drive_subfolder_link(1), "https://drive.google.com/drive/folders/main-games-001") && !drive_same_folder(drive_subfolder_link(1), drive_subfolder_link(0)) && !drive_same_folder("", ""));
    CHECK(dgames_count() == 8); dgames_clear(); CHECK(dgames_count() == 0 && !*dgames_name()); // reading another folder leaves the list
    CHECK(dgames_load("t.list"));
    dgame_url(find("Spyro"), 0, 0, s, 600); CHECK(!strstr(s, "confirm=t"));
    dgame_url(find("Spyro"), 0, 1, s, 600); CHECK(strstr(s, "&confirm=t"));

    put("t.bin", "MComprHD..."); CHECK(drive_answer("t.bin", &b) == 0);
    put("t.bin", "<!DOCTYPE html><html><span class=\"uc-name-size\"><a href=\"x\">a (b).chd</a> (476M)</span><form id=\"download-form\">");
    CHECK(drive_answer("t.bin", &b) == 1 && b > 499e6 && b < 500e6);
    put("t.bin", "<!DOCTYPE html><html><title>Google Drive - Quota exceeded</title>"); CHECK(drive_answer("t.bin", &b) == 2);
    dgame_folder_name("Ace Combat 3: Electrosphere?.", s, 600); CHECK(!strcmp(s, "Ace Combat 3 - Electrosphere"));
    remove("t.html"); remove("t.bin"); remove("t.list");
    printf("%d passed, %d failed\n", passed, failed);
    return failed ? 1 : 0;
}
