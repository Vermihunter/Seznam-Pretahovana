#pragma once

#include <filesystem>
#include <fstream>
#include <nlohmann/json.hpp>

namespace pretahovana::training {

inline nlohmann::json read_json(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) throw std::runtime_error("Cannot open " + path.string());
    return nlohmann::json::parse(in);
}

// The caller owns the directory lock. Readers see only complete records.
inline void publish_json(const std::filesystem::path& path, const nlohmann::json& value) {
    auto staging = path;
    staging += ".tmp";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(staging);
    out << value.dump(2) << '\n';
    out.close();
    std::filesystem::rename(staging, path);
}

} // namespace pretahovana::training
