# Use an LLM provider from C++

## Construct a player

To use the player from C++, link `pretahovana_llm` and construct one provider per player.
This example gives inference up to two seconds per turn. A shorter search deadline takes precedence.
Queueing, prompt construction, transfer and decoding share the deadline. The remote game
client sets aside submission time when it calculates the search deadline.

```cpp
#include <config/provider_config.hpp>
#include <llm/llm_player.hpp>

using namespace pretahovana::llm;
const auto config = load_provider_config("config/llm.json");
LLMPlayer<> player(make_provider(config), config.model, std::chrono::seconds{2});
```

## Interpret the move response

Each request contains the rules, the current position from the moving side's perspective,
and the legal holes. The player prepares a greedy fallback locally before calling the
provider. After `choose_move`, `last_decision()` reports who chose the move and why a
fallback was used. A full board skips inference.

[Algorithms index](README.md) · [Documentation index](../README.md)
