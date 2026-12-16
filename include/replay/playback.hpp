#pragma once
#include <replay/frames.hpp>

namespace pretahovana::replay {
class Playback {
public:
    Playback() = default;
    explicit Playback(const GameHistory& history)
        : frames_(build_frames(history)), client_first_(history.you_are == protocol::Side::first) {}

    const Frame* current() const {
        return frames_.empty() ? nullptr : &frames_[index_];
    }
    std::size_t index() const {
        return index_;
    }
    std::size_t move_count() const {
        return frames_.empty() ? 0 : frames_.size() - 1;
    }
    bool client_first() const {
        return client_first_;
    }
    bool can_previous() const {
        return index_ > 0;
    }
    bool can_next() const {
        return index_ < move_count();
    }

    void previous() {
        if (can_previous())
            --index_;
    }
    void next() {
        if (can_next())
            ++index_;
    }

private:
    std::vector<Frame> frames_;
    std::size_t index_ = 0;
    bool client_first_ = true;
};
} // namespace pretahovana::replay
