#include <protocol/json/game.hpp>

#include <nlohmann/json.hpp>

#include <bitset>
#include <replay/game_history.hpp>
#include <stdexcept>
#include <string>
#include <utility>

namespace pretahovana::replay {
using namespace protocol;

GameHistory load_history(std::istream& input) {
    GameHistory history{};
    nlohmann::json game;
    try {
        game = nlohmann::json::parse(input);
    } catch (const nlohmann::json::exception& e) {
        throw std::invalid_argument(std::string("game JSON: ") + e.what());
    }
    if (!game.contains("moves") || !game["moves"].is_array())
        throw std::invalid_argument("moves: expected a full history array");
    const auto& moves = game.at("moves");
    if (moves.size() < history.opening.size() || moves.size() > 37)
        throw std::invalid_argument("moves: expected four opening stones and at most 33 turns");
    if (!game.contains("ply") || !game["ply"].is_number_integer() || game["ply"] != moves.size())
        throw std::invalid_argument("ply: must match the number of entries in moves");
    try {
        history.you_are = game.at("you_are").get<Side>();
    } catch (const std::exception& e) {
        throw std::invalid_argument(std::string("you_are: ") + e.what());
    }

    std::bitset<37> occupied;
    int opening_x = 0;
    bool client_turn = history.you_are == Side::first;
    for (std::size_t i = 0; i < moves.size(); ++i) {
        try {
            auto move = moves[i].get<Move>();
            if (occupied.test(move.hole))
                throw std::invalid_argument("hole already occupied");
            occupied.set(move.hole);
            if (i < history.opening.size()) {
                if (move.by != MoveAuthor::opening || !move.flipped.empty())
                    throw std::invalid_argument("expected an opening placement without flips");
                opening_x += move.stone == Stone::x;
                history.opening[i] = std::move(move);
                if (i + 1 == history.opening.size() && opening_x != 2)
                    throw std::invalid_argument("opening must contain two stones of each color");
                continue;
            }
            if (move.by != (client_turn ? MoveAuthor::you : MoveAuthor::owl))
                throw std::invalid_argument("by does not match turn order");
            if (move.stone != (client_turn ? Stone::x : Stone::o))
                throw std::invalid_argument("stone does not match author");
            history.moves.push_back(std::move(move));
            client_turn = !client_turn;
        } catch (const std::exception& e) {
            throw std::invalid_argument("moves[" + std::to_string(i) + "]: " + e.what());
        }
    }
    return history;
}
}
