#include <core/board/board_text.hpp>

#include <gtest/gtest.h>
#include <nlohmann/json.hpp>

#include <fstream>
#include <replay/frames.hpp>
#include <replay/game_history.hpp>
#include <replay/playback.hpp>
#include <sstream>
#include <stdexcept>

namespace {
using namespace pretahovana;
using nlohmann::json;

json fixture() {
    std::ifstream input(REPLAY_FIXTURES_DIR "/training.json");
    return json::parse(input);
}

replay::GameHistory load(const json& game) {
    std::istringstream input(game.dump());
    return replay::load_history(input);
}

void expect_error(const json& game, const std::string& field) {
    try {
        load(game);
        FAIL() << "Accepted invalid history";
    } catch (const std::invalid_argument& error) {
        EXPECT_NE(std::string(error.what()).find(field), std::string::npos) << error.what();
    }
}

TEST(ReplayHistory, LoadsConfirmedTrainingMovesInOrder) {
    const auto history = load(fixture());
    EXPECT_EQ(history.you_are, protocol::Side::first);
    EXPECT_EQ(history.opening[0].hole, 14);
    EXPECT_EQ(history.opening[3].hole, 13);
    ASSERT_EQ(history.moves.size(), 33u);
    EXPECT_EQ(history.moves[0].by, protocol::MoveAuthor::you);
    EXPECT_EQ(history.moves[0].hole, 12);
    EXPECT_EQ(history.moves[1].by, protocol::MoveAuthor::owl);
    EXPECT_EQ(history.moves[1].hole, 24);
    EXPECT_EQ(history.moves[2].flipped, std::vector<int>{13});
}

TEST(ReplayHistory, AcceptsHistoryThroughCurrentPlyAsSecond) {
    auto moves = fixture().at("moves");
    moves.erase(moves.begin() + 4, moves.end());
    moves.push_back({{"by", "owl"}, {"stone", "o"}, {"hole", 12}, {"flipped", json::array()}});
    const auto history = load({{"moves", moves}, {"ply", 5}, {"you_are", "second"}});
    ASSERT_EQ(history.moves.size(), 1u);
    EXPECT_EQ(history.moves.front().stone, protocol::Stone::o);
}

TEST(ReplayHistory, RejectsUnconfirmedOrMissingHistory) {
    expect_error({{"event", "move_chosen"}, {"hole", 12}}, "moves");
    auto game = fixture();
    game.erase("moves");
    expect_error(game, "moves");
}

TEST(ReplayHistory, RejectsTruncatedHistory) {
    auto game = fixture();
    game["moves"].erase(36);
    expect_error(game, "ply");
    game["moves"] = json::array({1, 2, 3});
    game["ply"] = 3;
    expect_error(game, "moves");
}

TEST(ReplayHistory, IdentifiesMalformedEntries) {
    auto game = fixture();
    game["moves"][6]["flipped"] = {37};
    expect_error(game, "moves[6]");
    game["moves"][5].erase("hole");
    expect_error(game, "moves[5]");
    game["moves"][4]["by"] = "owl";
    expect_error(game, "moves[4]");
    game["moves"][3]["stone"] = "x";
    expect_error(game, "moves[3]");
    game["moves"][1]["hole"] = 14;
    expect_error(game, "moves[1]");
}

TEST(ReplayHistory, ReportsInvalidJson) {
    std::istringstream input("{");
    EXPECT_THROW(replay::load_history(input), std::invalid_argument);
}
TEST(ReplayFrames, ReproducesServerResultAndEveryPlacement) {
    const auto game = fixture();
    const auto history = load(game);
    const auto frames = replay::build_frames(history);
    ASSERT_EQ(frames.size(), 34u);
    EXPECT_FALSE(frames.front().placement);
    EXPECT_EQ(frames.front().first_count, 2);
    EXPECT_EQ(frames.front().second_count, 2);
    for (size_t i = 1; i < frames.size(); ++i) {
        const auto& frame = frames[i];
        ASSERT_TRUE(frame.placement);
        EXPECT_EQ(frame.placement->hole, history.moves[i - 1].hole);
        EXPECT_EQ(frame.placement->flipped, history.moves[i - 1].flipped);
        EXPECT_EQ(frame.first_count + frame.second_count, static_cast<int>(i) + 4);
    }
    const auto& last = frames.back();
    EXPECT_EQ(encode_board(last.board, Side::first), game.at("board").get<std::string>());
    EXPECT_EQ(last.first_count, game.at("stones").at("you").get<int>());
    EXPECT_EQ(last.second_count, game.at("stones").at("owl").get<int>());
}

TEST(ReplayFrames, StopsAtLastConfirmedMoveFromSecondSeat) {
    auto history = load(fixture());
    history.you_are = protocol::Side::second;
    history.moves.resize(3);
    for (auto& move : history.opening)
        move.stone = move.stone == protocol::Stone::x ? protocol::Stone::o : protocol::Stone::x;
    for (auto& move : history.moves) {
        move.by = move.by == protocol::MoveAuthor::you ? protocol::MoveAuthor::owl
                                                       : protocol::MoveAuthor::you;
        move.stone = move.stone == protocol::Stone::x ? protocol::Stone::o : protocol::Stone::x;
    }
    auto frames = replay::build_frames(history);
    ASSERT_EQ(frames.size(), 4u);
    EXPECT_EQ(frames.back().first_count, 5);
    EXPECT_EQ(frames.back().second_count, 2);
    EXPECT_TRUE(frames.back().board.first_stones() & (Bitboard{1} << 13));
    history.moves.clear();
    EXPECT_EQ(replay::build_frames(history).size(), 1u);
}

TEST(ReplayFrames, IdentifiesInconsistentCapturesByHistoryIndex) {
    for (const auto& flips : std::vector<std::vector<int>>{{}, {0}, {13, 13}}) {
        auto history = load(fixture());
        history.moves[2].flipped = flips;
        try {
            replay::build_frames(history);
            FAIL() << "Accepted invalid flips";
        } catch (const std::invalid_argument& e) {
            EXPECT_NE(std::string(e.what()).find("moves[6]"), std::string::npos);
        }
    }
}

TEST(Playback, EmptyAndOpeningOnlyCannotStep) {
    replay::Playback playback;
    playback.next();
    playback.previous();
    EXPECT_EQ(playback.current(), nullptr);
    EXPECT_FALSE(playback.can_previous());
    EXPECT_FALSE(playback.can_next());
    auto history = load(fixture());
    history.moves.clear();
    playback = replay::Playback(history);
    ASSERT_NE(playback.current(), nullptr);
    EXPECT_FALSE(playback.can_previous());
    EXPECT_FALSE(playback.can_next());
}

TEST(Playback, RoundTripsEveryPlacementIncludingCapturesAndOwlReplies) {
    const auto history = load(fixture());
    const auto frames = replay::build_frames(history);
    replay::Playback playback(history);
    playback.previous();
    ASSERT_EQ(playback.move_count(), history.moves.size());
    for (std::size_t i = 0; i < frames.size(); ++i) {
        ASSERT_EQ(playback.index(), i);
        EXPECT_EQ(playback.can_previous(), i != 0);
        EXPECT_EQ(playback.can_next(), i + 1 < frames.size());
        if (i > 0) {
            ASSERT_TRUE(playback.current()->placement);
            EXPECT_EQ(playback.current()->placement->by, history.moves[i - 1].by);
        }
        playback.next();
    }
    for (std::size_t i = frames.size(); i-- > 0;) {
        ASSERT_EQ(playback.index(), i);
        const auto& current = *playback.current();
        EXPECT_EQ(current.board.first_stones(), frames[i].board.first_stones());
        EXPECT_EQ(current.board.second_stones(), frames[i].board.second_stones());
        EXPECT_EQ(current.first_count, frames[i].first_count);
        EXPECT_EQ(current.second_count, frames[i].second_count);
        playback.previous();
    }
    EXPECT_EQ(playback.index(), 0u);
}
} // namespace
