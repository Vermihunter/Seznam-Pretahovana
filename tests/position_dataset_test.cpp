#include <core/board/board_text.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <set>
#include <string>

namespace pretahovana {
namespace {
TEST(PositionDatasetTest, VersionOneSplitsAreDisjointAndReplayExactly) {
    std::set<unsigned> seeds;
    std::set<std::string> boards;
    for (const std::string split : {"tuning", "held-out"}) {
        std::ifstream input(std::string(POSITION_DATASET_DIR) + "/" + split + ".json");
        ASSERT_TRUE(input) << split;
        const auto dataset = nlohmann::json::parse(input);
        EXPECT_EQ(dataset.at("version"), 1);
        EXPECT_EQ(dataset.at("split"), split);
        const auto& games = dataset.at("games");
        ASSERT_EQ(games.size(), 50u);
        unsigned expected_seed = split == "tuning" ? 42 : 7000;
        for (const auto& game : games) {
            const unsigned seed = game.at("seed");
            SCOPED_TRACE(testing::Message() << split << " seed=" << seed);
            EXPECT_EQ(seed, expected_seed++);
            EXPECT_TRUE(seeds.insert(seed).second);
            const auto& moves = game.at("moves");
            const auto& snapshots = game.at("positions");
            ASSERT_EQ(moves.size(), 31u);
            ASSERT_EQ(snapshots.size(), 3u);
            Board<> board;
            Side side = Side::first;
            std::size_t ply = 0;
            for (const auto& [phase, end] :
                 {std::pair{"opening", 4}, {"midgame", 16}, {"endgame", 31}}) {
                for (; ply < static_cast<std::size_t>(end); ++ply) {
                    const int hole = moves.at(ply);
                    ASSERT_GE(hole, 0);
                    ASSERT_LT(hole, board_size);
                    const auto next = board.play(side, Move{static_cast<std::uint8_t>(hole)});
                    ASSERT_TRUE(next) << "illegal placement at ply " << ply + 1;
                    side = *next;
                }
                const auto& snapshot = snapshots.at(phase);
                EXPECT_EQ(snapshot.at("ply"), ply);
                EXPECT_EQ(snapshot.at("side"), side == Side::first ? "first" : "second");
                const auto text = encode_board(board, Side::first);
                EXPECT_EQ(snapshot.at("board"), text);
                EXPECT_TRUE(boards.insert(text).second) << "repeated position";
            }
        }
    }
}
} // namespace
} // namespace pretahovana
