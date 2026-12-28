/*
 * drive.cpp - see drive.h. (C) Cobain Lee. License: GPL-3.0-or-later.
 */
#include "drive.h"
#include "drivetree.hpp"

#include <algorithm>
#include <cctype>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <fstream>
#include <set>
#include <sstream>

using namespace std;

namespace drive {
map<int, Folder> folders;

string lower(string s) {
    for (char &c : s)
        c = static_cast<char>(tolower(static_cast<unsigned char>(c)));
    return s;
}
string trim(const string &s) {
    const size_t a = s.find_first_not_of(" \t\r\n");
    return a == string::npos ? "" : s.substr(a, s.find_last_not_of(" \t\r\n") - a + 1);
}
void copyOut(const string &s, char *out, int size) {
    snprintf(out, static_cast<size_t>(size), "%s", s.c_str());
}
bool idChar(char c) {
    return isalnum(static_cast<unsigned char>(c)) != 0 || c == '-' || c == '_';
}
// the id at `from`, "" when what is there is too short for one
string idAt(const string &text, size_t from) {
    size_t to = from;
    while (to < text.size() && idChar(text[to]))
        to++;
    return to - from >= 10 ? text.substr(from, to - from) : "";
}
bool isId(const string &s) {
    return !s.empty() && idAt(s, 0) == s;
}
string extensionOf(const string &name) {
    const size_t dot = name.rfind('.');
    return dot == string::npos || dot == 0 ? "" : lower(name.substr(dot + 1));
}
vector<string> fields(const string &line) {
    vector<string> f;
    for (size_t start = 0;;) {
        const size_t tab = line.find('\t', start);
        f.push_back(line.substr(start, tab == string::npos ? string::npos : tab - start));
        if (tab == string::npos)
            return f;
        start = tab + 1;
    }
}
string fileUrl(const Entry &e, bool confirmed) {
    return "https://drive.usercontent.google.com/download?id=" + e.id + "&export=download" + (confirmed ? "&confirm=t" : "") +
           (e.key.empty() ? "" : "&resourcekey=" + e.key);
}
} // namespace drive

using namespace drive;

