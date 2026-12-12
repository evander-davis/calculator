#include "../src/emulator/session_store.hpp"

#include <array>
#include <chrono>
#include <cstdio>
#include <fstream>
#include <iterator>
#include <string>

namespace {
int checks = 0;
int failures = 0;
void check(bool ok, const char* label) {
    ++checks;
    if (!ok) { ++failures; std::fprintf(stderr, "FAIL: %s\n", label); }
}
std::string contents(const std::filesystem::path& path) {
    std::ifstream stream(path, std::ios::binary);
    return {std::istreambuf_iterator<char>(stream), std::istreambuf_iterator<char>()};
}
void put(const std::filesystem::path& path, const std::string& value) {
    std::ofstream stream(path, std::ios::binary | std::ios::trunc);
    stream.write(value.data(), static_cast<std::streamsize>(value.size()));
}
}  // namespace

int main() {
    namespace fs = std::filesystem;
    const auto unique = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    const fs::path directory = fs::temp_directory_path() / ("calculator-store-test-" + std::to_string(unique));
    const std::string first(12288, 'a');
    const std::string second(12288, 'b');
    std::array<char, 12288> read{};
    fs::path path;
    {
        emulator::SessionStore store;
        check(store.open(directory / fs::u8path("profile with spaces é"), false), "create profile");
        path = store.path();
        check(store.available(), "storage lock acquired");
        check(!emulator::SessionStore::read(&store, "session-v1", read.data(), read.size()), "missing is normal");
        check(store.error().empty(), "missing is not an error");
        check(!emulator::SessionStore::write(&store, "../escape", first.data(), first.size()), "reject other key");
        check(!emulator::SessionStore::write(nullptr, "session-v1", first.data(), first.size()), "reject null context");
        check(emulator::SessionStore::write(&store, "session-v1", first.data(), first.size()), "first save");
        check(contents(path) == first, "first save complete");
        check(emulator::SessionStore::write(&store, "session-v1", second.data(), second.size()), "replace existing save");
        check(contents(path) == second, "replacement complete");
        check(emulator::SessionStore::read(&store, "session-v1", read.data(), read.size()), "exact read");
        check(std::string(read.data(), read.size()) == second, "exact read bytes");
        {
            emulator::SessionStore other;
            check(!other.open(path.parent_path(), false), "second writer denied");
            check(!other.available(), "second writer cannot write");
            check(!emulator::SessionStore::write(&other, "session-v1", first.data(), first.size()), "denied writer preserves save");
            check(contents(path) == second, "denied writer leaves file unchanged");
            check(other.open(path.parent_path(), true), "other precision independent");
            check(other.path() != path, "precision paths differ");
        }
        put(path, "short");
        check(!emulator::SessionStore::read(&store, "session-v1", read.data(), read.size()), "short record rejected");
        check(contents(path) == "short", "read preserves rejected file");
        check(emulator::SessionStore::write(&store, "session-v1", first.data(), first.size()), "save after short record");
        check(contents(path.string() + ".rejected-1") == "short", "short record recovery copy");
        check(contents(path) == first, "short record replaced after backup");
        check(store.error().empty(), "successful save clears error");
        put(path, second + "trailing data");
        check(!emulator::SessionStore::read(&store, "session-v1", read.data(), read.size()), "oversized record rejected");
        check(emulator::SessionStore::write(&store, "session-v1", first.data(), first.size()), "save after oversized record");
        check(contents(path.string() + ".rejected-2") == second + "trailing data", "second recovery copy unique");
        check(contents(path.string() + ".rejected-1") == "short", "first recovery copy preserved");
        put(path, second);
        store.preserve_rejected_snapshot();
        check(emulator::SessionStore::write(&store, "session-v1", first.data(), first.size()), "core validation rejection backed up");
        check(contents(path.string() + ".rejected-3") == second, "same-size rejected bytes preserved");

        // Block replacement with a directory. Failure removes only its own
        // temporary file and is recoverable without reopening the profile.
        fs::remove(path);
        fs::create_directory(path);
        put(path / "keep", "untouched");
        check(!emulator::SessionStore::write(&store, "session-v1", first.data(), first.size()), "replace failure reported");
        check(contents(path / "keep") == "untouched", "replace failure preserves destination");
        check(!store.error().empty(), "replace error exposed");
        fs::remove(path / "keep");
        fs::remove(path);
        check(emulator::SessionStore::write(&store, "session-v1", second.data(), second.size()), "failed save retry succeeds");
        check(contents(path) == second && store.error().empty(), "retry committed and clears error");
        bool temporary_left = false;
        for (const auto& entry : fs::directory_iterator(path.parent_path()))
            temporary_left |= entry.path().filename().string().find(".tmp-") != std::string::npos;
        check(!temporary_left, "no successful or failed temp files left");
    }
    {
        emulator::SessionStore store;
        check(store.open(path.parent_path(), false), "lifetime lock released");
        check(emulator::SessionStore::read(&store, "session-v1", read.data(), read.size()), "restart loads saved record");
        check(std::string(read.data(), read.size()) == second, "restart bytes match");
    }
    {
        emulator::SessionStore store;
        const auto blocked = directory / "not-a-directory";
        put(blocked, "keep me");
        check(!store.open(blocked, false), "file as folder rejected");
        check(contents(blocked) == "keep me", "folder failure non-destructive");
    }
    emulator::SessionSaveDeadline deadline;
    check(deadline.remaining(12) == UINT32_MAX, "idle session has no deadline");
    deadline.changed(100);
    check(deadline.remaining(100) == 1000 && deadline.remaining(1099) == 1, "one-second debounce");
    deadline.changed(500);
    check(deadline.remaining(1499) == 1 && deadline.remaining(1500) == 0, "later input extends debounce");
    deadline.completed(false, 1500);
    check(deadline.remaining(1501) == UINT32_MAX, "successful save sleeps indefinitely");
    deadline.changed(UINT32_MAX - 499);
    check(deadline.remaining(499) == 1 && deadline.remaining(500) == 0, "clock wrap deadline");
    deadline.completed(true, 500);
    check(deadline.remaining(5499) == 1 && deadline.remaining(5500) == 0, "failure retry five seconds");
    std::error_code ignored;
    fs::remove_all(directory, ignored);
    std::printf("Session store: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
