#include <core/game/opening.hpp>
#include <players/classical/mcts_player.hpp>

#include <chrono>
#include <cmath>
#include <iostream>

int main() {
    using namespace pretahovana;
    const auto opening = generate_opening(42);
    MctsPlayer<> player({.uct_exploration = std::sqrt(2.0),
                         .simulation_limit = 10'000,
                         .seed = 42,
                         .rollout = RolloutStrategy::capture_gain});
    const auto result = player.choose_move(opening.board, Side::first, {});
    const auto& stats = result.mcts.value();
    const std::chrono::duration<double> elapsed = result.elapsed;
    std::cout << stats.completed_simulations << " simulations, " << stats.tree_nodes
              << " nodes, move " << int(result.move.value().hole) << ", "
              << stats.completed_simulations / elapsed.count() << " simulations/s\n";
}
