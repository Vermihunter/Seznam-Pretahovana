#include <chrono>
#include <cstdint>
#include <optional>

// Only these values cross the boundary between the two engine versions.
using Clock = std::chrono::steady_clock;
struct Position {
    std::uint64_t first, second;
    bool first_to_move;
};
struct Sample {
    int depth, move;
    std::optional<int> score;
    std::uint64_t nodes;
};
using Measure = Sample(Position, int, Clock::time_point);
using Choose = int(Position, Clock::time_point);

#ifdef VARIANT
#if __has_include(<players/classical/alpha_beta_player.hpp>)
#include <evaluation/weighted_evaluator.hpp>
#include <players/classical/alpha_beta_player.hpp>
#else
#include <core/alpha_beta_player.hpp>
#include <core/weighted_evaluator.hpp>
#endif

namespace VARIANT {
using namespace pretahovana;
const WeightedEvaluator<> evaluator({.material = 1, .vulnerability = 1});
constexpr AlphaBetaOptions options{.max_depth = 37, .table_bytes = 1024 * 1024};

template <class Context>
constexpr int interval() {
    if constexpr (requires { Context::deadline_poll_interval; })
        return Context::deadline_poll_interval;
    return 1; // The per-node implementation predates the interval constant.
}

int poll_interval() {
    return interval<detail::SearchContext>();
}

Sample measure(Position pos, int depth, Clock::time_point deadline) {
    const auto board = Board<>::from_stones(pos.first, pos.second).value();
    const auto side = pos.first_to_move ? Side::first : Side::second;
    const auto r =
        iterative_deepening(board, side, evaluator, {deadline}, depth, options.table_bytes);
    const auto move = r.move.value();
    if (!(board.legal_moves() & (Bitboard{1} << move.hole)))
        throw std::runtime_error("Illegal search move");
    return {r.completed_depth, move.hole, r.score, r.nodes_visited};
}

int choose(Position pos, Clock::time_point deadline) {
    static AlphaBetaPlayer<CompetitionGeometry, WeightedEvaluator<>> player(options, evaluator);
    return player
        .choose_move(Board<>::from_stones(pos.first, pos.second).value(),
                     pos.first_to_move ? Side::first : Side::second, {deadline})
        .move.value()
        .hole;
}
} // namespace VARIANT

#else
#if __has_include(<core/board/board_text.hpp>)
#include <core/board/board_text.hpp>
#include <core/game/opening.hpp>
#include <tournament/local_game.hpp>
#else
#include <core/board_text.hpp>
#include <core/local_game.hpp>
#include <core/opening.hpp>
#endif

#include <iomanip>
#include <iostream>
#include <string>

namespace baseline {
Measure measure;
Choose choose;
int poll_interval();
}
namespace candidate {
Measure measure;
Choose choose;
int poll_interval();
}

using namespace pretahovana;
using Milliseconds = std::chrono::milliseconds;

Position position(const Board<>& board, Side side) {
    return {board.first_stones(), board.second_stones(), side == Side::first};
}

class MatchPlayer final : public IPlayer<> {
public:
    explicit MatchPlayer(Choose& choose) : choose_(choose) {}
    SearchResult choose_move(const Board<>& board, Side side, SearchLimits limits) override {
        const auto hole = choose_(position(board, side), limits.deadline);
        return {.move = Move{static_cast<std::uint8_t>(hole)}};
    }

private:
    Choose& choose_;
};

int main(int argc, char** argv) {
    if (argc == 2 && std::string(argv[1]) == "intervals") {
        std::cout << baseline::poll_interval() << ' ' << candidate::poll_interval() << '\n';
    } else if (argc == 7 && std::string(argv[1]) == "position") {
        const auto board = decode_board(argv[3], Side::first).value();
        const auto pos =
            position(board, std::string(argv[4]) == "first" ? Side::first : Side::second);
        const auto depth = std::stoi(argv[5]);
        const auto budget = Milliseconds(std::stoi(argv[6]));
        const auto measure =
            std::string(argv[2]) == "baseline" ? baseline::measure : candidate::measure;
        const auto start = Clock::now();
        const auto r = measure(pos, depth, start + budget);
        const auto wall = std::chrono::duration<double, std::milli>(Clock::now() - start).count();
        std::cout << r.depth << ' ' << r.move << ' '
                  << (r.score ? std::to_string(*r.score) : "none") << ' ' << r.nodes << ' '
                  << std::setprecision(12) << wall << '\n';
    } else if (argc == 5 && std::string(argv[1]) == "game") {
        const auto board = generate_opening(std::stoul(argv[2])).board;
        const bool candidate_first = std::string(argv[3]) == "first";
        MatchPlayer first(candidate_first ? candidate::choose : baseline::choose);
        MatchPlayer second(candidate_first ? baseline::choose : candidate::choose);
        const auto cap = Milliseconds(std::stoi(argv[4]));
        const auto game = run_game(first, second, board, Side::first, cap);
        auto max_wall_ms = [&](Side side) {
            Clock::duration peak =
                (game.timed_out_by == side) ? game.timeout_latency : Clock::duration::zero();
            for (const auto& turn : game.history)
                if (turn.mover == side)
                    peak = std::max(peak, turn.thinking_time);
            return std::chrono::duration<double, std::milli>(peak).count();
        };
        if (game.illegal_move_by)
            throw std::runtime_error("Illegal match move");
        std::cout << encode_board(board, Side::first) << ' ' << game.awarded_stones(Side::first)
                  << ' ' << game.awarded_stones(Side::second) << ' ' << game.history.size() << ' '
                  << (!game.timed_out_by                  ? "none"
                      : *game.timed_out_by == Side::first ? "first"
                                                          : "second")
                  << ' ' << std::setprecision(12) << max_wall_ms(Side::first) << ' '
                  << max_wall_ms(Side::second) << '\n';
    } else {
        return 2;
    }
}
#endif
