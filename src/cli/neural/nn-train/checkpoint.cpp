#include <cli/neural/nn-train/checkpoint.hpp>
#include <training/supervised/training_metrics_json.hpp>

#include <c10/util/ScopeExit.h>

namespace pretahovana::neural {
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(EpochMetrics, training, validation)
} // namespace pretahovana::neural

namespace pretahovana::cli {
namespace fs = std::filesystem;
using torch::serialize::InputArchive;
using torch::serialize::OutputArchive;

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TrainConfig, hidden_width, hidden_depth, batch_size, seed,
                                   learning_rate, weight_decay)
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TrainState, config, split, model_id, device, target_epochs, step,
                                   best_epoch, history)

nlohmann::json training_summary(const TrainState& state) {
    return {{"epoch", state.history.size()},
            {"step", state.step},
            {"best_epoch", state.best_epoch},
            {"device", state.device},
            {"history", state.history}};
}

SavedTraining open_training(const fs::path& path, std::optional<c10::Device> device) {
    SavedTraining saved;
    saved.archive.load_from(path.string(), device);
    c10::IValue metadata;
    saved.archive.read("metadata", metadata);
    const auto document = nlohmann::json::parse(metadata.toStringRef());
    if (document.at("format") != "pretahovana-supervised-v1")
        throw std::invalid_argument("Unknown training checkpoint format");
    saved.state = document.at("state").get<TrainState>();
    const auto& state = saved.state;
    if (!state.best_epoch || state.best_epoch > state.history.size() ||
        state.history.size() > state.target_epochs || !state.step)
        throw std::invalid_argument("Invalid saved training progress");
    return saved;
}

void restore_training(SavedTraining& saved, neural::PolicyValueNetworkImpl& model,
                      torch::optim::AdamW& optimizer, neural::PolicyValueNetworkImpl& best) {
    InputArchive weights, adam, best_weights;
    saved.archive.read("model", weights);
    saved.archive.read("optimizer", adam);
    saved.archive.read("best", best_weights);
    model.load(weights);
    optimizer.load(adam);
    best.load(best_weights);
}

void save_training(const fs::path& path, const TrainState& state,
                   const neural::PolicyValueNetworkImpl& model,
                   const torch::optim::AdamW& optimizer,
                   const neural::PolicyValueNetworkImpl& best) {
    OutputArchive archive;
    const nlohmann::json document = {{"format", "pretahovana-supervised-v1"}, {"state", state}};
    archive.write("metadata", c10::IValue(document.dump()));
    OutputArchive weights(archive.compilation_unit()), adam(archive.compilation_unit()),
        best_weights(archive.compilation_unit());
    model.save(weights);
    optimizer.save(adam);
    best.save(best_weights);
    archive.write("model", weights);
    archive.write("optimizer", adam);
    archive.write("best", best_weights);

    // The caller holds the exclusive run-directory lock. Rename only after the archive is closed.
    auto staged = path;
    staged += ".tmp";
    const auto cleanup = c10::make_scope_exit([&] {
        std::error_code ec;
        fs::remove(staged, ec);
    });
    archive.save_to(staged.string());
    fs::rename(staged, path);
}

} // namespace pretahovana::cli
