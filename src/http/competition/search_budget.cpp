#include <http/competition/search_budget.hpp>

#include <algorithm>
#include <charconv>
#include <string_view>

namespace pretahovana::http {
namespace {
using namespace std::chrono;

// The API uses UTC timestamps such as 2026-11-05T12:09:05.000Z.
std::optional<sys_time<milliseconds>> utc_deadline(std::string_view text) {
    if (text.size() < 20 || text.back() != 'Z' || text[4] != '-' || text[7] != '-' ||
        text[10] != 'T' || text[13] != ':' || text[16] != ':')
        return std::nullopt;

    auto number = [text](int offset, int length) {
        const auto field = text.substr(offset, length);
        unsigned value{};
        auto [end, error] = std::from_chars(field.data(), field.data() + length, value);
        return error == std::errc{} && end == field.data() + length ? static_cast<int>(value) : -1;
    };

    const int y = number(0, 4), m = number(5, 2), d = number(8, 2);
    const auto date = year{y} / m / d;
    const int h = number(11, 2), min = number(14, 2), sec = number(17, 2);
    if (y < 0 || !date.ok() || h < 0 || h > 23 || min < 0 || min > 59 || sec < 0 || sec > 59)
        return std::nullopt;

    int ms = 0;
    if (text.size() > 20) {
        const auto fraction = text.substr(20, text.size() - 21);
        if (text[19] != '.' || fraction.empty() ||
            fraction.find_first_not_of("0123456789") != fraction.npos)
            return std::nullopt;
        int place = 100;
        for (char digit : fraction.substr(0, 3)) {
            ms += (digit - '0') * place;
            place /= 10;
        }
    }
    return sys_days{date} + hours{h} + minutes{min} + seconds{sec} + milliseconds{ms};
}
} // namespace

SearchLimits search_limits(const protocol::Game& game, std::chrono::milliseconds reserve) {
    if (!game.received_at || !game.deadline || !game.move_limit_ms)
        return {steady_clock::time_point::min()};
    const auto receipt = *game.received_at;
    const auto deadline = utc_deadline(*game.deadline);
    if (!deadline)
        return {receipt.steady};

    // A server clock ahead of ours must never grant more than one nominal turn.
    const auto wall_remaining = *deadline - ceil<milliseconds>(receipt.wall);
    const auto remaining = std::min(wall_remaining, milliseconds{*game.move_limit_ms});
    if (remaining <= reserve)
        return {receipt.steady};

    return {receipt.steady + (remaining - reserve)};
}

} // namespace pretahovana::http
