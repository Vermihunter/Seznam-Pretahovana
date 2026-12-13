#pragma once

#include <players/player.hpp>
#include <search/alphabeta/alpha_beta_options.hpp>

namespace pretahovana {

// Searches for the best guaranteed final stone count within the supplied move deadline.
class ScorePlayer final : public IPlayer<> {
public:
    explicit ScorePlayer(AlphaBetaOptions options = {});
    ~ScorePlayer() override;
    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override;
    void reset() override;

private:
    struct State;
    std::unique_ptr<State> state_;
};

} // namespace pretahovana
