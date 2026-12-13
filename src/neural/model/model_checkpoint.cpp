#include <neural/model/model_checkpoint.hpp>

#include <ATen/core/grad_mode.h>
#include <c10/util/ScopeExit.h>
#include <torch/serialize/archive.h>
#include <zlib.h>

#include <cerrno>
#include <cstdlib>
#include <fstream>
#include <limits>
#include <sstream>
#include <string_view>
#include <system_error>

namespace pretahovana::neural {
namespace fs = std::filesystem;
namespace {

// Hole count uniquely identifies the radius in the engine's family of hex boards.
constexpr std::string_view encoding = "hex-row-order/own-opponent/v1";
constexpr std::string_view file_format = "pretahovana-model-v1";

std::uint32_t payload_checksum(std::string_view payload) {
    return crc32_z(0, reinterpret_cast<const Bytef*>(payload.data()), payload.size());
}

std::string file_header(std::uint32_t checksum) {
    return std::string(file_format) + " " + std::to_string(checksum);
}

void publish(const fs::path& path, const std::string& payload) {
    auto directory = (path.parent_path() / ".pretahovana-model-XXXXXX").string();
    if (!mkdtemp(directory.data())) {
        throw std::system_error(errno, std::generic_category(), "Cannot stage model checkpoint");
    }
    const auto cleanup = c10::make_scope_exit([&] {
        std::error_code ignored;
        fs::remove_all(directory, ignored);
    });
    const auto staged = fs::path(directory) / "model";
    std::ofstream out;
    out.exceptions(std::ios::badbit | std::ios::failbit);
    out.open(staged, std::ios::binary);
    out << file_header(payload_checksum(payload)) << '\n';
    out.write(payload.data(), payload.size());
    out.close();
    fs::rename(staged, path);
}

std::string read_file(const fs::path& path) {
    std::ifstream in;
    in.exceptions(std::ios::badbit | std::ios::failbit);
    in.open(path, std::ios::binary | std::ios::ate);
    std::string bytes(static_cast<std::size_t>(in.tellg()), '\0');
    in.seekg(0);
    in.read(bytes.data(), bytes.size());
    return bytes;
}

using torch::serialize::InputArchive;
using torch::serialize::OutputArchive;

c10::IValue field(InputArchive& archive, const std::string& name) {
    c10::IValue value;
    archive.read(name, value);
    return value;
}

int positive_dimension(InputArchive& archive, const std::string& name) {
    const auto value = field(archive, name).toInt();
    if (value <= 0 || value > std::numeric_limits<int>::max()) {
        throw std::runtime_error("Invalid checkpoint dimension: " + name);
    }
    return static_cast<int>(value);
}

void check_weight(const at::Tensor& tensor, const std::string& name) {
    if (tensor.scalar_type() != at::kFloat || !tensor.isfinite().all().item<bool>()) {
        throw std::runtime_error("Expected finite float32 weights for " + name);
    }
}

} // namespace

void save_model_checkpoint(const fs::path& path, const PolicyValueNetworkImpl& network,
                           const std::string& model_id) {
    if (model_id.empty())
        throw std::invalid_argument("A checkpoint needs a nonempty model ID");
    at::NoGradGuard guard;
    const auto options = network.options();
    OutputArchive archive;
    archive.write("encoding", c10::IValue(std::string(encoding)));
    archive.write("model_id", c10::IValue(model_id));
    archive.write("holes", c10::IValue(options.holes));
    archive.write("hidden_width", c10::IValue(options.hidden_width));
    archive.write("hidden_depth", c10::IValue(options.hidden_depth));

    c10::Dict<std::string, at::Tensor> weights;
    for (const auto& weight : network.named_parameters()) {
        check_weight(weight.value(), weight.key());
        weights.insert(weight.key(), weight.value().detach());
    }
    archive.write("weights", c10::IValue(weights));
    std::ostringstream stream;
    archive.save_to(stream);
    publish(path, std::move(stream).str());
}

ModelCheckpoint load_model_checkpoint(const fs::path& path, std::optional<int> expected_holes) {
    const auto bytes = read_file(path);
    const auto newline = bytes.find('\n');
    if (newline == std::string::npos)
        throw std::runtime_error("Missing model checkpoint header");
    const auto payload = std::string_view(bytes).substr(newline + 1);
    const auto checksum = payload_checksum(payload);
    if (std::string_view(bytes).substr(0, newline) != file_header(checksum)) {
        throw std::runtime_error("Unsupported checkpoint format or checksum mismatch");
    }
    InputArchive archive;
    archive.load_from(payload.data(), payload.size(), c10::kCPU);
    if (field(archive, "encoding").toStringRef() != encoding) {
        throw std::runtime_error("Incompatible checkpoint board encoding");
    }
    const auto model_id = field(archive, "model_id").toStringRef();
    if (model_id.empty())
        throw std::runtime_error("Missing checkpoint model ID");
    const PolicyValueOptions options{positive_dimension(archive, "holes"),
                                     positive_dimension(archive, "hidden_width"),
                                     positive_dimension(archive, "hidden_depth")};
    if (expected_holes && options.holes != *expected_holes)
        throw std::runtime_error("Incompatible checkpoint board size");

    const auto weights = field(archive, "weights").toGenericDict();
    if (weights.size() != 2ULL * (static_cast<unsigned>(options.hidden_depth) + 2)) {
        throw std::runtime_error("Checkpoint parameter count differs from architecture");
    }
    // The archive must contain at least one float per declared parameter before we allocate the network.
    const auto width = static_cast<std::uint64_t>(options.hidden_width);
    const auto holes = static_cast<std::uint64_t>(options.holes);
    const auto first_layer_and_heads = (2 * holes + 1) * width + (width + 1) * (holes + 1);
    const auto extra_layers = static_cast<std::uint64_t>(options.hidden_depth - 1);
    const auto capacity = payload.size() / sizeof(float);
    if (first_layer_and_heads > capacity ||
        extra_layers > (capacity - first_layer_and_heads) / (width * (width + 1))) {
        throw std::runtime_error("Checkpoint is too small for the declared architecture");
    }
    auto network = std::make_unique<PolicyValueNetworkImpl>(options);
    at::NoGradGuard guard;
    for (const auto& target : network->named_parameters()) {
        const auto tensor = weights.at(target.key()).toTensor();
        if (tensor.sizes() != target.value().sizes()) {
            throw std::runtime_error("Incompatible checkpoint shape for " + target.key());
        }
        check_weight(tensor, target.key());
        target.value().copy_(tensor);
    }
    return {model_id, std::move(network), checksum};
}

} // namespace pretahovana::neural
