#pragma once
#include <filesystem>
#include <string>
#include <vector>

namespace pretahovana::replay {
struct CatalogGame {
    std::string id, seat, result;
    int stones = -1;
    std::filesystem::path history;
    std::string started;
};
struct Collection {
    std::string name, date;
    bool competition = false;
    int level = 0;
    std::vector<CatalogGame> games;
};
std::vector<Collection> discover_games(const std::filesystem::path& logs);
}
