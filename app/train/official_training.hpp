#pragma once

#include <http/client/client.hpp>

namespace pretahovana::train {

// Verify the build and select its log directory before contacting the official server.
void prepare_official_training(http::ClientConfig& client);

}
