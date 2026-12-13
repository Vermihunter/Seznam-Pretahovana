#include <neural/inference/device.hpp>

#include <gtest/gtest.h>
#include <torch/cuda.h>

#include <stdexcept>

namespace pretahovana::neural {

TEST(Neural, ExplicitCpuSelectsCpu) {
    EXPECT_TRUE(select_device("cpu").is_cpu());
}

TEST(Neural, AutoUsesCudaWhenAvailable) {
    const auto expected = torch::cuda::is_available() ? c10::kCUDA : c10::kCPU;
    EXPECT_EQ(select_device("auto").type(), expected);
}

TEST(Neural, ExplicitCudaRequiresAnAvailableDevice) {
    if (torch::cuda::is_available()) {
        EXPECT_TRUE(select_device("cuda").is_cuda());
    } else {
        EXPECT_THROW(select_device("cuda"), std::runtime_error);
    }
}

TEST(Neural, RejectsUnknownDevice) {
    EXPECT_THROW(select_device("gpu"), std::invalid_argument);
}

} // namespace pretahovana::neural
