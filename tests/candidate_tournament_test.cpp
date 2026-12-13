#include <core/board/board_text.hpp>
#include <core/geometry/hex_symmetry.hpp>
#include <neural/model/model_checkpoint.hpp>
#include <search/alphabeta/position_key.hpp>
#include <training/reinforcement/candidate_tournament.hpp>

#include <gtest/gtest.h>

#include <cstdlib>

namespace pretahovana::neural {
namespace {
namespace fs = std::filesystem;
using Json = nlohmann::json;

class CandidateTournamentTest : public testing::Test {
protected:
    void SetUp() override {
        auto path = (fs::temp_directory_path() / "pretahovana-evaluate-XXXXXX").string();
        ASSERT_NE(mkdtemp(path.data()), nullptr);
        root = path;
        candidate = root / "candidate.pt";
        champion = root / "champion.pt";
        PolicyValueNetworkImpl network({.hidden_width = 8, .hidden_depth = 1});
        save_model_checkpoint(champion, network, "shared-id");
        fs::copy_file(champion, candidate);
        options.opening_pairs = 2;
        options.mcts.simulation_limit = 5;
        options.mcts.endgame_empties = 0;
        options.alpha_beta.node_limit = 80;
        options.alpha_beta.max_depth = 2;
    }
    void TearDown() override {
        if (!root.empty())
            fs::remove_all(root);
    }
    fs::path root, candidate, champion;
    CandidateTournamentOptions options;
};

TEST_F(CandidateTournamentTest, SameModelFromBothSeatsScoresZeroPairedMargin) {
    const auto checksum = load_model_checkpoint(champion).payload_crc32;
    const auto stamp = fs::last_write_time(candidate);
    auto report = evaluate_candidate(candidate, champion, options, {}).value();
    EXPECT_EQ(report.at("champion").at("crc32"), checksum);
    EXPECT_EQ(report.at("candidate").at("crc32"), checksum);
    EXPECT_EQ(report.at("settings").at("node_limit"), 80);
    EXPECT_EQ(report.at("settings").at("mcts").at("simulations"), 5);
    const auto& matches = report.at("matches");
    ASSERT_EQ(matches.size(), 3u);
    EXPECT_EQ(matches.at("champion").at("mean_paired_margin"), 0);
    for (const auto& match : matches) {
        double margin = 0;
        unsigned candidate_wins = 0;
        ASSERT_EQ(match.at("games"), 4);
        for (unsigned i = 0; i < options.opening_pairs; ++i) {
            const auto& pair = match.at("pairs").at(i);
            EXPECT_EQ(pair.at("seed"), 7000 + i);
            const int a = pair.at("candidate_first"), b = pair.at("candidate_second");
            const int x = pair.at("opponent_second"), y = pair.at("opponent_first");
            EXPECT_EQ(a + x, board_size);
            EXPECT_EQ(b + y, board_size);
            EXPECT_EQ(pair.at("mean_margin"), (a - x + b - y) / 2.0);
            margin += pair.at("mean_margin").get<double>();
            candidate_wins += (a > x) + (b > y);
        }
        EXPECT_EQ(match.at("mean_paired_margin"), margin / 2);
        const auto& stats = match.at("candidate");
        EXPECT_EQ(stats.at("moves"), 66);
        EXPECT_GT(stats.at("mean_move_ms").get<double>(), 0);
        EXPECT_EQ(stats.at("wins"), candidate_wins);
        EXPECT_EQ(stats.at("wins").get<unsigned>(),
                  stats.at("as_first").at("wins").get<unsigned>() +
                      stats.at("as_second").at("wins").get<unsigned>());
        EXPECT_EQ(stats.at("timeouts"), 0);
    }
    const auto replay = evaluate_candidate(candidate, champion, options, {}).value();
    for (const auto& [name, match] : matches.items()) {
        EXPECT_EQ(replay.at("matches").at(name).at("pairs"), match.at("pairs"));
    }
    EXPECT_EQ(fs::last_write_time(candidate), stamp);
    EXPECT_EQ(load_model_checkpoint(champion).payload_crc32, checksum);
}

TEST_F(CandidateTournamentTest,
       FiltersTrainingBoardsAndTheirSymmetriesBeforeSchedulingEveryOpponent) {
    // First board from the frozen fixture. A rotated copy in training must also exclude this board.
    const auto board = decode_board("..x..............oo.................x", Side::first).value();
    const auto& rotation = HexSymmetry<>::all()[1];
    const PositionKey key{rotation.transform(board.first_stones()),
                          rotation.transform(board.second_stones()), board_size};
    const std::set<std::uint64_t> excluded{key.hash()};
    PolicyValueNetworkImpl different({.hidden_width = 4, .hidden_depth = 1});
    save_model_checkpoint(candidate, different, "shared-id");
    const auto result = evaluate_candidate(candidate, champion, options, excluded).value();
    EXPECT_EQ(result.at("candidate").at("id"), result.at("champion").at("id"));
    EXPECT_NE(result.at("candidate").at("crc32"), result.at("champion").at("crc32"));
    for (const auto& match : result.at("matches")) {
        EXPECT_EQ(match.at("pairs").at(0).at("seed"), 7001);
        EXPECT_EQ(match.at("pairs").at(1).at("seed"), 7002);
    }
    options.opening_pairs = 50;
    EXPECT_THROW(evaluate_candidate(candidate, champion, options, excluded), std::invalid_argument);
    options.opening_pairs = 0;
    EXPECT_THROW(evaluate_candidate(candidate, champion, options, {}), std::invalid_argument);
}

TEST_F(CandidateTournamentTest, CancellationReturnsNoPartialReport) {
    std::stop_source stop;
    stop.request_stop();
    EXPECT_FALSE(evaluate_candidate(candidate, champion, options, {}, stop.get_token()));
}
} // namespace
} // namespace pretahovana::neural
