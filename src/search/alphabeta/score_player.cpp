#include "padded_hex.hpp"
#include <evaluation/evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>
#include <players/classical/score_player.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <vector>

namespace pretahovana {
namespace {
using namespace padded_hex;
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr int cells = CompetitionGeometry::board_size;
constexpr int endgame_empties = 18;

// Count the same material and vulnerable stones as the champion using six shifts.
class VulnerabilityEvaluator final : public IEvaluator<> {
public:
    bool supports_periodic_deadline_checks() const override {
        return true;
    }

private:
    int estimate_for_first(const Board<>& board) const override {
        const auto first = padded(board.first_stones());
        const auto second = padded(board.second_stones());
        const auto open = adjacent(board_mask ^ (first | second));
        return board.score(Side::first) + std::popcount(second & supported_twice(first) & open) -
               std::popcount(first & supported_twice(second) & open);
    }
};

struct Bound {
    Bitboard own{}, enemy{};
    std::uint8_t lower{}, upper = cells;
    Bitboard hint{}; // A placement that proved the current lower bound.
};

struct Interrupted {};

class ScoreProof {
public:
    explicit ScoreProof(std::size_t bytes) : table_(std::bit_floor(bytes / sizeof(Bound))) {}
    void clear() {
        std::fill(table_.begin(), table_.end(), Bound{});
    }

    void improve(const Board<>& board, Side side, SearchLimits limits, SearchResult& result) {
        limits_ = limits;
        nodes_ = 0;
        const auto own = padded(side == Side::first ? board.first_stones() : board.second_stones());
        const auto enemy =
            padded(side == Side::first ? board.second_stones() : board.first_stones());
        const auto empty = board_mask ^ (own | enemy);
        int lower = 0, upper = cells;
        int target = cells / 2 + 1;
        auto move = *result.move;
        try {
            while (lower < upper) {
                Bitboard witness = 0;
                const auto preferred = Bitboard{1} << cell_index(move.hole);
                if (can_secure(own, enemy, empty, target, preferred, &witness)) {
                    // The preferred move is tried first, so a replacement has a strictly better guarantee.
                    for (int h = 0; h < cells; ++h) {
                        if (witness == (Bitboard{1} << cell_index(h))) {
                            move = Move{static_cast<std::uint8_t>(h)};
                            break;
                        }
                    }
                    result.move = move;
                    lower = target;
                } else {
                    upper = target - 1;
                }
                result.forced_win = lower > cells / 2;
                target = (lower + upper + 1) / 2;
            }
            result.exact_score = 2 * lower - cells;
            result.completed_depth = std::popcount(empty);
        } catch (const Interrupted&) {
            // Keep the latest completed proof and its move, or the original fallback.
        }
        result.nodes_visited += nodes_;
    }

private:
    std::vector<Bound> table_;
    SearchLimits limits_;
    std::uint64_t nodes_{};

    Bound* slot(Bitboard own, Bitboard enemy) {
        if (table_.empty())
            return nullptr;
        const auto hash =
            own * 0x9e3779b185ebca87ULL ^ std::rotl(enemy * 0xc2b2ae3d27d4eb4fULL, 23);
        return &table_[(hash ^ (hash >> 31)) & (table_.size() - 1)];
    }

    // Only completed subtrees publish bounds. A root success must produce an actual move.
    bool can_secure(Bitboard own, Bitboard enemy, Bitboard empty, int target,
                    Bitboard preferred = 0, Bitboard* witness = nullptr) {
        if (nodes_ >= limits_.node_limit ||
            ((witness || !(nodes_ & 255)) && Clock::now() >= limits_.deadline))
            throw Interrupted{};
        ++nodes_;
        auto* entry = slot(own, enemy);
        if (!witness) {
            if (entry && entry->own == own && entry->enemy == enemy) {
                if (entry->lower >= target)
                    return true;
                if (entry->upper < target)
                    return false;
                preferred = entry->hint;
            }
            const auto sealed = ~adjacent(empty);
            if (std::popcount(own & sealed) >= target)
                return true;
            if (cells - std::popcount(enemy & sealed) < target)
                return false;
        }
        const auto eligible = enemy & supported_twice(own);
        if (std::has_single_bit(empty)) {
            const int final = std::popcount(own) + 1 +
                              std::popcount(eligible & neighbours[std::countr_zero(empty)]);
            if (witness && final >= target)
                *witness = empty;
            return final >= target;
        }

        // If we need T stones, the opponent refutes this placement by securing 38 - T.
        auto succeeds = [&](Bitboard placement) {
            const auto flips = eligible & neighbours[std::countr_zero(placement)];
            return !can_secure(enemy ^ flips, own | flips | placement, empty ^ placement,
                               cells + 1 - target);
        };
        Bitboard winner = 0;
        if ((preferred & empty) && succeeds(preferred))
            winner = preferred;
        if (!winner) {
            std::array<Bitboard, 7> groups{};
            for (auto choices = empty & ~preferred; choices; choices &= choices - 1) {
                const auto count = std::popcount(eligible & neighbours[std::countr_zero(choices)]);
                groups[count] |= choices & -choices;
            }
            for (auto it = groups.rbegin(); it != groups.rend() && !winner; ++it) {
                for (auto choices = *it; choices; choices &= choices - 1) {
                    const auto placement = choices & -choices;
                    if (succeeds(placement)) {
                        winner = placement;
                        break;
                    }
                }
            }
        }
        if (entry) {
            // Recursion may have replaced this slot with a colliding position.
            if (entry->own != own || entry->enemy != enemy)
                *entry = Bound{own, enemy};
            if (winner && target >= entry->lower) {
                entry->lower = static_cast<std::uint8_t>(target);
                entry->hint = winner;
            } else if (!winner) {
                entry->upper = static_cast<std::uint8_t>(std::min<int>(entry->upper, target - 1));
            }
        }
        if (witness)
            *witness = winner;
        return winner != 0;
    }
};
} // namespace

struct ScorePlayer::State {
    explicit State(AlphaBetaOptions options)
        : search(options), proof(options.table_bytes), node_limit(options.node_limit) {}
    AlphaBetaPlayer<CompetitionGeometry, VulnerabilityEvaluator> search;
    ScoreProof proof;
    std::uint64_t node_limit;
};

ScorePlayer::ScorePlayer(AlphaBetaOptions options) : state_(std::make_unique<State>(options)) {}
ScorePlayer::~ScorePlayer() = default;
void ScorePlayer::reset() {
    state_->search.reset();
    state_->proof.clear();
}

SearchResult ScorePlayer::choose_move(const Board<>& board, Side side, SearchLimits limits) {
    const int empty = std::popcount(board.legal_moves());
    if (!empty || empty > endgame_empties)
        return state_->search.choose_move(board, side, limits);

    const auto start = Clock::now();
    limits.node_limit = std::min(state_->node_limit, limits.node_limit);
    auto fallback_limits = limits;
    const auto slice = empty >= 17 ? 800ms : 250ms;
    fallback_limits.deadline = std::min(limits.deadline, start + slice);
    auto result = state_->search.choose_move(board, side, fallback_limits);
    if (result.exact_score || result.nodes_visited >= limits.node_limit)
        return result;
    limits.node_limit -= result.nodes_visited;
    limits.reserve_return_time(start);
    if (Clock::now() < limits.deadline)
        state_->proof.improve(board, side, limits, result);
    result.elapsed = Clock::now() - start;
    return result;
}
} // namespace pretahovana
