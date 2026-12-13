#pragma once

#include <core/board/board.hpp>
#include <llm/prompt/hole_indices.hpp>

#include <nlohmann/json.hpp>

#include <optional>

namespace pretahovana::llm {

enum class IntegerEnumSupport { supported, unsupported };

// A full board returns nullopt: skip inference. Providers that cannot constrain an
// integer with an enum still get the strict object shape. In both modes the caller
// must check the returned move against the current board before playing it.
template <class Geometry>
[[nodiscard]] std::optional<nlohmann::json>
move_response_schema(const Board<Geometry>& board,
                     IntegerEnumSupport enums = IntegerEnumSupport::supported) {
    const auto legal = board.legal_moves();
    if (legal == 0)
        return std::nullopt;

    nlohmann::json move = {{"type", "integer"}};
    if (enums == IntegerEnumSupport::supported) {
        move["enum"] = hole_indices(legal);
    }
    return nlohmann::json{
        {"type", "object"},
        {"properties", {{"move", move}}},
        {"required", {"move"}},
        {"additionalProperties", false},
    };
}

} // namespace pretahovana::llm
