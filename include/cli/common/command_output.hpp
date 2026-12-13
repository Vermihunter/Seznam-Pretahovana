#pragma once

#include <exception>
#include <iostream>
#include <string_view>

namespace pretahovana::cli {

// Recognize the standalone help invocation before loading application configuration.
inline bool help_requested(int argc, char** argv) {
    return argc == 2 && std::string_view(argv[1]) == "--help";
}

// Print the command failure on stderr and return the process exit status.
inline int report_error(const std::exception& error) {
    std::cerr << error.what() << '\n';
    return 1;
}

} // namespace pretahovana::cli
