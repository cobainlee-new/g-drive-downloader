// drivetree.hpp - what drive.cpp read, for the lists made of it (drivegames.cpp, drivefiles.cpp). (C) Cobain Lee.
#ifndef DRIVETREE_HPP
#define DRIVETREE_HPP
#include <map>
#include <string>
#include <vector>

namespace drive {
struct Entry {
    std::string id, key, name; // key: an old link's resourcekey, "" = none
    bool folder = false;
};
struct Folder {
    std::string name;
    std::vector<Entry> files;
    int parent = 0; // 0: the folder begun with
};
extern std::map<int, Folder> folders; // by the number drive_next() gave

std::string lower(std::string s);
std::string trim(const std::string &s);
std::string extensionOf(const std::string &name); // in small letters, "" = none
bool idChar(char c);
bool isId(const std::string &s);
void copyOut(const std::string &s, char *out, int size);
std::vector<std::string> fields(const std::string &line); // cut at its tabs
std::string fileUrl(const Entry &e, bool confirmed);       // confirmed: past the "too large to scan for viruses" page
// two titles are all but the same when they share a key: the words outside the brackets, in any order or written together
std::vector<std::string> nameKeys(const std::string &title); // (drivefiles.cpp)
} // namespace drive
#endif
