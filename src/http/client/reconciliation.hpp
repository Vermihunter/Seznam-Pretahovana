#pragma once

#include <http/client/response.hpp>

#include <algorithm>
#include <set>

namespace pretahovana::http {

// Only the POST and its response decoding belong inside this boundary.
template <class Submit, class Recover>
auto reconcile_submission(Submit submit, Recover recover) {
    try {
        return submit();
    } catch (const HttpError& error) {
        if (error.status != 408 && (error.status < 500 || error.status >= 600))
            throw;
    } catch (const TransportError&) {
    } catch (const ProtocolError&) {
    }
    // A failed lookup cannot establish whether the earlier POST was accepted.
    try {
        return recover();
    } catch (const HttpError& error) {
        throw std::runtime_error(std::string("Ambiguous creation: lookup failed: ") + error.what());
    } catch (const TransportError& error) {
        throw std::runtime_error(std::string("Ambiguous creation: lookup failed: ") + error.what());
    } catch (const ProtocolError& error) {
        throw std::runtime_error(std::string("Ambiguous creation: invalid listing or detail: ") +
                                 error.what());
    }
}

using Ids = std::set<std::string>;

inline std::string unique_new_id(const Ids& before, const Ids& after) {
    if (!std::includes(after.begin(), after.end(), before.begin(), before.end())) {
        throw std::runtime_error("Ambiguous creation: previously listed IDs disappeared");
    }
    std::optional<std::string> candidate;
    for (const auto& id : after) {
        if (before.contains(id))
            continue;
        if (candidate)
            throw std::runtime_error("Ambiguous creation: multiple new IDs");
        candidate = id;
    }
    if (!candidate)
        throw std::runtime_error("Ambiguous creation: no new ID");
    return *candidate;
}
} // namespace pretahovana::http
