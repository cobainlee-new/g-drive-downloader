// consolegames.hpp - the PlayStation Classic's own 20 games, as AutoBleem knows them. (C) Cobain Lee. License: GPL-3.0-or-later.
#ifndef CONSOLEGAMES_HPP
#define CONSOLEGAMES_HPP
#include <string>
#include <vector>

struct ConsoleGame {
    int id = 0; // its folder's name in /gaadata, and in Games/!SaveStates
    std::string title;
    std::vector<std::string> serials; // by disc: "SCUS-94163". The first is the name of its files in /gaadata/<id>
};
// from System/Databases/internal.db, AutoBleem's copy of the console's own list; empty when that cannot be read
std::vector<ConsoleGame> console_games(const std::string &root);
#endif
