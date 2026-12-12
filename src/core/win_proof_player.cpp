#include <core/position_key.hpp>
#include <core/win_proof_player.hpp>

#include <algorithm>
#include <array>
#include <bit>
#include <chrono>
#include <vector>

namespace pretahovana {
namespace {
using Clock = std::chrono::steady_clock;
using namespace std::chrono_literals;
constexpr int majority = CompetitionGeometry::board_size / 2 + 1;
constexpr int proof_empties = 18;

// An 8-bit row stride lets six shifts find neighbours of every stone at once.
constexpr int cell_index(int hole) {
    const auto [q, r] = CompetitionGeometry::to_axial(hole).value();
    return 8 * (r + 3) + q + 3;
}

constexpr Bitboard padded(Bitboard compact) {
    Bitboard result = 0;
    for (; compact; compact &= compact - 1)
        result |= Bitboard{1} << cell_index(std::countr_zero(compact));
    return result;
}

constexpr Bitboard adjacent(Bitboard stones) {
    return (stones << 8) | (stones >> 8) | (stones << 7) | (stones >> 7) | (stones << 1) | (stones >> 1);
}

constexpr Bitboard board_mask = padded(CompetitionGeometry::valid_cell_mask);
constexpr auto neighbours = [] {
    std::array<Bitboard, 64> masks{};
    for (int h = 0; h < CompetitionGeometry::board_size; ++h)
        masks[cell_index(h)] = padded(CompetitionGeometry::neighbour_masks[h]);
    return masks;
}();
static_assert([] {
    for (int h = 0; h < CompetitionGeometry::board_size; ++h) {
        const int cell = cell_index(h);
        if ((adjacent(Bitboard{1} << cell) & board_mask) != neighbours[cell]) return false;
    }
    return true;
}());

// A neighbour of the new stone can flip if two other friendly stones already touch it.
Bitboard supported_twice(Bitboard stones) {
    const auto east = stones << 1, west = stones >> 1;
    const auto north = stones << 8, south = stones >> 8;
    const auto diagonal = stones << 7, opposite = stones >> 7;
    const auto horizontal = east | west, vertical = north | south;
    return (east & west) | (north & south) | (diagonal & opposite) |
           (horizontal & vertical) | ((horizontal | vertical) & (diagonal | opposite));
}

struct Entry {
    Bitboard own = 0;
    Bitboard opponent = 0;
};
constexpr Bitboard won_bit = Bitboard{1} << 63;
static_assert((board_mask & won_bit) == 0);

struct SearchStopped {};
class WinProof {
public:
    explicit WinProof(SearchLimits limits) : limits_(limits), cache_(1 << 15) {}

    // Exhausting the root proves a loss. Interruption propagates separately.
    std::optional<Move> winning_move(const Board<>& board, Side side) {
        std::array<Bitboard, 7> groups{};
        for (auto moves = board.legal_moves(); moves; moves &= moves - 1) {
            Move move{static_cast<std::uint8_t>(std::countr_zero(moves))};
            groups[std::popcount(board.captures(side, move))] |= Bitboard{1} << move.hole;
        }
        for (auto group = groups.rbegin(); group != groups.rend(); ++group) {
            for (auto moves = *group; moves; moves &= moves - 1) {
                if (Clock::now() >= limits_.deadline) throw SearchStopped{};
                Move move{static_cast<std::uint8_t>(std::countr_zero(moves))};
                auto child = board;
                const auto opponent = child.play_unchecked(side, move);
                const auto key = PositionKey::from(child, opponent);
                if (!wins(padded(key.own), padded(key.opponent), padded(child.legal_moves()))) return move;
            }
        }
        return std::nullopt;
    }

    std::uint64_t nodes = 0;

private:
    using Bucket = std::array<Entry, 2>;
    SearchLimits limits_;
    std::vector<Bucket> cache_; // 1 MiB. Both complete bitboards identify a hit.

    bool wins(Bitboard own, Bitboard opponent, Bitboard empty) {
        if (nodes >= limits_.node_limit || ((nodes & 1023) == 0 && Clock::now() >= limits_.deadline))
            throw SearchStopped{};
        ++nodes;
        if (!empty) return std::popcount(own) >= majority;
        const auto eligible = opponent & supported_twice(own);
        if (std::has_single_bit(empty))
            return std::popcount(own) + 1 + std::popcount(eligible & neighbours[std::countr_zero(empty)]) >= majority;

        const auto hash = (own * 0x9e3779b185ebca87ULL) ^ std::rotl(opponent * 0xc2b2ae3d27d4eb4fULL, 23);
        auto& bucket = cache_[(hash ^ (hash >> 31)) & (cache_.size() - 1)];
        for (const auto& entry : bucket) {
            if ((entry.own & ~won_bit) == own && entry.opponent == opponent) return (entry.own & won_bit) != 0;
        }
        const auto frontier = adjacent(empty);
        if (std::popcount(own & ~frontier) >= majority) return true;
        if (std::popcount(opponent & ~frontier) >= majority) return false;

        std::array<Bitboard, 7> groups{};
        for (auto moves = empty; moves; moves &= moves - 1) {
            const auto flips = eligible & neighbours[std::countr_zero(moves)];
            groups[std::popcount(flips)] |= moves & -moves;
        }
        const auto has_winning_reply = [&] {
            for (auto group = groups.rbegin(); group != groups.rend(); ++group) {
                for (auto moves = *group; moves; moves &= moves - 1) {
                    const auto placement = moves & -moves;
                    const auto flips = eligible & neighbours[std::countr_zero(placement)];
                    if (!wins(opponent ^ flips, own | flips | placement, empty ^ placement)) return true;
                }
            }
            return false;
        };
        const bool won = has_winning_reply();
        auto& [first, second] = bucket;
        // Keep the shallower position when both slots are occupied.
        auto occupied = [](Entry e) { return std::popcount((e.own & ~won_bit) | e.opponent); };
        Entry* replace = &first;
        if (first.own || first.opponent) {
            if (!(second.own || second.opponent) || occupied(second) > occupied(first)) replace = &second;
        }
        *replace = {own | (won ? won_bit : 0), opponent};
        return won;
    }
};
} // namespace

WinProofPlayer::WinProofPlayer(AlphaBetaOptions options)
    : fallback_(options, WeightedEvaluator<>({.material = 1, .vulnerability = 1})), node_limit_(options.node_limit) {}

SearchResult WinProofPlayer::choose_move(const Board<>& board, Side side, SearchLimits limits) {
    const int empty = std::popcount(board.legal_moves());
    if (empty == 0 || empty > proof_empties) return fallback_.choose_move(board, side, limits);

    const auto start = Clock::now();
    auto fallback_limits = limits;
    fallback_limits.deadline = std::min(limits.deadline, start + 250ms);
    auto result = fallback_.choose_move(board, side, fallback_limits);
    limits.node_limit = std::min(limits.node_limit, node_limit_);
    if (result.exact_score || result.nodes_visited >= limits.node_limit || limits.deadline <= Clock::now() + 3ms)
        return result;

    limits.node_limit -= result.nodes_visited;
    if (limits.deadline != Clock::time_point::max()) limits.deadline -= 3ms;
    WinProof proof(limits);
    try {
        const auto winning = proof.winning_move(board, side);
        if (Clock::now() < limits.deadline) {
            result.forced_win = winning.has_value();
            if (winning) result.move = winning;
        }
    } catch (const SearchStopped&) {
        // Only a completed proof can replace the legal fallback.
    }
    result.nodes_visited += proof.nodes;
    result.elapsed = Clock::now() - start;
    return result;
}
} // namespace pretahovana
