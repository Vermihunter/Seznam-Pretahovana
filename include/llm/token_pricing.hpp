#pragma once

namespace pretahovana::llm {

// User-supplied USD rates for one million input and output tokens.
struct TokenPricing {
    double input_usd_per_million;
    double output_usd_per_million;
};

} // namespace pretahovana::llm
