#pragma once

#include <nlohmann/json.hpp>

#include <filesystem>
#include <string>

namespace pretahovana::training {

// Load one published record and reject missing files before parsing.
nlohmann::json read_json(const std::filesystem::path& path);

// The caller owns the directory lock. Readers see only complete records.
void publish_text(const std::filesystem::path& path, const std::string& contents);

// Preserve the indented journal format used for human-readable training records.
void publish_json(const std::filesystem::path& path, const nlohmann::json& value);

} // namespace pretahovana::training
