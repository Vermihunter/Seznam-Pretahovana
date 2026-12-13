#include <training/run_lock.hpp>

#include <system_error>
#include <cerrno>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>

namespace pretahovana::training {

// Lock the directory before any training state is published.
RunLock::RunLock(const std::filesystem::path& directory) {
    std::filesystem::create_directory(directory);
    fd_ = open(directory.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd_ < 0) {
        throw std::system_error(errno, std::generic_category(), "Open run directory");
    }

    // Release the descriptor if another writer already holds the lock.
    if (flock(fd_, LOCK_EX | LOCK_NB) < 0) {
        const int error = errno;
        close(fd_);
        throw std::system_error(error, std::generic_category(), "Lock run directory");
    }
}

// Closing the descriptor releases the advisory lock.
RunLock::~RunLock() {
    close(fd_);
}

} // namespace pretahovana::training
