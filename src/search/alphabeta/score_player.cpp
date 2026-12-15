#include <core/geometry/padded_hex.hpp>
#include <evaluation/features/stone_margin.hpp>
#include <evaluation/leaf_evaluator.hpp>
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

class StoneMarginEvaluator final : public ILeafEvaluator<> {
public:
    bool supports_periodic_deadline_checks() const override {
        return true;
    }

    std::optional<int> evaluate_leaf(const Board<>& board, Side side, Deadline) const override {
        return stone_margin::estimate_sixteenths(board, side);
    }
};

struct Bound {
    // Each padded mask occupies bits 0..51. Use the high bits of the two words
    // for the proven interval and the index of its witnessing placement.
    Bitboard own : 52 = 0;
    Bitboard lower : 6 = 0;
    Bitboard hint_index : 6 = 0;
    Bitboard empty : 52 = 0;
    Bitboard upper : 6 = cells;
};

static_assert((board_mask >> 52) == 0);
static_assert(sizeof(Bound) == 2 * sizeof(Bitboard));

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

    Bound* slot(Bitboard own, Bitboard empty) {
        if (table_.empty())
            return nullptr;
        const auto hash =
            own * 0x9e3779b185ebca87ULL ^ std::rotl(empty * 0xc2b2ae3d27d4eb4fULL, 23);
        return &table_[(hash ^ (hash >> 31)) & (table_.size() - 1)];
    }

    // Only completed subtrees publish bounds. A root success must produce an actual move.
    bool can_secure(Bitboard own, Bitboard enemy, Bitboard empty, int target,
                    Bitboard preferred = 0, Bitboard* witness = nullptr) {
        if (nodes_ >= limits_.node_limit ||
            ((witness || !(nodes_ & 255)) && Clock::now() >= limits_.deadline))
            throw Interrupted{};
        ++nodes_;
        // Only neighbours of a future placement can change colour. Their own
        // neighbours determine their eligibility to flip. Outside both rings,
        // colours contribute a constant to every continuation of this position.
        const auto fringe = adjacent(empty);
        const auto active = empty | fringe | adjacent(fringe & board_mask);
        const auto active_own = own & active;
        const auto offset = std::popcount(own & ~active);
        const auto local_target = target - offset;
        auto* entry = slot(active_own, empty);
        if (!witness) {
            if (entry && entry->own == active_own && entry->empty == empty) {
                if (static_cast<int>(entry->lower) >= local_target)
                    return true;
                if (static_cast<int>(entry->upper) < local_target)
                    return false;
                preferred = Bitboard{1} << entry->hint_index;
            }
            const auto sealed = ~fringe;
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

        const auto first = empty & -empty;
        const auto other = empty ^ first;
        if (std::has_single_bit(other)) {
            const auto wins_last_pair = [&](Bitboard move, Bitboard reply) {
                const auto flips = eligible & neighbours[std::countr_zero(move)];
                const auto gained = own | flips | move;
                const auto lost =
                    gained & neighbours[std::countr_zero(reply)] & supported_twice(enemy ^ flips);
                return std::popcount(gained) - std::popcount(lost) >= target;
            };
            const auto a = preferred & empty ? preferred : first;
            if (wins_last_pair(a, empty ^ a)) {
                if (witness)
                    *witness = a;
                return true;
            }
            if (wins_last_pair(empty ^ a, a)) {
                if (witness)
                    *witness = empty ^ a;
                return true;
            }
            return false;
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
            // A neighbour with no second empty neighbour becomes permanent
            // on this placement. Give friendly stones sealed this way a bonus.
            const auto exclusive = ~supported_twice(empty);
            std::array<Bitboard, 13> groups{};
            int highest = 0;
            for (auto choices = empty & ~preferred; choices; choices &= choices - 1) {
                const auto near = neighbours[std::countr_zero(choices)];
                const auto flips = near & eligible;
                const auto rank =
                    std::popcount(flips) + std::popcount((own | flips) & near & exclusive);
                highest = std::max(highest, rank);
                groups[rank] |= choices & -choices;
            }
            for (int rank = highest; rank >= 0 && !winner; --rank) {
                for (auto choices = groups[rank]; choices; choices &= choices - 1) {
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
            if (entry->own != active_own || entry->empty != empty)
                *entry = Bound{.own = active_own, .empty = empty};
            if (winner && local_target >= static_cast<int>(entry->lower)) {
                entry->lower = static_cast<std::uint8_t>(local_target);
                entry->hint_index = std::countr_zero(winner);
            } else if (!winner) {
                entry->upper =
                    static_cast<std::uint8_t>(std::min<int>(entry->upper, local_target - 1));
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
    AlphaBetaPlayer<CompetitionGeometry, StoneMarginEvaluator, RootTieBreak::first_searched> search;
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
    // On the frozen positions, typical proof work roughly triples per extra
    // empty hole. Share short budgets only when a proof is within reach.
    std::uint64_t estimated_nodes = 3000;
    for (int holes = 10; holes < empty; ++holes)
        estimated_nodes *= 3;
    const auto estimated_time = std::chrono::nanoseconds(estimated_nodes * 40);
    if (limits.node_limit >= estimated_nodes && limits.deadline >= start + estimated_time) {
        if (limits.deadline != Clock::time_point::max()) {
            const auto fallback_time = (limits.deadline - start) / 3;
            fallback_limits.deadline = std::min(fallback_limits.deadline, start + fallback_time);
        }
        fallback_limits.node_limit = limits.node_limit / 3;
    }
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
