#pragma once

#include <c10/core/Device.h>

#include <string_view>

namespace pretahovana::neural {

// Resolve cpu, cuda, or auto. Auto prefers CUDA. Explicit cuda requires a visible GPU.
c10::Device select_device(std::string_view mode);

} // namespace pretahovana::neural