namespace {
const size_t MaxFolders = 1000; // each one is a page to fetch
const int MaxDepth = 4;

struct Pending {
    Entry folder;
    int depth;
    int parent;
};
deque<Pending> pending;
set<string> seen;
map<int, Pending> asked; // given out by drive_next(), not fed yet
vector<Entry> subfolders;
vector<string> links; // theirs
string mainName;
int lastNumber;
bool deeper;
size_t skippedFolders;

string queryValue(const string &url, const string &name) {
    for (const char *lead : {"?", "&"}) {
        const size_t at = url.find(lead + name + "=");
        if (at == string::npos)
            continue;
        const size_t from = at + name.size() + 2;
        size_t to = from;
        while (to < url.size() && idChar(url[to]))
            to++;
        return url.substr(from, to - from);
    }
    return "";
}
bool isDriveUrl(const string &url) {
    const string u = lower(url);
    return u.compare(0, 25, "https://drive.google.com/") == 0 || u.compare(0, 24, "http://drive.google.com/") == 0;
}
bool folderLink(const string &url, Entry &folder) {
    folder.id.clear();
    if (!isDriveUrl(url))
        return false;
    const size_t at = url.find("/folders/");
    if (at != string::npos)
        folder.id = idAt(url, at + 9);
    else if (url.find("folderview?") != string::npos || url.find("/open?") != string::npos)
        folder.id = idAt(queryValue(url, "id"), 0);
    folder.key = queryValue(url, "resourcekey");
    folder.folder = true;
    return !folder.id.empty();
}

void appendUtf8(string &out, unsigned long c) {
    if (c < 0x80) {
        out += static_cast<char>(c);
    } else if (c < 0x800) {
        out += static_cast<char>(0xC0 | (c >> 6));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        out += static_cast<char>(0xE0 | (c >> 12));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    } else if (c < 0x110000) {
        out += static_cast<char>(0xF0 | (c >> 18));
        out += static_cast<char>(0x80 | ((c >> 12) & 0x3F));
        out += static_cast<char>(0x80 | ((c >> 6) & 0x3F));
        out += static_cast<char>(0x80 | (c & 0x3F));
    }
}
// HTML text as one line of plain text
string plainText(const string &html) {
    static const map<string, string> named{{"amp", "&"},   {"lt", "<"},   {"gt", ">"},
                                           {"quot", "\""}, {"apos", "'"}, {"nbsp", " "}};
    string out;
    for (size_t i = 0; i < html.size(); i++) {
        const size_t semi = html[i] == '&' ? html.find(';', i) : string::npos;
        if (semi != string::npos && semi - i <= 10) {
            const string entity = html.substr(i + 1, semi - i - 1);
            const auto it = named.find(entity);
            if (it != named.end()) {
                out += it->second;
                i = semi;
                continue;
            }
            if (entity.size() > 1 && entity[0] == '#') {
                const bool hex = entity[1] == 'x' || entity[1] == 'X';
                const unsigned long code = strtoul(entity.c_str() + (hex ? 2 : 1), nullptr, hex ? 16 : 10);
                if (code > 0) {
                    appendUtf8(out, code);
                    i = semi;
                    continue;
                }
            }
        }
        out += html[i];
    }
    for (char &c : out)
        if (static_cast<unsigned char>(c) < 32)
            c = ' ';
    return trim(out);
}
string between(const string &text, const string &open, const string &close, size_t from, size_t end) {
    const size_t at = text.find(open, from);
    if (at == string::npos || at >= end)
        return "";
    const size_t start = at + open.size(), stop = text.find(close, start);
    return stop == string::npos || stop > end ? "" : text.substr(start, stop - start);
}
bool readFile(const string &path, string &text) {
    ifstream in(path, ios::binary);
    if (!in)
        return false;
    stringstream s;
    s << in.rdbuf();
    text = s.str();
    return true;
}

string linkOf(const Entry &folder) {
    return "https://drive.google.com/drive/folders/" + folder.id + (folder.key.empty() ? "" : "?resourcekey=" + folder.key);
}
} // namespace

