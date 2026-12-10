#include <mock_server/timing_config.hpp>
#include <mock_server/server.hpp>

#include <drogon/HttpAppFramework.h>

#include <arpa/inet.h>
#include <charconv>
#include <fstream>
#include <optional>
#include <iostream>
#include <limits>
#include <string_view>

namespace {

using pretahovana::mock_server::Options;

bool is_loopback(const std::string& address) {
    in_addr ipv4{};
    if (inet_pton(AF_INET, address.c_str(), &ipv4) == 1)
        return (ntohl(ipv4.s_addr) >> 24) == 127;
    in6_addr ipv6{};
    return inet_pton(AF_INET6, address.c_str(), &ipv6) == 1 && IN6_IS_ADDR_LOOPBACK(&ipv6);
}

Options parse(int argc, char** argv) {
    Options opts;
    std::string env_file = ".env.server";
    std::optional<std::chrono::milliseconds> limit, grace;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (++i == argc) throw std::invalid_argument("Missing value for " + std::string(flag));
        const std::string_view value = argv[i];
        if (flag == "--env-file") {
            env_file = value;
            if (!std::ifstream(env_file).good())
                throw std::invalid_argument("Cannot open env file: " + env_file);
        } else if (flag == "--address") {
            opts.address = value;
            if (!is_loopback(opts.address))
                throw std::invalid_argument("--address requires a numeric loopback address");
        } else if (flag == "--opponent") {
            if (value != "greedy" && value != "random")
                throw std::invalid_argument("--opponent requires greedy or random");
            opts.opponent = value;
        } else if (flag == "--test-token") {
            if (value.empty() || value.find_first_of(" \t\r\n") != value.npos)
                throw std::invalid_argument("--test-token requires a nonempty token without whitespace");
            opts.test_token = value;
        } else if (flag == "--move-limit-ms" || flag == "--move-grace-ms") {
            auto& setting = flag == "--move-limit-ms" ? limit : grace;
            setting = pretahovana::mock_server::parse_milliseconds(value, flag);
        } else if (flag == "--port") {
            const auto end = value.data() + value.size();
            const auto [pos, error] = std::from_chars(value.data(), end, opts.port);
            if (error != std::errc{} || pos != end)
                throw std::invalid_argument("--port requires a number from 0 to 65535");
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(flag));
        }
    }
    opts.timing = pretahovana::mock_server::load_move_timing(env_file, limit, grace);
    if ((opts.timing.limit + opts.timing.grace).count() > std::numeric_limits<int>::max())
        throw std::invalid_argument("Combined move limit and grace exceed the supported duration");
    return opts;
}

} // namespace

int main(int argc, char** argv) {
    try {
        const auto opts = parse(argc, argv);
        auto& server = drogon::app();
        configure_server(server, opts);
        server.run();
    } catch (const std::exception& e) {
        std::cerr << e.what() << "\nUsage: mock_server [--env-file PATH] [--address IP] [--port N] [--test-token TOKEN] [--opponent greedy|random] [--move-limit-ms N] [--move-grace-ms N]\n";
        return 1;
    }
}
