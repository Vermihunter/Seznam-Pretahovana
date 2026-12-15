#pragma once

#include <players/player.hpp>
#include <search/alphabeta/alpha_beta_options.hpp>
#include <search/alphabeta/move_history.hpp>
#include <search/alphabeta/transposition_table.hpp>

#include <chrono>
#include <cstdint>

namespace pretahovana::detail {

/// One context tracks the budget, counters and move history for a fixed-depth iteration.
template <class Table>
struct SearchContextFor {
    static constexpr std::uint64_t deadline_poll_interval = 64;

    SearchLimits limits;
    Table* table; ///< Borrowed for this iteration. A null pointer disables caching.
    bool periodic_deadline_checks{};
    RootTieBreak root_ties = RootTieBreak::lowest_hole;
    std::uint64_t nodes{};
    std::uint64_t cutoffs{};
    MoveHistory history{};

    /// Decide whether the search may visit another node under its node and time limits.
    bool budget_exhausted() const {
        return nodes >= limits.node_limit || node_deadline_reached();
    }

    /// Check the clock against the search deadline unless the search is untimed.
    bool deadline_reached() const {
        using Clock = std::chrono::steady_clock;
        return limits.deadline != Clock::time_point::max() && Clock::now() >= limits.deadline;
    }

    /// Poll at the configured node interval, or immediately when a root check is requested.
    bool node_deadline_reached(bool at_root = false) const {
        return (at_root || !periodic_deadline_checks || nodes % deadline_poll_interval == 0) &&
               deadline_reached();
    }
};

using SearchContext = SearchContextFor<TranspositionTable>;

} // namespace pretahovana::detail
