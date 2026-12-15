#include <cli/remote/remote_player_options.hpp>
#include <core/board/board_text.hpp>
#include <core/game/opening.hpp>
#include <core/geometry/hex_symmetry.hpp>
#include <evaluation/features/stone_margin.hpp>

#include <gtest/gtest.h>

#include <limits>
#include <numeric>
#include <random>

namespace pretahovana::cli {
namespace {
auto score_player(int depth) {
    http::ClientConfig client;
    RemotePlayerOptions settings;
    settings.search.max_depth = depth;
    if (!parse_remote_option("--player", "alpha-beta-score", client, settings))
        throw std::logic_error("score player is not registered");
    return player_factory(settings)();
}

TEST(ScorePlayer, LearnedMarginIsInvariantUnderAllBoardSymmetries) {
    std::mt19937 rng(900390);
    std::array<int, board_size> order;
    std::iota(order.begin(), order.end(), 0);
    for (int sample = 0; sample < 256; ++sample) {
        Board<> board;
        Side side = Side::first;
        std::shuffle(order.begin(), order.end(), rng);
        for (int ply = 0; ply < sample % (board_size + 1); ++ply)
            side = board.play_unchecked(side, Move{static_cast<std::uint8_t>(order[ply])});
        const auto first = board.first_stones(), second = board.second_stones();
        for (const auto& symmetry : HexSymmetry<>::all()) {
            const auto mapped =
                Board<>::from_stones(symmetry.transform(first), symmetry.transform(second)).value();
            for (const auto side : {Side::first, Side::second})
                EXPECT_EQ(stone_margin::estimate_sixteenths(board, side),
                          stone_margin::estimate_sixteenths(mapped, side));
        }
    }
}

TEST(ScorePlayer, MaximizesFinalStoneMarginForEitherSeat) {
    auto player = score_player(1);
    std::mt19937 rng(7619);
    std::array<int, board_size> order;
    std::iota(order.begin(), order.end(), 0);
    for (int sample = 0; sample < 48; ++sample) {
        Board<> board;
        Side side = Side::first;
        std::shuffle(order.begin(), order.end(), rng);
        const int remaining = 3 + sample % 6;
        for (int i = 0; i < board_size - remaining; ++i)
            side = board.play_unchecked(side, Move{static_cast<std::uint8_t>(order[i])});
        for (Side mover : {Side::first, Side::second}) {
            const auto optimum = alpha_beta_negamax(board, mover, remaining, MaterialEvaluator<>{});
            const auto result = player->choose_move(board, mover, {});
            ASSERT_TRUE(result.move);
            auto child = board;
            const auto next = child.play(mover, *result.move).value();
            EXPECT_EQ(-alpha_beta_negamax(child, next, remaining - 1, MaterialEvaluator<>{}).score,
                      optimum.score);
            EXPECT_EQ(result.exact_score, optimum.score);
        }
        player->reset();
    }
}

// Verify every feature against compact-board neighbourhoods and legal capture
// masks.
struct ReferenceCounts {
    int stones{}, targets{}, largest{}, sealed{}, one_empty{}, linked{}, supported_empty{},
        exclusive_empty{}, edge{}, corners{}, vulnerable_last{}, uncontested{}, supported{},
        capture_moves{};
    int three_friendly{}, three_hostile{}, three_on_empty{}, contested_support{}, weak_target{},
        preparable{}, double_preparation{}, few_empty{}, linked_edge{}, supported_edge{},
        attacked_corner{}, safe_support{}, remote_empty{}, exclusive_support{};
};

ReferenceCounts count_features(const Board<>& board, Side side) {
    const auto own = side == Side::first ? board.first_stones() : board.second_stones();
    const auto enemy = board.occupancy() ^ own;
    auto choices = board.legal_moves();
    Bitboard targets = 0;
    ReferenceCounts c;
    while (choices) {
        const Move move{static_cast<std::uint8_t>(detail::pop_lowest_hole(choices))};
        const auto flips = board.captures(side, move);
        c.capture_moves += flips != 0;
        c.largest = std::max(c.largest, std::popcount(flips));
        targets |= flips;
    }
    c.targets = std::popcount(targets);
    Bitboard preparable = 0;
    for (int h = 0; h < board_size; ++h) {
        const auto bit = Bitboard{1} << h;
        const auto neighbors = CompetitionGeometry::neighbour_masks[h];
        const int ours = std::popcount(neighbors & own);
        const int theirs = std::popcount(neighbors & enemy);
        const int open = std::popcount(neighbors & board.legal_moves());
        if (targets & bit) {
            c.vulnerable_last += open == 1;
            c.weak_target += theirs < 2;
        }
        if ((enemy & bit) && open > 0 && ours == 1) {
            ++c.preparable;
            preparable |= bit;
        }
        if (bit & own) {
            ++c.stones;
            c.three_friendly += ours >= 3;
            c.three_hostile += theirs >= 3;
            c.few_empty += open < 3;
            c.linked_edge += std::popcount(neighbors) < 6 && ours > 0;
            c.supported_edge += std::popcount(neighbors) < 6 && ours >= 2;
            c.attacked_corner += std::popcount(neighbors) == 3 && theirs > 0;
            c.safe_support += ours >= 2 && theirs == 0;
            c.sealed += open == 0;
            c.one_empty += open == 1;
            c.linked += ours > 0;
            c.edge += std::popcount(neighbors) < 6;
            c.corners += std::popcount(neighbors) == 3;
            c.uncontested += theirs == 0;
            c.supported += ours >= 2;
        } else if (bit & board.legal_moves()) {
            c.three_on_empty += ours >= 3;
            c.contested_support += ours >= 2 && theirs > 0;
            c.exclusive_support += ours >= 2 && theirs == 0;
            auto middle = neighbors;
            bool enemy_two_steps_away = false;
            while (middle) {
                const auto next = detail::pop_lowest_hole(middle);
                enemy_two_steps_away |= (CompetitionGeometry::neighbour_masks[next] & enemy) != 0;
            }
            c.remote_empty += !enemy_two_steps_away;
            c.supported_empty += ours >= 2;
            c.exclusive_empty += ours > 0 && theirs == 0;
        }
    }
    choices = board.legal_moves();
    while (choices) {
        const auto hole = detail::pop_lowest_hole(choices);
        c.double_preparation +=
            std::popcount(CompetitionGeometry::neighbour_masks[hole] & preparable) >= 2;
    }
    return c;
}

TEST(ScorePlayer, LearnedMarginFeaturesMatchTheRulesInBothSeats) {
    for (unsigned seed = 0; seed < 32; ++seed) {
        auto board = generate_opening(seed).board;
        std::mt19937 rng(seed);
        Side side = Side::first;
        while (!board.is_terminal()) {
            for (Side mover : {Side::first, Side::second}) {
                const auto opponent = mover == Side::first ? Side::second : Side::first;
                const auto a = count_features(board, mover), b = count_features(board, opponent);
                const stone_margin::Features expected{a.stones - b.stones,
                                                      a.targets,
                                                      b.targets,
                                                      a.largest > 0,
                                                      a.largest > 1,
                                                      a.sealed - b.sealed,
                                                      a.one_empty - b.one_empty,
                                                      a.linked - b.linked,
                                                      a.supported_empty - b.supported_empty,
                                                      a.exclusive_empty - b.exclusive_empty,
                                                      a.edge - b.edge,
                                                      a.corners - b.corners,
                                                      a.vulnerable_last - b.vulnerable_last,
                                                      a.uncontested - b.uncontested,
                                                      a.supported - b.supported,
                                                      a.capture_moves - b.capture_moves,
                                                      b.largest > 1,
                                                      a.three_friendly - b.three_friendly,
                                                      a.three_hostile - b.three_hostile,
                                                      a.three_on_empty - b.three_on_empty,
                                                      a.contested_support - b.contested_support,
                                                      a.weak_target - b.weak_target,
                                                      a.preparable - b.preparable,
                                                      a.double_preparation - b.double_preparation,
                                                      a.few_empty - b.few_empty,
                                                      a.linked_edge - b.linked_edge,
                                                      a.supported_edge - b.supported_edge,
                                                      a.attacked_corner - b.attacked_corner,
                                                      a.safe_support - b.safe_support,
                                                      a.remote_empty - b.remote_empty,
                                                      a.exclusive_support - b.exclusive_support};
                const auto own =
                    mover == Side::first ? board.first_stones() : board.second_stones();
                EXPECT_EQ(expected,
                          stone_margin::features(padded_hex::padded(own),
                                                 padded_hex::padded(board.occupancy() ^ own)));
            }
            side = board.play_unchecked(side, *random_move(board.legal_moves(), rng));
        }
    }
}

TEST(ScorePlayer, OnePlyOpeningSearchMaximizesTheLearnedStoneMargin) {
    ScorePlayer player({.max_depth = 1});
    for (unsigned seed = 0; seed < 24; ++seed) {
        const auto board = generate_opening(seed).board;
        for (auto mover : {Side::first, Side::second}) {
            const auto leaf_score = [&](Move move) {
                auto child = board;
                const auto next = child.play_unchecked(mover, move);
                return -stone_margin::estimate_sixteenths(child, next);
            };
            auto choices = board.legal_moves();
            int best = std::numeric_limits<int>::lowest();
            while (choices) {
                const auto hole = static_cast<std::uint8_t>(detail::pop_lowest_hole(choices));
                best = std::max(best, leaf_score(Move{hole}));
            }
            const auto decision = player.choose_move(board, mover, {});
            ASSERT_TRUE(decision.move);
            EXPECT_EQ(decision.completed_depth, 1);
            EXPECT_FALSE(decision.exact_score);
            EXPECT_EQ(leaf_score(*decision.move), best);
        }
    }
}

TEST(ScorePlayer, ReturnsLegalMoveOnInterruption) {
    const auto board = decode_board(".oo.x.oo.xx.....xxo....xxx.o..xx..ooo", Side::second).value();
    auto player = score_player(37);
    for (const std::uint64_t nodes : {0, 1, 200}) {
        const auto result = player->choose_move(
            board, Side::second, {std::chrono::steady_clock::time_point::max(), nodes});
        ASSERT_TRUE(result.move);
        EXPECT_TRUE(board.legal_moves() & (Bitboard{1} << result.move->hole));
        EXPECT_LE(result.nodes_visited, nodes);
    }
    const auto expired =
        player->choose_move(board, Side::second, {std::chrono::steady_clock::now()});
    ASSERT_TRUE(expired.move);
    EXPECT_TRUE(board.legal_moves() & (Bitboard{1} << expired.move->hole));
}
} // namespace
} // namespace pretahovana::cli
