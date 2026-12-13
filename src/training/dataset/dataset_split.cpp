#include <training/dataset/dataset_split.hpp>

#include <nlohmann/json.hpp>

#include <algorithm>
#include <limits>
#include <random>

namespace pretahovana::training {
namespace {
constexpr auto format = "pretahovana-dataset-split";

std::uint32_t read_setting(const nlohmann::json& manifest, const char* key) {
    const auto& value = manifest.at(key);
    if (!value.is_number_unsigned() ||
        value.get<std::uint64_t>() > std::numeric_limits<std::uint32_t>::max()) {
        throw std::invalid_argument(std::string("Invalid split setting ") + key);
    }
    return value.get<std::uint32_t>();
}

const char* name(Partition partition) {
    switch (partition) {
    case Partition::train:
        return "train";
    case Partition::validation:
        return "validation";
    case Partition::test:
        return "test";
    }
    throw std::logic_error("Unknown dataset partition");
}

void assign_groups(std::map<std::uint64_t, Partition>& groups, SplitOptions options) {
    // Random ranks assigned in group ID order give the same split on any standard library.
    std::mt19937_64 random(options.seed);
    std::vector<std::pair<std::uint64_t, std::uint64_t>> ranked;
    ranked.reserve(groups.size());
    for (const auto& entry : groups)
        ranked.emplace_back(random(), entry.first);
    std::sort(ranked.begin(), ranked.end());

    const auto validation_count = ranked.size() * options.validation_percent / 100;
    const auto test_count = ranked.size() * options.test_percent / 100;
    for (std::size_t i = 0; i < validation_count; ++i)
        groups.at(ranked[i].second) = Partition::validation;
    for (std::size_t i = validation_count; i < validation_count + test_count; ++i) {
        groups.at(ranked[i].second) = Partition::test;
    }
}
} // namespace

template <class Geometry>
DatasetSplit<Geometry>::DatasetSplit(std::vector<std::filesystem::path> sources,
                                     SplitOptions options)
    : options_(options), sources_(std::move(sources)) {
    if (sources_.empty())
        throw std::invalid_argument("Dataset split needs at least one source");
    if (options.validation_percent > 100 ||
        options.test_percent > 100 - options.validation_percent) {
        throw std::invalid_argument("Validation and test percentages must fit within 100 percent");
    }
    for (auto& path : sources_)
        path = std::filesystem::canonical(path);
    std::sort(sources_.begin(), sources_.end());
    if (std::adjacent_find(sources_.begin(), sources_.end()) != sources_.end()) {
        throw std::invalid_argument("Duplicate dataset source");
    }

    std::map<std::uint64_t, Partition> groups;
    for (std::size_t source = 0; source < sources_.size(); ++source) {
        const auto& dataset = datasets_.emplace_back(sources_[source]);
        for (const auto& [id, info] : dataset.index()) {
            auto game = dataset.load_game(id);
            groups.emplace(game.metadata.opening_group, Partition::train);
            games_.push_back({source, std::move(game.metadata), Partition::train});
        }
    }
    assign_groups(groups, options);
    for (auto& game : games_)
        game.partition = groups.at(game.metadata.opening_group);
}

template <class Geometry>
TrainingGame<Geometry> DatasetSplit<Geometry>::load_game(std::size_t game_index) const {
    const auto& game = games_.at(game_index);
    return datasets_[game.source].load_game(game.metadata.game_id);
}

template <class Geometry>
nlohmann::json DatasetSplit<Geometry>::manifest() const {
    auto games = nlohmann::json::array();
    for (const auto& game : games_) {
        const auto& meta = game.metadata;
        const auto& info = datasets_[game.source].index().at(meta.game_id);
        games.push_back(
            {{"source", game.source},
             {"game_id", meta.game_id},
             {"opening_group", meta.opening_group},
             {"partition", name(game.partition)},
             {"teacher", meta.teacher},
             {"model", meta.model ? nlohmann::json(*meta.model) : nlohmann::json(nullptr)},
             {"samples", info.samples},
             {"crc32", info.crc32}});
    }
    return {{"format", format},
            {"version", 1},
            {"holes", Geometry::board_size},
            {"seed", options_.seed},
            {"validation_percent", options_.validation_percent},
            {"test_percent", options_.test_percent},
            {"sources", sources_},
            {"games", std::move(games)}};
}

template <class Geometry>
DatasetSplit<Geometry> DatasetSplit<Geometry>::from_manifest(const nlohmann::json& manifest) {
    if (manifest.at("format") != format || manifest.at("version") != 1 ||
        manifest.at("holes") != Geometry::board_size) {
        throw std::invalid_argument("Incompatible split manifest");
    }
    SplitOptions options{read_setting(manifest, "seed"),
                         read_setting(manifest, "validation_percent"),
                         read_setting(manifest, "test_percent")};
    DatasetSplit split(manifest.at("sources").get<std::vector<std::filesystem::path>>(), options);
    if (split.manifest() != manifest)
        throw std::runtime_error("Dataset sources or split assignments have changed");
    return split;
}

template class DatasetSplit<HexGeometry<1>>;
template class DatasetSplit<HexGeometry<2>>;
template class DatasetSplit<HexGeometry<3>>;
template class DatasetSplit<HexGeometry<4>>;

} // namespace pretahovana::training
