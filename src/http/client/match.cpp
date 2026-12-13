#include "reconciliation.hpp"
#include <http/client/client.hpp>

namespace pretahovana::http {

protocol::Match Client::create_match() {
    auto ids = [this] {
        Ids result;
        const auto snapshot = matches();
        for (const auto& item : snapshot.matches) {
            result.insert(item.id);
        }
        return result;
    };
    const auto before = ids();
    return reconcile_submission(
        [&] { return post("/matches", Access::authenticated).decode<protocol::Match>(); },
        [&] { return match(unique_new_id(before, ids())); });
}

protocol::Match Client::match(const std::string& id) {
    const auto response = get(resource_path("/matches", id), Access::authenticated);
    auto match = response.decode<protocol::Match>();
    if (match.id != id)
        throw ProtocolError(response.status, "Unexpected match ID");
    if (!match.list)
        throw ProtocolError(response.status, "Missing match game list");
    return match;
}

protocol::Next Client::next_game(const std::string& match_id) {
    const auto path = resource_path("/matches", match_id) + "/next";
    auto issued = [](const protocol::Match& match) {
        Ids ids;
        for (const auto& entry : *match.list)
            ids.insert(entry.game);
        return ids;
    };
    const auto before = issued(match(match_id));
    return reconcile_submission(
        [&] { return post(path, Access::authenticated).decode<protocol::Next>(); },
        [&] {
            auto current = match(match_id);
            auto after = issued(current);
            if (after == before && current.status == protocol::MatchStatus::finished &&
                current.games.finished == current.games.total)
                return protocol::Next{std::nullopt, current};
            const auto id = unique_new_id(before, after);
            auto recovered = game(id);
            if (recovered.id != id || !recovered.match || recovered.match->id != match_id)
                throw std::runtime_error("Recovered game does not belong to this match");
            return protocol::Next{std::move(recovered), std::move(current)};
        });
}

} // namespace pretahovana::http
