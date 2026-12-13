#pragma once

#include <training/dataset/dataset.hpp>

namespace pretahovana::training::detail {

// Write a v1 manifest at the supplied path; the caller controls publication.
void write_manifest(const std::filesystem::path& path, int holes, const ShardIndex& index);

// Bind a generator directory to its search settings before any shards are written.
void check_generation_plan(const std::filesystem::path& directory, unsigned games, std::uint32_t seed,
                           int holes, const std::string& teacher, const SearchBudget& budget,
                           const std::optional<std::string>& model);

} // namespace pretahovana::training::detail
