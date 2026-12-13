#include <training/reinforcement/json_file.hpp>

#include <nlohmann/json.hpp>

#include <fstream>
#include <stdexcept>

namespace pretahovana::training {

// Load one published record and reject missing files before parsing.
nlohmann::json read_json(const std::filesystem::path& path) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Cannot open " + path.string());
    }
    return nlohmann::json::parse(in);
}

// The caller owns the directory lock. Readers see only complete records.
void publish_text(const std::filesystem::path& path, const std::string& contents) {
    auto staging = path;
    staging += ".tmp";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(staging);
    out << contents << '\n';
    out.close();
    std::filesystem::rename(staging, path);
}

// Preserve the indented journal format used for human-readable training records.
void publish_json(const std::filesystem::path& path, const nlohmann::json& value) {
    publish_text(path, value.dump(2));
}

} // namespace pretahovana::training