extern "C" {

int drive_clean_link(const char *text, char *link, int size) {
    string t = trim(text);
    if (t.compare(0, 3, "\xEF\xBB\xBF") == 0)
        t = trim(t.substr(3)); // Notepad's mark
    if (lower(t).compare(0, 17, "drive.google.com/") == 0)
        t = "https://" + t;
    Entry folder;
    if (!folderLink(t, folder)) {
        // a bare id - not a line of dashes or a long word between the links
        if (t.size() < 20 || !all_of(t.begin(), t.end(), idChar) || none_of(t.begin(), t.end(), [](unsigned char c) { return isdigit(c) != 0; }) ||
            none_of(t.begin(), t.end(), [](unsigned char c) { return isalpha(c) != 0; }))
            return 0;
        folder.id = t;
    }
    copyOut(linkOf(folder), link, size);
    return 1;
}

int drive_same_folder(const char *link, const char *other) {
    Entry a, b;
    return folderLink(link, a) && folderLink(other, b) && a.id == b.id ? 1 : 0;
}

int drive_begin(const char *link, int deep) {
    Entry first;
    pending.clear();
    seen.clear();
    folders.clear();
    asked.clear();
    subfolders.clear();
    links.clear();
    mainName.clear();
    lastNumber = 0;
    skippedFolders = 0;
    deeper = deep != 0;
    if (!folderLink(link, first))
        return 0;
    seen.insert(first.id);
    pending.push_back({first, 0, 0});
    return 1;
}

int drive_next(char *url, int size) {
    if (pending.empty())
        return 0;
    const Pending next = pending.front();
    const Entry &f = next.folder;
    pending.pop_front();
    asked[++lastNumber] = next;
    copyOut("https://drive.google.com/embeddedfolderview?id=" + f.id + (f.key.empty() ? "" : "&resourcekey=" + f.key),
            url, size);
    return lastNumber;
}

int drive_feed(int number, const char *page_file) {
    string html;
    if (asked.count(number) == 0 || !readFile(page_file, html) || html.find("id=\"flip-contents\"") == string::npos)
        return 0;
    const Pending now = asked[number];
    asked.erase(number);
    Folder here;
    here.parent = now.parent;
    here.name = plainText(between(html, "<title>", "</title>", 0, html.size()));
    if (here.name.empty())
        here.name = now.folder.name.empty() ? "Google Drive" : now.folder.name;
    const string mark = "<div class=\"flip-entry\"";
    for (size_t at = html.find(mark); at != string::npos;) {
        const size_t next = html.find(mark, at + mark.size());
        const size_t end = next == string::npos ? html.size() : next;
        const string link = plainText(between(html, "href=\"", "\"", at, end));
        Entry e;
        const size_t file = link.find("/file/d/");
        if (file != string::npos && isDriveUrl(link)) {
            e.id = idAt(link, file + 8);
            e.key = queryValue(link, "resourcekey");
        } else {
            folderLink(link, e); // Google's own documents are neither: left out
        }
        e.name = plainText(between(html, "flip-entry-title\">", "</div>", at, end));
        // a name is a file's name on the stick: never a path
        for (char &c : e.name)
            if (strchr("/\\:*?\"<>|", c) != nullptr)
                c = '_';
        at = next;
        if (e.id.empty() || e.name.empty())
            continue;
        if (!e.folder)
            here.files.push_back(e);
        else if (seen.insert(e.id).second) {
            if (number == 1)
                subfolders.push_back(e);
            if (!deeper || now.depth >= MaxDepth)
                continue;
            if (seen.size() > MaxFolders)
                skippedFolders++;
            else
                pending.push_back({e, now.depth + 1, number});
        }
    }
    if (number == 1) {
        mainName = here.name;
        stable_sort(subfolders.begin(), subfolders.end(), [](const Entry &a, const Entry &b) { return lower(a.name) < lower(b.name); });
        for (const Entry &e : subfolders)
            links.push_back(linkOf(e));
    }
    folders[number] = here;
    return 1;
}

int drive_folders_read(void) {
    return static_cast<int>(folders.size());
}

int drive_folders_skipped(void) {
    return static_cast<int>(skippedFolders);
}

const char *drive_main_name(void) {
    return mainName.c_str();
}
int drive_subfolders(void) {
    return static_cast<int>(subfolders.size());
}
const char *drive_subfolder_name(int i) {
    return i >= 0 && i < drive_subfolders() ? subfolders[static_cast<size_t>(i)].name.c_str() : "";
}
const char *drive_subfolder_link(int i) {
    return i >= 0 && i < drive_subfolders() ? links[static_cast<size_t>(i)].c_str() : "";
}

int drive_answer(const char *path, double *bytes) {
    ifstream in(path, ios::binary);
    string head(65536, '\0');
    in.read(&head[0], static_cast<streamsize>(head.size()));
    head.resize(static_cast<size_t>(in.gcount()));
    *bytes = 0;
    const string start = lower(trim(head.substr(0, 64)));
    if (start.compare(0, 14, "<!doctype html") != 0 && start.compare(0, 5, "<html") != 0)
        return 0;
    if (head.find("id=\"download-form\"") == string::npos)
        return 2;
    // <span class="uc-name-size"><a ...>name</a> (476M)</span>
    const string size = between(head, "class=\"uc-name-size\"", "</span>", 0, head.size());
    const size_t open = size.rfind('(');
    if (open != string::npos) {
        char *unit = nullptr;
        const double n = strtod(size.c_str() + open + 1, &unit);
        *bytes = n * (*unit == 'G' ? 1073741824.0 : *unit == 'M' ? 1048576.0 : *unit == 'K' ? 1024.0 : 1.0);
    }
    return 1;
}

} // extern "C"
