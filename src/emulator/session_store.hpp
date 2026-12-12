#pragma once

#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <string>

namespace emulator {

// Desktop-only storage. Each precision has its own profile and an OS-owned
// lifetime lock; a second emulator cannot silently replace the first's work.
class SessionStore {
public:
    SessionStore() = default;
    ~SessionStore();
    SessionStore(const SessionStore&) = delete;
    SessionStore& operator=(const SessionStore&) = delete;

    bool open(const std::filesystem::path& directory, bool float_precision);
    bool available() const { return lock_ != -1; }
    const std::string& error() const { return error_; }
    const std::filesystem::path& path() const { return path_; }
    void preserve_rejected_snapshot() { rejected_ = true; }

    static bool read(void* context, const char* key, void* out, std::size_t size);
    static bool write(void* context, const char* key, const void* data, std::size_t size);

private:
    bool read_record(const char* key, void* out, std::size_t size);
    bool write_record(const char* key, const void* data, std::size_t size);
    bool backup_rejected();
    void close();

    std::filesystem::path path_;
    std::intptr_t lock_ = -1;
    unsigned temporary_id_ = 0;
    bool rejected_ = false;
    std::string error_;
};

// Wrap-safe debounce state, separate from the core's visible-work deadline.
// Failed writes retry at a bounded rate even when the calculator is idle.
struct SessionSaveDeadline {
    bool pending = false;
    std::uint32_t since = 0;
    std::uint32_t delay = 1000;

    void changed(std::uint32_t now) { pending = true; since = now; delay = 1000; }
    void completed(bool retry, std::uint32_t now) { pending = retry; since = now; delay = 5000; }
    std::uint32_t remaining(std::uint32_t now) const {
        if (!pending) return UINT32_MAX;
        const std::uint32_t elapsed = now - since;
        return elapsed >= delay ? 0 : delay - elapsed;
    }
};

}  // namespace emulator
