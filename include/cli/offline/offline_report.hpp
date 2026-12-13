#pragma once

#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>

namespace pretahovana::cli {

inline void write_report(const std::filesystem::path& path, const std::string& report) {
    std::ofstream file(path);
    file << report << '\n';
    file.close();
    if (!file)
        throw std::runtime_error("Cannot write " + path.string());
}

} // namespace pretahovana::cli
