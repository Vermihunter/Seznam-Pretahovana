#pragma once

#include <filesystem>

namespace pretahovana::training {

// The OS releases the directory lock even if a writer is killed.
class RunLock {
public:
    // Acquire exclusive access for the lifetime of this writer.
    explicit RunLock(const std::filesystem::path& directory);
    ~RunLock();

    RunLock(const RunLock&) = delete;
    RunLock& operator=(const RunLock&) = delete;

private:
    int fd_;
};
} // namespace pretahovana::training
