// drivefiles.cpp, usbgames.cpp and coversdb.cpp on their own: the list of pictures, the picture like a game's name, the kinds of file.
#include "../drive.h"
#include "../drivelists.h"
#include "../usbgames.h"
#include "../coversdb.h"
#include "../sqlite/sqlite3ab.h"
#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <string>
#include <sys/stat.h>
using namespace std;
static int failed, passed;
#define CHECK(x) ((x) ? (void)passed++ : (void)(failed++, printf("FAILED %s:%d  %s\n", __FILE__, __LINE__, #x)))
static int counter;
static void put(const string &path, const string &s) { ofstream(path, ios::binary) << s; }
static string entry(const string &link, const string &name) {
    return "<div class=\"flip-entry\" id=\"entry-1\"><a href=\"https://drive.google.com/" + link + "\"><div class=\"flip-entry-title\">" + name + "</div></a></div>";
}
static string file(const string &name) { return entry("file/d/file-id-" + to_string(1000 + counter++) + "/view", name); }
static string page(const string &title, const string &entries) { return "<html><title>" + title + "</title><div id=\"flip-contents\">" + entries + "</div></html>"; }
static string match(const char *title, const char *serial = "") { const int i = dfile_match(DF_PICTURES, title, serial); return i < 0 ? "-" : (*dfile_folder(DF_PICTURES, i) ? string(dfile_folder(DF_PICTURES, i)) + "/" : "") + dfile_title(DF_PICTURES, i); }
static int stopAt(int n) { return n < 700; }
static string base(const char *title, const char *serial = "") { const int i = coversdb_match(title, serial); return i < 0 ? "-" : string(coversdb_region(i)) + " " + coversdb_title(i); }
static string told(int i) { return i < 0 ? "-" : string(coversdb_region(i)) + " " + coversdb_title(i); }
static string numbered(const char *serial) { return told(coversdb_by_serial(serial)); }
static string named(const char *title) { return told(coversdb_by_name(title)); }
int main(int, char **argv) {
    char s[1200]; int n, w, h; const string pics = argv[1];
    CHECK(drive_begin("https://drive.google.com/drive/folders/root-folder-0001", 1));
    CHECK((n = drive_next(s, 600)) == 1 && strstr(s, "embeddedfolderview?id=root-folder-0001")); put("t.html", "<html>Sign in</html>"); CHECK(!drive_feed(n, "t.html"));
    put("t.html", page("Capas", file("Crash Bandicoot (USA).png") + file("Crash Bandicoot 2 - Cortex Strikes Back (USA).jpg") + file("Crash Bandicoot - Warped.jpeg") +
        file("final fantasy 7.PNG") + file("Final Fantasy VIII (USA).png") + file("ResidentEvil2.jpg") + file("SLUS_005.94.jpg") + file("Tony Hawks Pro Skater.jpg") + file("Tom &amp; Jerry.png") +
        file("x.gif") + file("x.webp") + file("Crash Bandicoot.bin") + file(".png") + file("../../evil.png") + entry("drive/folders/sub-folder-0002", "Rayman (USA)")));
    CHECK(drive_feed(n, "t.html")); CHECK((n = drive_next(s, 600)) == 2);
    put("t.html", page("Rayman (USA)", file("front.jpg") + file("rayman.cue"))); CHECK(drive_feed(n, "t.html")); CHECK(!drive_next(s, 600)); dfiles_make(DF_PICTURES);
    for (int round = 0; round < 2; round++) { // as read, then as kept in last-list.txt
        CHECK(dfiles_count(DF_PICTURES) == 11);
        CHECK(match("Crash Bandicoot") == "Crash Bandicoot (USA)"); CHECK(match("Crash Bandicoot: Warped") == "Crash Bandicoot - Warped");
        CHECK(match("Crash Bandicoot 2: Cortex Strikes Back") == "Crash Bandicoot 2 - Cortex Strikes Back (USA)");
        CHECK(match("Final Fantasy VII") == "final fantasy 7"); CHECK(match("Final Fantasy VIII") == "Final Fantasy VIII (USA)");
        CHECK(match("Resident Evil 2") == "ResidentEvil2"); CHECK(match("Tony Hawk's Pro Skater") == "Tony Hawks Pro Skater");
        CHECK(match("Rayman") == "Rayman (USA)/front"); CHECK(match("Metal Gear Solid", "SLUS-00594") == "SLUS_005.94"); CHECK(match("Gran Turismo") == "-"); CHECK(match("") == "-");
        for (int i = 0; i < dfiles_count(DF_PICTURES); i++) CHECK(!strchr(dfile_title(DF_PICTURES, i), '/') && !strchr(dfile_id(DF_PICTURES, i), '/'));
        CHECK(dfiles_save(DF_PICTURES, "list.txt")); dfiles_clear(DF_PICTURES); CHECK(dfiles_count(DF_PICTURES) == 0 && dfiles_count(DF_CARDS) == 0); CHECK(dfiles_load(DF_PICTURES, "list.txt"));
    }
    dfile_url(DF_PICTURES, 0, s, 1200); CHECK(strstr(s, "https://drive.usercontent.google.com/download?id=file-id-") == s);
    put("list.txt", "#\tx\na.png\t\t../../etc/passwd\t\nb.png\t\tabcdefghijkl\t\n"); CHECK(dfiles_load(DF_PICTURES, "list.txt") && dfiles_count(DF_PICTURES) == 1); // an id is a file's name in RAM
    CHECK(picture_kind((pics + "/red.png").c_str(), &w, &h) == PICTURE_PNG && w == 500 && h == 500);
    CHECK(picture_kind((pics + "/big.jpg").c_str(), &w, &h) == PICTURE_JPEG && w == 3000 && h == 2000);
    put("k", "GIF89a...................."); CHECK(picture_kind("k", &w, &h) == PICTURE_NONE); put("k", ""); CHECK(picture_kind("k", &w, &h) == PICTURE_NONE);
    put("k", string("\xff\xd8\xff\xe0\x00\x00\xff\xe0\x00\x00", 10)); CHECK(picture_kind("k", &w, &h) == PICTURE_JPEG && w == 0); // no end in it
    for (const char *d : {"G", "G/a", "G/b", "G/c", "G/!x"}) mkdir(d, 0755);
    put("G/a/Game.ini", "[Game]\r\nDiscs=A|@ B||C.chd,Two\r\nTitle=alpha\r\nCached_cover_path=thumb\r\n"); put("G/b/game.ini", "[Game]\nTitle=Beta\n"); put("G/c/Game.ini", "discs=../../x\ntitle=c\n"); put("G/!x/Game.ini", "discs=x\n");
    CHECK(games_read("G") == 1 && games_unscanned() == 2 && !strcmp(game_title(0), "alpha")); CHECK(!game_cover(0, s, 1200));
    char num[24]; // one folder alone, as the list of Games asks
    CHECK(folder_shown("G/a", s, 1200, num, 24) && !s[0] && !num[0]); CHECK(!folder_shown("G/b", s, 1200, num, 24)); CHECK(!folder_shown("G/c", s, 1200, num, 24)); CHECK(!folder_shown("G/none", s, 1200, num, 24));
    CHECK(!game_shown(0, s, 1200)); put("thumb", "x"); CHECK(folder_shown("G/a", s, 1200, num, 24) && !strcmp(s, "thumb")); CHECK(game_shown(0, s, 1200) && !strcmp(s, "thumb") && !game_cover(0, s, 1200));
    put("G/a/A, B|C.chd.jpeg", "old"); CHECK(game_cover(0, s, 1200) && !strcmp(s, "G/a/A, B|C.chd.jpeg"));
    CHECK(game_set_cover(0, (pics + "/green.jpg").c_str(), PICTURE_JPEG) && game_cover(0, s, 1200) && !strcmp(s, "G/a/A, B|C.chd.jpg"));
    CHECK(game_shown(0, s, 1200) && !strcmp(s, "G/a/A, B|C.chd.jpg")); CHECK(folder_shown("G/a", s, 1200, num, 24) && !strcmp(s, "G/a/A, B|C.chd.jpg"));
    CHECK(!console_shown(0, "g", "c", s, 1200, num, 24) && !console_shown(-1, "g", "c", s, 1200, num, 24) && !s[0] && !num[0]);
    CHECK(!game_set_cover(0, "nothing", PICTURE_PNG) && game_cover(0, s, 1200) && !strcmp(s, "G/a/A, B|C.chd.jpg")); CHECK(!game_set_cover(0, "k", PICTURE_NONE)); CHECK(!game_set_cover(9, "k", PICTURE_PNG));
    const string blue = pics + "/default.png"; // no cover
    CHECK(!game_no_cover(0)); CHECK(!game_set_no_cover(0, "nothing") && !game_set_no_cover(0, "k") && game_cover(0, s, 1200)); CHECK(!game_set_no_cover(9, blue.c_str()));
    CHECK(game_set_no_cover(0, blue.c_str()) && game_no_cover(0) && game_shown(0, s, 1200)); CHECK(game_cover(0, s, 1200) && !strcmp(s, "G/a/A, B|C.chd.png"));
    CHECK(picture_kind(s, &w, &h) == PICTURE_PNG && w == 226 && h == 226);
    CHECK(game_set_cover(0, blue.c_str(), PICTURE_PNG) && !game_no_cover(0) && game_shown(0, s, 1200)); // a cover again
    put("G/a/A, B|C.chd.jpeg", "x"); put("G/a/other.jpg", "x"); // the cover deleted: every kind of it, nothing else
    CHECK(game_delete_cover(0) && !game_cover(0, s, 1200) && game_shown(0, s, 1200) && !strcmp(s, "thumb")); CHECK(ifstream("G/a/other.jpg").good() && ifstream("G/a/Game.ini").good());
    CHECK(!game_delete_cover(0) && errno == ENOENT); CHECK(!game_delete_cover(9));
    // the overlays: named as the game's folder, in a folder of their own
    const string frame = pics + "/frame.png";
    CHECK(!game_overlay(0, "Overlays", s, 1200) && !strcmp(s, "Overlays/a.png")); CHECK(!game_overlay(9, "Overlays", s, 1200) && !s[0]);
    CHECK(!game_set_overlay(0, "Overlays", "nothing") && !ifstream("Overlays/a.png").good()); CHECK(!game_set_overlay(9, "Overlays", frame.c_str()) && errno == EINVAL);
    CHECK(game_set_overlay(0, "Overlays", frame.c_str()) && game_overlay(0, "Overlays", s, 1200) && picture_kind(s, &w, &h) == PICTURE_PNG && w == 1280 && h == 720);
    CHECK(!game_set_overlay(0, "Overlays", "nothing") && game_overlay(0, "Overlays", s, 1200)); CHECK(!ifstream("Overlays/a.png.new").good()); CHECK(!game_set_overlay(0, "no/where", frame.c_str()));
    CHECK(game_set_overlay(0, "Overlays", blue.c_str()) && picture_kind("Overlays/a.png", &w, &h) == PICTURE_PNG && w == 226); CHECK(!game_cover(0, s, 1200)); // never a cover
    CHECK(game_delete_overlay(0, "Overlays") && !game_overlay(0, "Overlays", s, 1200)); CHECK(!game_delete_overlay(0, "Overlays") && errno == ENOENT); CHECK(!game_delete_overlay(9, "Overlays"));
    CHECK(dfiles_count(DF_OVERLAYS) == 0); put("list.txt", "#\tx\nCrash Bandicoot overlay.png\t\tabcdefghijkl\t\nZ.jpg\t\tabcdefghijkm\t\nBezel.PNG\tRayman\tabcdefghijkn\t\n");
    CHECK(dfiles_load(DF_OVERLAYS, "list.txt") && dfiles_count(DF_OVERLAYS) == 2 && dfile_match(DF_OVERLAYS, "Crash Bandicoot", "") == 1 && dfile_match(DF_OVERLAYS, "Rayman", "") == 0 && dfile_match(DF_OVERLAYS, "Overlay", "") == -1);
    // the title in Game.ini and in AutoBleem's list of games
    for (const char *d : {"R", "R/System", "R/System/Databases", "R/Games", "R/Games/x (USA)", "R/Games/new", "R/Games/none"}) mkdir(d, 0755);
    const char *x = "R/Games/x (USA)", *list = "R/System/Databases/regional.db"; const string ini = string(x) + "/game.INI";
    auto text = [](const string &p) { ifstream in(p, ios::binary); return string((istreambuf_iterator<char>(in)), istreambuf_iterator<char>()); };
    auto sql = [list](const char *q) { sqlite3 *db = nullptr; sqlite3_stmt *st = nullptr; string out; sqlite3_open(list, &db); sqlite3_prepare_v2(db, q, -1, &st, nullptr);
        while (sqlite3_step(st) == SQLITE_ROW) out += string(reinterpret_cast<const char *>(sqlite3_column_text(st, 0))) + "|"; sqlite3_finalize(st); sqlite3_close(db); return out; };
    const char *titles = "select GAME_TITLE_STRING from GAME order by GAME_ID";
    put(ini, "[Game]\r\nDiscs=a.chd\r\ntitle=Old = one\r\nYear=1999"); put("R/Games/new/Game.ini", "[Game]\nTitle=x\n");
    CHECK(folder_title(x, s, 1200) && !strcmp(s, "Old = one")); CHECK(!folder_title("R/Games/new", s, 1200) && !s[0]); CHECK(!folder_title("R/Games/none", s, 1200) && !folder_title("nowhere", s, 1200));
    CHECK(folder_rename("R", x, "One") == 2 && !ifstream(list).good()); // no list: none is made
    sql("create table GAME (GAME_ID integer primary key, GAME_TITLE_STRING text, PATH text null)"); sql("insert into GAME values (1, 'Old', 'R/Games/X (USA)/'), (2, 'Other', 'R/Games/x (USA) 2/')");
    CHECK(!folder_rename("R", "R/Games/none", "y") && errno == ENOENT); CHECK(!folder_rename("R", x, " \t ") && errno == EINVAL); CHECK(sql(titles) == "Old|Other|");
    CHECK(folder_rename("R", x, " Caf\xC3\xA9 = #1\nMod's ") == 1 && text(ini) == "[Game]\r\nDiscs=a.chd\r\nTitle=Caf\xC3\xA9 = No.1 Mod's\r\nYear=1999"); CHECK(sql(titles) == "Caf\xC3\xA9 = No.1 Mod's|Other|");
    put(ini, "[Game]\nDiscs=a.chd"); CHECK(folder_title(x, s, 1200) && !strcmp(s, "x (USA)")); CHECK(folder_rename("R", x, "Five") == 1 && text(ini) == "[Game]\nDiscs=a.chd\nTitle=Five\n" && sql(titles) == "Five|Other|"); CHECK(!ifstream(ini + ".new").good());
    sql("delete from GAME where GAME_ID=1"); CHECK(folder_rename("R", x, "Six") == 2 && sql(titles) == "Other|"); put(list, "no database, but long enough to be looked at"); CHECK(folder_rename("R", x, "Seven") == 2 && text(ini) == "[Game]\nDiscs=a.chd\nTitle=Seven\n");
    const char *b = argv[2]; // AutoBleem's databases
    CHECK(coversdb_read("G", nullptr) == 0 && coversdb_files() == 0 && coversdb_match("Rayman", "SLUS-00005") == -1 && coversdb_near("x") == 0);
    CHECK(coversdb_read(b, stopAt) == -1 && coversdb_count() == 0); CHECK(coversdb_read(b, nullptr) == 1508 && coversdb_files() == 3);
    for (int i = 1; i < coversdb_count(); i++) CHECK(strcasecmp(coversdb_title(i - 1), coversdb_title(i)) <= 0);
    CHECK(base("Anything", "SCUS-94900") == "USA Crash Bandicoot"); CHECK(base("Anything", "SCUS-94164") == "USA Final Fantasy VII"); CHECK(base("x", "SCES-01237") == "Europe Tekken 3");
    CHECK(base("x", "SLES-12345") == "Europe Suffixed"); CHECK(base("Tekken 3") == "USA Tekken 3"); CHECK(base("Zero Divide", "SLUS-00594") == "Japan Zero Divide");
    CHECK(base("Final Fantasy 7 (USA)") == "USA Final Fantasy VII"); CHECK(base("Gran Turismo") == "-"); CHECK(base("No Picture", "SLUS-99999") == "-");
    // the preview: by the number as AutoBleem's scan, by the name only when it can be no other
    CHECK(numbered("SCUS-94900") == "USA Crash Bandicoot"); CHECK(numbered("scus-94164") == "USA Final Fantasy VII"); CHECK(numbered("SLES-12345") == "Europe Suffixed"); CHECK(numbered("SCES-01237") == "Europe Tekken 3");
    CHECK(numbered("SCUS-9490") == "-"); CHECK(numbered("SLES-1234") == "-"); CHECK(numbered("SLUS-12345") == "-"); CHECK(numbered("") == "-"); CHECK(numbered("SLUS-99999") == "-");
    CHECK(named("Final Fantasy VII (USA)") == "USA Final Fantasy VII"); CHECK(named("final fantasy 7") == "USA Final Fantasy VII"); CHECK(named("FinalFantasy7") == named("Final Fantasy VII")); CHECK(named("Final Fantasy VII (Europe)") == "-");
    CHECK(named("Tekken 3") == "-"); CHECK(named("Tekken 3 (U) [SLUS-00402]") == "USA Tekken 3"); CHECK(named("Tekken 3 (Europe, Australia) (En,Fr)") == "Europe Tekken 3"); CHECK(named("Tekken 3 (USA, Europe)") == "-"); CHECK(named("Tekken 3 (Japan)") == "-");
    CHECK(named("Tekken") == "-"); CHECK(named("Tekken 2") == "-"); CHECK(named("Tekken 3 Special") == "-"); CHECK(named("Final Fantasy VIII") == "-"); CHECK(named("Final Fantasy") == "-");
    CHECK(named("Zero Divide [NTSC-J]") == "Japan Zero Divide"); CHECK(named("Zero Divide (v1.1)") == "Japan Zero Divide"); CHECK(named("Zero Divide (Mod Japan Edition)") == "Japan Zero Divide"); CHECK(named("Crash Bandicoot (PAL)") == "Europe crash bandicoot");
    CHECK(named("") == "-"); CHECK(named("(USA)") == "-"); CHECK(named("No Picture") == "-"); CHECK(named(")))(((") == "-");
    CHECK(string(coversdb_title(coversdb_near("gran turismo"))) == "Homebrew 0000"); CHECK(string(coversdb_title(coversdb_near("zzz"))) == "Zero Divide");
    CHECK(coversdb_extract(coversdb_match("", "SCUS-94900"), "x.jpg") && picture_kind("x.jpg", &w, &h) == PICTURE_JPEG && w == 600);
    CHECK(!coversdb_extract(-1, "y")); CHECK(!coversdb_extract(0, "nowhere/y")); put("G/coversU.db", "no database"); CHECK(coversdb_read("G", nullptr) == 0);
    printf("%d checks passed, %d failed\n", passed, failed);
    return failed != 0;
}
