#include <protocol/json/fields.hpp>
#include <protocol/json/training.hpp>

namespace pretahovana::protocol {

namespace {
// Read a nonnegative count from a named protocol field.
int count_field(const nlohmann::json& object, const char* field) {
    return detail::integer(object.at(field), field);
}

// Read an average that is absent until the server has observations.
std::optional<double> average_field(const nlohmann::json& object, const char* field) {
    const auto& value = object.at(field);
    if (value.is_null()) {
        return std::nullopt;
    }
    if (!value.is_number()) {
        throw std::invalid_argument(std::string(field) + " must be a number or null");
    }
    return value.get<double>();
}
} // namespace

// Decode the level statistics from the wire format.
void from_json(const nlohmann::json& j, LevelStatistics& stats) {
    stats.level = detail::integer(j.at("level"), "level", 1, 13);
    j.at("you_are").get_to(stats.you_are);
    stats.games = count_field(j, "games");
    stats.won = count_field(j, "won");
    stats.lost = count_field(j, "lost");
    stats.lost_on_time = count_field(j, "lost_on_time");
    stats.playing = count_field(j, "playing");
    stats.your_moves = count_field(j, "your_moves");
    stats.avg_stones = average_field(j, "avg_stones");
    stats.avg_ms = average_field(j, "avg_ms");
    const auto& max_ms = j.at("max_ms");
    stats.max_ms = max_ms.is_null() ? std::optional<int>{} : detail::integer(max_ms, "max_ms");
}

// Decode the account from the wire format.
void from_json(const nlohmann::json& j, Account& account) {
    j.at("name").get_to(account.name);
    account.games = count_field(j, "games");
    account.max_games = count_field(j, "max_games");
    account.matches = count_field(j, "matches");
    account.max_matches = count_field(j, "max_matches");
    j.at("levels").get_to(account.levels);
}

// Decode the rule hole from the wire format.
void from_json(const nlohmann::json& j, RuleHole& hole) {
    hole.hole = detail::integer(j.at("hole"), "hole", 0, 36);
    hole.q = detail::integer(j.at("q"), "q", -3, 3);
    hole.r = detail::integer(j.at("r"), "r", -3, 3);
    hole.neighbors = detail::holes(j.at("neighbors"), "neighbors");
}

// Decode the rules from the wire format.
void from_json(const nlohmann::json& j, Rules& rules) {
    j.at("holes").get_to(rules.holes);
    if (rules.holes.size() != 37) {
        throw std::invalid_argument("Expected 37 rule holes");
    }
    j.at("numbering").get_to(rules.numbering);
    j.at("move").get_to(rules.move);
    j.at("flip").get_to(rules.flip);
    j.at("end").get_to(rules.end);
    const auto& levels = j.at("levels");
    rules.min_level = count_field(levels, "min");
    rules.max_level = detail::integer(levels.at("max"), "max", rules.min_level);
    rules.match_level = count_field(j, "match_level");
    rules.opening_plies = count_field(j, "opening_plies");
    rules.move_limit_ms = count_field(j, "move_limit_ms");
    rules.move_grace_ms = count_field(j, "move_grace_ms");
}

} // namespace pretahovana::protocol
