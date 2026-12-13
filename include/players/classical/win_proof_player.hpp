#pragma once

#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>

namespace pretahovana {

// Uses vulnerability alpha-beta to choose a fallback, then looks for a forced endgame win.
class WinProofPlayer final : public IPlayer<> {
public:
    explicit WinProofPlayer(AlphaBetaOptions options = {});
    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override;
    void reset() override {
        fallback_.reset();
    }

private:
    AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> fallback_;
    std::uint64_t node_limit_;
};

} // namespace pretahovana
