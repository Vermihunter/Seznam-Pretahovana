#include <cli/runners.hpp>
#include <core/game/game.hpp>
#include <core/geometry/neighbours.hpp>

#include <charconv>
#include <iostream>
#include <string_view>

int pretahovana::apps::run_pretahovana(int argc, char** argv) {
    using namespace pretahovana;
    if (argc == 1) {
        std::cout << game_name() << '\n';
        return 0;
    }
    if (argc != 2) {
        std::cerr << "Usage: pretahovana [hole]\n";
        return 1;
    }

    const std::string_view input = argv[1];
    const auto end = input.data() + input.size();
    int hole = -1;
    const auto parsed = std::from_chars(input.data(), end, hole);
    const auto cell = to_axial(hole);
    if (parsed.ec != std::errc{} || parsed.ptr != end || !cell) {
        std::cerr << "Expected a hole number from 0 to " << board_size - 1 << ".\n";
        return 1;
    }

    std::cout << "Hole " << hole << "\nAxial coordinates: (" << cell->q << ", " << cell->r
              << ")\nNeighbours: ";
    std::string_view separator;
    for (int other = 0; other < board_size; ++other) {
        if (neighbour_masks[hole] & (Bitboard{1} << other)) {
            std::cout << separator << other;
            separator = ", ";
        }
    }
    std::cout << '\n';
    return 0;
}
