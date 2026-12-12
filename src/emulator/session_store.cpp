#include "session_store.hpp"

#include <cerrno>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <system_error>

#if defined(_WIN32)
#define NOMINMAX
#include <windows.h>
#else
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

namespace emulator {
namespace {

bool valid_key(const char* key) {
    return key != nullptr && std::strcmp(key, "session-v1") == 0;
}

// Create exclusively so a stale file (or link) is never followed or truncated.
// Flush the complete replacement before making it the visible record.
bool write_new_file(const std::filesystem::path& path, const void* bytes, std::size_t size) {
#if defined(_WIN32)
    HANDLE file = CreateFileW(path.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_NEW,
                              FILE_ATTRIBUTE_NORMAL, nullptr);
    if (file == INVALID_HANDLE_VALUE) return false;
    const auto* data = static_cast<const unsigned char*>(bytes);
    std::size_t offset = 0;
    bool ok = true;
    while (offset < size) {
        DWORD written = 0;
        const DWORD count = static_cast<DWORD>((size - offset) > 65536 ? 65536 : size - offset);
        if (!WriteFile(file, data + offset, count, &written, nullptr) || written == 0) {
            ok = false;
            break;
        }
        offset += written;
    }
    if (ok) ok = FlushFileBuffers(file) != 0;
    if (!CloseHandle(file)) ok = false;
    if (!ok) DeleteFileW(path.c_str());
    return ok;
#else
    const int file = ::open(path.c_str(), O_WRONLY | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
    if (file < 0) return false;
    const auto* data = static_cast<const unsigned char*>(bytes);
    std::size_t offset = 0;
    bool ok = true;
    while (offset < size) {
        const ssize_t written = ::write(file, data + offset, size - offset);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) { ok = false; break; }
        offset += static_cast<std::size_t>(written);
    }
    if (ok) ok = ::fsync(file) == 0;
    if (::close(file) != 0) ok = false;
    if (!ok) ::unlink(path.c_str());
    return ok;
#endif
}

bool replace_file(const std::filesystem::path& temporary, const std::filesystem::path& destination) {
#if defined(_WIN32)
    return MoveFileExW(temporary.c_str(), destination.c_str(),
                       MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != 0;
#else
    if (::rename(temporary.c_str(), destination.c_str()) != 0) return false;
    // Some platforms/filesystems do not support directory fsync. The record
    // itself is already flushed and atomically replaced; do not report a
    // failed save after the replacement has committed.
    const int directory = ::open(destination.parent_path().c_str(), O_RDONLY | O_CLOEXEC);
    if (directory >= 0) {
        ::fsync(directory);
        ::close(directory);
    }
    return true;
#endif
}

}  // namespace

SessionStore::~SessionStore() { close(); }

void SessionStore::close() {
    if (!available()) return;
#if defined(_WIN32)
    CloseHandle(reinterpret_cast<HANDLE>(lock_));
#else
    ::close(static_cast<int>(lock_));
#endif
    lock_ = -1;
}

bool SessionStore::open(const std::filesystem::path& directory, bool float_precision) {
    close();
    rejected_ = false;
    error_.clear();
    path_ = directory / (float_precision ? "session-v1.float.bin" : "session-v1.double.bin");
    std::error_code error;
    std::filesystem::create_directories(directory, error);
    if (error) { error_ = "Cannot create the session folder"; return false; }
    std::filesystem::path lock_path = path_;
    lock_path += ".lock";
#if defined(_WIN32)
    HANDLE lock = CreateFileW(lock_path.c_str(), GENERIC_READ | GENERIC_WRITE, 0, nullptr,
                             OPEN_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (lock != INVALID_HANDLE_VALUE) lock_ = reinterpret_cast<std::intptr_t>(lock);
#else
    const int lock = ::open(lock_path.c_str(), O_RDWR | O_CREAT | O_CLOEXEC, 0600);
    if (lock >= 0) {
        if (::flock(lock, LOCK_EX | LOCK_NB) == 0) lock_ = lock;
        else ::close(lock);
    }
#endif
    if (!available()) error_ = "Session folder unavailable or already open in another calculator";
    return available();
}

bool SessionStore::read(void* context, const char* key, void* out, std::size_t size) {
    return context != nullptr && static_cast<SessionStore*>(context)->read_record(key, out, size);
}

bool SessionStore::write(void* context, const char* key, const void* data, std::size_t size) {
    return context != nullptr && static_cast<SessionStore*>(context)->write_record(key, data, size);
}

bool SessionStore::read_record(const char* key, void* out, std::size_t size) {
    if (!available() || !valid_key(key) || out == nullptr || size == 0) return false;
    std::error_code error;
    const bool exists = std::filesystem::exists(path_, error);
    if (!exists && !error) return false; // First run is normal.
    const auto file_size = std::filesystem::file_size(path_, error);
    if (error || file_size != size) {
        rejected_ = true;
        error_ = "Saved session has the wrong size or cannot be read";
        return false;
    }
    std::ifstream file(path_, std::ios::binary);
    file.read(static_cast<char*>(out), static_cast<std::streamsize>(size));
    if (!file || file.peek() != std::char_traits<char>::eof() || file.bad()) {
        rejected_ = true;
        error_ = "Saved session could not be read completely";
        return false;
    }
    error_.clear();
    return true;
}

bool SessionStore::backup_rejected() {
    if (!rejected_) return true;
    std::error_code error;
    if (!std::filesystem::exists(path_, error) && !error) { rejected_ = false; return true; }
    // Keep each rejected file intact. Never replace an earlier recovery copy.
    for (unsigned i = 1; i <= 10000; ++i) {
        auto backup = path_;
        backup += ".rejected-" + std::to_string(i);
        error.clear();
        if (std::filesystem::copy_file(path_, backup, std::filesystem::copy_options::none, error)) {
            rejected_ = false;
            return true;
        }
        if (error != std::errc::file_exists) break;
    }
    error_ = "Cannot preserve the rejected session; original file kept";
    return false;
}

bool SessionStore::write_record(const char* key, const void* data, std::size_t size) {
    if (!available() || !valid_key(key) || data == nullptr || size == 0) return false;
    std::filesystem::path temporary;
    bool written = false;
    for (unsigned attempt = 0; attempt < 100; ++attempt) {
        temporary = path_;
        temporary += ".tmp-" + std::to_string(++temporary_id_);
        if (write_new_file(temporary, data, size)) { written = true; break; }
        std::error_code error;
        if (!std::filesystem::exists(temporary, error)) break;
    }
    if (!written) {
        error_ = "Cannot write the session; previous file kept";
        return false;
    }
    bool committed = backup_rejected();
    if (committed && !replace_file(temporary, path_)) {
        error_ = "Cannot replace the session; previous file kept";
        committed = false;
    }
    if (!committed) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        return false;
    }
    error_.clear();
    return true;
}

}  // namespace emulator
