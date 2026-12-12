#pragma once
// Host-only substitutes for transport state tests. Wakeups are represented as
// bounded counters and time advances explicitly; no hardware timing is implied.
#include <cassert>
#include <cstdint>
#include <cstdlib>
#include <deque>
#include <vector>
inline std::uint64_t mock_clock_us = 0;
inline bool mock_connected = true;
inline std::deque<std::uint8_t> mock_rx;
inline std::vector<std::uint8_t> mock_tx;
inline void (*mock_write_hook)() = nullptr;
// Cooperative ownership model: a blocking acquire during an injected lease
// would deadlock. Fail the test promptly instead of hanging its process.
struct mutex_t { bool locked = false; };
inline void mutex_init(mutex_t*) {}
inline void mutex_enter_blocking(mutex_t* m) {
    if (m->locked) std::abort();
    m->locked = true;
}
inline bool mutex_try_enter(mutex_t* m, std::uint32_t*) {
    if (m->locked) return false;
    m->locked = true;
    return true;
}
inline void mutex_exit(mutex_t* m) { assert(m->locked); m->locked = false; }

struct semaphore_t { int count = 0, limit = 1; };
inline void sem_init(semaphore_t* s, int initial, int limit) {
    s->count = initial;
    s->limit = limit;
}
inline bool sem_release(semaphore_t* s) {
    if (s->count == s->limit) return false;
    ++s->count;
    return true;
}
inline bool sem_acquire_timeout_ms(semaphore_t* s, std::uint32_t ms) {
    if (s->count) { --s->count; return true; }
    mock_clock_us += std::uint64_t(ms) * 1000;
    return false;
}
inline void sem_acquire_blocking(semaphore_t* s) { assert(s->count); --s->count; }

struct queue_t { std::deque<std::uint8_t> data; std::size_t capacity = 0; };
inline bool queue_init(queue_t* q, std::size_t size, std::size_t capacity) {
    assert(size == 1);
    q->capacity = capacity;
    return true;
}
inline bool queue_is_full(queue_t* q) { return q->data.size() == q->capacity; }
inline bool queue_is_empty(queue_t* q) { return q->data.empty(); }
inline bool queue_try_add(queue_t* q, const void* value) {
    if (queue_is_full(q)) return false;
    q->data.push_back(*static_cast<const std::uint8_t*>(value));
    return true;
}
inline bool queue_try_remove(queue_t* q, void* value) {
    if (q->data.empty()) return false;
    *static_cast<std::uint8_t*>(value) = q->data.front();
    q->data.pop_front();
    return true;
}

inline std::uint64_t get_absolute_time() { return mock_clock_us; }
inline std::uint32_t to_ms_since_boot(std::uint64_t time) { return time / 1000; }
inline std::uint32_t time_us_32() { return ++mock_clock_us; }
inline int stdio_put_string(const char* data, int length, bool, bool) {
    mock_tx.insert(mock_tx.end(), data, data + length);
    if (mock_write_hook) mock_write_hook();
    return length;
}
inline int getchar_timeout_us(std::uint32_t) {
    if (mock_rx.empty()) return -1;
    const int value = mock_rx.front();
    mock_rx.pop_front();
    return value;
}
inline bool stdio_usb_connected() { return mock_connected; }
inline void stdio_flush() {}
inline void stdio_init_all() {}
inline void stdio_set_chars_available_callback(void (*)(void*), void*) {}
inline void multicore_launch_core1_with_stack(void (*)(), std::uint32_t*, std::size_t) {}
[[noreturn]] inline void panic(const char*) { std::abort(); }
