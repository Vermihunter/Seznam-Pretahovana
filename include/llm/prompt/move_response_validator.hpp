#pragma once

#include <core/board/board.hpp>

#include <nlohmann/json.hpp>

#include <cstddef>
#include <cstdint>
#include <string_view>
#include <variant>

namespace pretahovana::llm {

enum class MoveResponseError { stale_position, invalid_json, invalid_format, illegal_move };

// Capture the position when issuing a request. Validate its reply against the
// caller's current board and side immediately before accepting the move.
template <class Geometry>
class MoveResponseValidator {
public:
    MoveResponseValidator(const Board<Geometry>& board, Side side)
        : requested_board_(board), requested_side_(side) {}

    [[nodiscard]] bool matches_position(const Board<Geometry>& board, Side side) const {
        return side == requested_side_ && board.first_stones() == requested_board_.first_stones() &&
               board.second_stones() == requested_board_.second_stones();
    }

    [[nodiscard]] std::variant<Move, MoveResponseError>
    validate(std::string_view text, const Board<Geometry>& current, Side to_move) const {
        if (!matches_position(current, to_move))
            return MoveResponseError::stale_position;

        // The parser can treat a literal NUL as end-of-input.
        if (text.find('\0') != std::string_view::npos)
            return MoveResponseError::invalid_json;

        using Json = nlohmann::json;
        std::size_t fields = 0;
        // Count fields while parsing, before duplicate keys collapse into one.
        auto count_fields = [&](int depth, Json::parse_event_t event, Json&) {
            if (depth == 1 && event == Json::parse_event_t::key)
                ++fields;
            return true;
        };
        const Json response = Json::parse(text, count_fields, false);
        if (response.is_discarded())
            return MoveResponseError::invalid_json;
        if (!response.is_object() || fields != 1 || !response.contains("move"))
            return MoveResponseError::invalid_format;

        const Json& index = response.at("move");
        if (!index.is_number_integer())
            return MoveResponseError::invalid_format;
        if (!index.is_number_unsigned() && index.get<std::int64_t>() < 0)
            return MoveResponseError::illegal_move;
        const auto hole = index.get<std::uint64_t>();
        if (hole >= Geometry::board_size || (current.legal_moves() & (Bitboard{1} << hole)) == 0) {
            return MoveResponseError::illegal_move;
        }
        return Move{static_cast<std::uint8_t>(hole)};
    }

private:
    Board<Geometry> requested_board_;
    Side requested_side_;
};

} // namespace pretahovana::llm
