#pragma once

#include <search/alphabeta/transposition_entry.hpp>

#include <algorithm>
#include <bit>
#include <cstddef>
#include <optional>
#include <vector>

namespace pretahovana {

// Fixed-size table with one candidate slot per position hash.
class TranspositionTable {
    // Keep hot fields together. The public entry nests a padded position key and an
    // optional around that entry would add another word per slot on 64-bit targets.
    struct Slot {
        Bitboard own{}, opponent{};
        int hole_count{}, depth{}, score{};
        std::optional<Move> best_move;
        ScoreBound bound{};
        bool occupied{};

        bool matches(const PositionKey& key) const {
            return occupied && own == key.own && opponent == key.opponent &&
                   hole_count == key.hole_count;
        }
    };

public:
    enum class Replacement { always, prefer_deeper };
    static constexpr std::size_t bytes_per_slot = sizeof(Slot);

    // The byte budget covers slot storage. A budget below one slot disables caching.
    explicit TranspositionTable(std::size_t capacity_bytes,
                                Replacement policy = Replacement::prefer_deeper)
        : slots_(capacity_bytes / bytes_per_slot), policy_(policy),
          power_of_two_(std::has_single_bit(slots_.size())) {}

    std::size_t slot_count() const {
        return slots_.size();
    }

    // Return a copy on an exact key match, even if other keys hash to the same slot.
    std::optional<TranspositionEntry> lookup(const PositionKey& key) const {
        if (slots_.empty())
            return std::nullopt;
        const auto& slot = slots_[index(key)];
        if (!slot.matches(key))
            return std::nullopt;
        return TranspositionEntry{key, slot.depth, slot.bound, slot.score, slot.best_move};
    }

    // Depth preference protects deeper results. The latest result wins at equal depth.
    void store(const TranspositionEntry& entry) {
        if (slots_.empty())
            return;
        auto& slot = slots_[index(entry.key)];
        if (policy_ == Replacement::prefer_deeper && slot.occupied && slot.depth > entry.depth)
            return;
        slot = {entry.key.own, entry.key.opponent, entry.key.hole_count, entry.depth,
                entry.score,   entry.best_move,    entry.bound,          true};
    }

    // Forget all entries while retaining the allocated slots and replacement policy.
    void clear() {
        std::fill(slots_.begin(), slots_.end(), Slot{});
    }

    // Drop a matching entry without evicting an unrelated position in its slot.
    void erase(const PositionKey& key) {
        if (slots_.empty())
            return;
        auto& slot = slots_[index(key)];
        if (slot.matches(key))
            slot.occupied = false;
    }

private:
    std::vector<Slot> slots_;
    Replacement policy_;
    bool power_of_two_;

    std::size_t index(const PositionKey& key) const {
        const auto hash = key.hash();
        return power_of_two_ ? hash & (slots_.size() - 1) : hash % slots_.size();
    }
};

} // namespace pretahovana
