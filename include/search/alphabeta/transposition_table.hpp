#pragma once

#include <search/alphabeta/transposition_entry.hpp>

#include <algorithm>
#include <cstddef>
#include <optional>
#include <vector>

namespace pretahovana {

// Fixed-size table with one candidate slot per position hash.
class TranspositionTable {
    using Slot = std::optional<TranspositionEntry>;

public:
    enum class Replacement { always, prefer_deeper };
    static constexpr std::size_t bytes_per_slot = sizeof(Slot);

    // The byte budget covers slot storage. A budget below one slot disables caching.
    explicit TranspositionTable(std::size_t capacity_bytes,
                                Replacement policy = Replacement::prefer_deeper)
        : slots_(capacity_bytes / bytes_per_slot), policy_(policy) {}

    std::size_t slot_count() const {
        return slots_.size();
    }

    // Return a copy on an exact key match, even if other keys hash to the same slot.
    std::optional<TranspositionEntry> lookup(const PositionKey& key) const {
        if (slots_.empty())
            return std::nullopt;
        const auto& slot = slots_[key.hash() % slots_.size()];
        if (!slot || slot->key != key)
            return std::nullopt;
        return slot;
    }

    // Depth preference protects deeper results. The latest result wins at equal depth.
    void store(const TranspositionEntry& entry) {
        if (slots_.empty())
            return;
        auto& slot = slots_[entry.key.hash() % slots_.size()];
        if (policy_ == Replacement::prefer_deeper && slot && slot->depth > entry.depth)
            return;
        slot = entry;
    }

    // Forget all entries while retaining the allocated slots and replacement policy.
    void clear() {
        std::fill(slots_.begin(), slots_.end(), std::nullopt);
    }

    // Drop a matching entry without evicting an unrelated position in its slot.
    void erase(const PositionKey& key) {
        if (slots_.empty())
            return;
        auto& slot = slots_[key.hash() % slots_.size()];
        if (slot && slot->key == key)
            slot.reset();
    }

private:
    std::vector<Slot> slots_;
    Replacement policy_;
};

} // namespace pretahovana
