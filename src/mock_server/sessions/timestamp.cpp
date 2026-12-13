#include <mock_server/sessions/timestamp.hpp>

#include <ctime>
#include <iomanip>
#include <sstream>

namespace pretahovana::mock_server {

std::string timestamp(std::chrono::system_clock::time_point time) {
    const auto seconds = std::chrono::floor<std::chrono::seconds>(time);
    const auto fraction = std::chrono::duration_cast<std::chrono::milliseconds>(time - seconds);
    const auto raw = std::chrono::system_clock::to_time_t(seconds);
    std::tm utc{};
    gmtime_r(&raw, &utc);
    std::ostringstream text;
    text << std::put_time(&utc, "%Y-%m-%dT%H:%M:%S") << '.' << std::setfill('0') << std::setw(3)
         << fraction.count() << 'Z';
    return text.str();
}

} // namespace pretahovana::mock_server
