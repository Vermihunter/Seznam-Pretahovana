#pragma once

#include "options.hpp"
#include <nlohmann/json_fwd.hpp>

namespace pretahovana::cli {

// Train or resume an offline run and return its per-epoch metrics.
nlohmann::json run_training(const TrainOptions& options);

} // namespace pretahovana::cli
