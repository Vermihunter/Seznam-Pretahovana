#include <cli/runners.hpp>
#include <mock_server/server_config.hpp>

#include <drogon/HttpAppFramework.h>

#include <arpa/inet.h>
#include <charconv>
#include <fstream>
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
    pretahovana::mock_server::ServerOverrides overrides;
    for (int i = 1; i < argc; ++i) {
        const std::string_view flag = argv[i];
        if (++i == argc)
            throw std::invalid_argument("Missing value for " + std::string(flag));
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
                throw std::invalid_argument(
                    "--test-token requires a nonempty token without whitespace");
            opts.test_token = value;
        } else if (flag == "--move-limit-ms") {
            overrides.move_limit = value;
        } else if (flag == "--move-grace-ms") {
            overrides.move_grace = value;
        } else if (flag == "--max-games") {
            overrides.max_games = value;
        } else if (flag == "--port") {
            const auto end = value.data() + value.size();
            const auto [pos, error] = std::from_chars(value.data(), end, opts.port);
            if (error != std::errc{} || pos != end)
                throw std::invalid_argument("--port requires a number from 0 to 65535");
        } else {
            throw std::invalid_argument("Unknown option: " + std::string(flag));
        }
    }
    load_server_config(opts, env_file, overrides);
    if ((opts.timing.limit + opts.timing.grace).count() > std::numeric_limits<int>::max())
        throw std::invalid_argument("Combined move limit and grace exceed the supported duration");
    return opts;
}

} // namespace

int pretahovana::apps::run_mock_server(int argc, char** argv) {
    try {
        const auto opts = parse(argc, argv);
        auto& server = drogon::app();
        configure_server(server, opts);
        server.run();
    } catch (const std::exception& e) {
        std::cerr
            << e.what()
            << "\nUsage: mock_server [--env-file PATH] [--address IP] [--port N] [--max-games N] [--test-token TOKEN] [--opponent greedy|random] [--move-limit-ms N] [--move-grace-ms N]\n";
        return 1;
    }
    return 0;
}
