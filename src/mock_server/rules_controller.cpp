#include <core/coordinates.hpp>
#include <mock_server/responses.hpp>

#include <drogon/HttpSimpleController.h>
#include <nlohmann/json.hpp>

namespace pretahovana::mock_server {
namespace {

// Enumerate axial neighbours in the order used by the competition API.
nlohmann::json board_topology() {
    constexpr std::array<Axial, 6> directions{{
        {1, 0}, {-1, 0}, {0, 1}, {0, -1}, {1, -1}, {-1, 1}
    }};
    auto holes = nlohmann::json::array();
    for (int hole = 0; hole < board_size; ++hole) {
        const auto cell = *to_axial(hole);
        std::vector<int> neighbors;
        for (const auto step : directions) {
            if (auto other = to_hole({cell.q + step.q, cell.r + step.r}))
                neighbors.push_back(*other);
        }
        holes.push_back({{"hole", hole}, {"q", cell.q}, {"r", cell.r}, {"neighbors", neighbors}});
    }
    return holes;
}

const nlohmann::json& rules() {
    static const nlohmann::json payload = {
        {"holes", board_topology()},
        {"numbering", "Díry po řádcích shora (r od -3 do 3), v řádku zleva (q roste)."},
        {"move", "Polož svůj kámen do libovolné prázdné díry; pasovat nelze."},
        {"flip", "Soupeřův kámen sousedící s položeným se překlopí, když má mezi svými sousedy aspoň 3 tvoje kameny (včetně položeného). Práh 3 platí i na okraji, kde má díra jen 3 nebo 4 sousedy. Rozhoduje se naráz podle desky před překlopením, bez řetězení."},
        {"end", "Po 37 tazích je deska plná; vyhrává, kdo má víc kamenů (aspoň 19)."},
        {"levels", {{"min", 1}, {"max", 13}}},
        {"match_level", 14},
        {"opening_plies", 4},
        {"move_limit_ms", 5000},
        {"move_grace_ms", 1000},
    };
    return payload;
}
} // namespace

class RulesController final : public drogon::HttpSimpleController<RulesController> {
public:
    PATH_LIST_BEGIN
    PATH_ADD("/rules", drogon::Get);
    PATH_LIST_END

    void asyncHandleHttpRequest(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) override;
};

void RulesController::asyncHandleHttpRequest(const drogon::HttpRequestPtr&, drogon::AdviceCallback&& reply) {
    reply(json_response(drogon::k200OK, rules()));
}

} // namespace pretahovana::mock_server
