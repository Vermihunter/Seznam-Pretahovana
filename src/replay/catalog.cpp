#include <nlohmann/json.hpp>

#include <algorithm>
#include <ctime>
#include <fstream>
#include <iomanip>
#include <map>
#include <replay/catalog.hpp>
#include <replay/frames.hpp>
#include <sstream>

namespace pretahovana::replay {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

std::vector<fs::path> entries(const fs::path& path) {
    std::vector<fs::path> paths;
    std::error_code ec;
    for (fs::directory_iterator it(path, ec), end; !ec && it != end; it.increment(ec))
        paths.push_back(it->path());
    std::sort(paths.begin(), paths.end());
    return paths;
}

std::string date_time(long long ms) {
    const std::time_t seconds = ms / 1000;
    const auto* utc = std::gmtime(&seconds);
    if (!utc)
        return {};
    std::ostringstream s;
    s << std::put_time(utc, "%Y-%m-%dT%H:%M:%S") << '.' << std::setw(3) << std::setfill('0')
      << ms % 1000;
    return s.str();
}

struct Group {
    Collection info;
    std::map<std::string, CatalogGame> games;

    void summary(const Json& j) {
        if (!j.contains("list"))
            return;
        info.level = j.value("level", 0);
        info.date = j.value("created_at", "").substr(0, 10);
        for (const auto& row : j.at("list")) {
            auto id = row.at("game").get<std::string>();
            games[id] = {id, row.at("you_are"), row.at("status"), row.value("stones", -1), {}, {}};
        }
    }

    void events(std::istream& input) {
        for (std::string line; std::getline(input, line);) {
            auto e = Json::parse(line, nullptr, false);
            if (!e.is_object())
                continue;
            const auto event = e.value("event", "");
            if (event != "game_started" && event != "game_finished")
                continue;
            auto id = e.at("game_id").get<std::string>();
            auto& game = games[id];
            game.id = id;
            if (event == "game_started") {
                game.seat = e.at("you_are");
                game.started = date_time(e.at("timestamp_ms").get<long long>());
                info.level = e.value("level", info.level);
            } else if (game.result.empty()) {
                game.result = e.at("status");
                game.stones = e.at("stones").at("you");
            }
        }
    }

    void read(const fs::path& p) {
        if (p.extension() != ".json" && p.extension() != ".jsonl")
            return;
        std::ifstream input(p);
        if (!input)
            return;
        try {
            if (p.extension() == ".jsonl")
                return events(input);
            const auto j = Json::parse(input);
            if (j.contains("list"))
                return summary(j);
            const auto id = j.at("id").get<std::string>();
            CatalogGame game{id, j.at("you_are"),          j.at("status"), j.at("stones").at("you"),
                             {}, j.value("created_at", "")};
            info.level = j.value("level", info.level);
            if (!games.contains(id))
                games.emplace(id, game);
            // Only advertise histories that the viewer can actually reconstruct.
            input.clear();
            input.seekg(0);
            build_frames(load_history(input));
            games.at(id).history = p;
        } catch (const Json::exception&) {
            // A malformed log must not hide other games in the same run.
        } catch (const std::invalid_argument&) {
            // Keep the result even when the moves are incomplete.
        }
    }

    void append(std::vector<Collection>& out) {
        if (games.empty())
            return;
        for (auto& [id, game] : games)
            info.games.push_back(std::move(game));
        std::stable_sort(info.games.begin(), info.games.end(),
                         [](const auto& a, const auto& b) { return a.started < b.started; });
        if (info.date.empty())
            for (const auto& game : info.games)
                if (!game.started.empty()) {
                    info.date = game.started.substr(0, 10);
                    break;
                }
        out.push_back(std::move(info));
    }
};
}

std::vector<Collection> discover_games(const std::filesystem::path& logs) {
    std::vector<Collection> out;
    std::map<std::string, Group> matches;
    auto paths = entries(logs / "competition");
    for (const auto& p : paths)
        if (p.extension() == ".json")
            matches[p.stem().string()].read(p);
    for (const auto& dir : paths) {
        if (dir.has_extension())
            continue;
        auto& group = matches[dir.filename().string()];
        for (const auto& p : entries(dir))
            group.read(p);
        for (const auto& p : entries(dir / "games"))
            group.read(p);
    }
    for (auto& [id, group] : matches) {
        group.info.competition = true;
        group.info.name = "Match " + id.substr(0, 8);
        group.append(out);
    }
    for (const auto& run : entries(logs / "owl-runs")) {
        for (const auto& player : entries(run)) {
            Group group;
            group.info.name = player.filename().string();
            for (const auto& side : entries(player))
                for (const auto& game : entries(side / "games"))
                    group.read(game);
            group.append(out);
        }
    }
    std::stable_sort(out.begin(), out.end(), [](const auto& a, const auto& b) {
        return a.competition != b.competition ? a.competition > b.competition : a.date > b.date;
    });
    return out;
}
}
