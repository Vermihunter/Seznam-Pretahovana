#pragma once

#include <filesystem>
#include <system_error>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace pretahovana::training {

// The OS releases the directory lock even if a writer is killed.
class RunLock {
public:
    explicit RunLock(const std::filesystem::path& directory) {
        std::filesystem::create_directory(directory);
        fd_ = open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
        if (fd_ < 0) throw std::system_error(errno, std::generic_category(), "Open run directory");
        if (flock(fd_, LOCK_EX | LOCK_NB) < 0) {
            const int error = errno;
            close(fd_);
            throw std::system_error(error, std::generic_category(), "Lock run directory");
        }
    }
    ~RunLock() { close(fd_); }
    RunLock(const RunLock&) = delete;
    RunLock& operator=(const RunLock&) = delete;
private:
    int fd_;
};
} // namespace pretahovana::training
