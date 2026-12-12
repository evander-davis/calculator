#include "calc/calculator.hpp"

#include "pico/multicore.h"
#include "pico/mutex.h"
#include "pico/sem.h"
#include "pico/stdio.h"
#include "pico/stdio_usb.h"
#include "pico/stdlib.h"
#include "pico/util/queue.h"

#include <cstddef>
#include <cstdint>

namespace {

constexpr std::uint8_t kBatchMagic[4] = {'C', 'B', 'A', 'T'};
constexpr std::uint8_t kEndMagic[4] = {'C', 'E', 'N', 'D'};
constexpr std::uint8_t kKeyPacket = 'K';
constexpr std::uint8_t kRefreshPacket = 'R';

constexpr int kTileWidth = 16;
constexpr int kTileHeight = 16;
constexpr int kTileColumns = calc::kLcdWidth / kTileWidth;
constexpr int kTileRows = calc::kLcdHeight / kTileHeight;
constexpr int kTileCount = kTileColumns * kTileRows;
constexpr int kTilePayloadBytes = kTileWidth * kTileHeight * static_cast<int>(sizeof(calc::Color));
constexpr int kRegionHeaderBytes = 8;
constexpr int kBatchHeaderBytes = 12;
constexpr int kBatchPacketBytes = 8192;
constexpr int kEndPacketBytes = 24;
constexpr std::uint32_t kRenderIntervalMs = 16;
constexpr std::uint32_t kConnectionPollMs = 20;
constexpr int kKeyQueueCapacity = 32;
constexpr int kHostBytesPerPass = 64;
constexpr std::uint32_t kStackCanary = 0xa55a3cc3u;

struct FrameReady {
    std::uint32_t sequence;
    std::uint32_t render_us;
    std::uint32_t stack_used;
};

calc::Color g_lcd[calc::kLcdWidth * calc::kLcdHeight]{};
std::uint32_t g_sent_tile_hash[kTileCount]{};
std::uint8_t g_tx_packet[kBatchPacketBytes]{};
alignas(8) std::uint32_t g_calculator_stack[4096]{};

mutex_t g_framebuffer_mutex;
queue_t g_key_queue;
semaphore_t g_calculator_wake;
semaphore_t g_transport_wake;

// This mailbox and lease are protected by g_framebuffer_mutex. While Core 0
// owns a lease, Core 1 can update calculator state but cannot redraw g_lcd.
// New completed renders replace the mailbox; notifications never go stale in
// a bounded FIFO, and an entire transmitted frame uses one immutable image.
FrameReady g_latest_frame{};
bool g_frame_ready = false;
bool g_frame_pending = false;
bool g_frame_leased = false;

std::uint32_t g_frame_sequence = 0;
bool g_reference_valid = false;
bool g_force_keyframe = false;
bool g_waiting_for_key = false;

std::uint32_t clock_millis(void*) {
    return to_ms_since_boot(get_absolute_time());
}

void encode_u16(std::uint8_t* destination, std::uint16_t value) {
    destination[0] = static_cast<std::uint8_t>(value & 0xffu);
    destination[1] = static_cast<std::uint8_t>((value >> 8u) & 0xffu);
}

void encode_u32(std::uint8_t* destination, std::uint32_t value) {
    destination[0] = static_cast<std::uint8_t>(value & 0xffu);
    destination[1] = static_cast<std::uint8_t>((value >> 8u) & 0xffu);
    destination[2] = static_cast<std::uint8_t>((value >> 16u) & 0xffu);
    destination[3] = static_cast<std::uint8_t>((value >> 24u) & 0xffu);
}

void send_bytes(const std::uint8_t* data, int size) {
    stdio_put_string(reinterpret_cast<const char*>(data), size, false, false);
}

void host_chars_available(void*) {
    // The SDK invokes this from its USB worker IRQ; only signal here.
    sem_release(&g_transport_wake);
}

void consume_host_packets() {
    for (int count = 0; count < kHostBytesPerPass; ++count) {
        // Core 0 is the only producer, so a free slot cannot disappear before
        // queue_try_add below. Leave this byte in USB until Core 1 makes room.
        if (g_waiting_for_key && queue_is_full(&g_key_queue)) return;
        const int value = getchar_timeout_us(0);
        if (value < 0) {
            return;
        }

        const std::uint8_t byte = static_cast<std::uint8_t>(value);
        if (g_waiting_for_key) {
            if (queue_try_add(&g_key_queue, &byte)) sem_release(&g_calculator_wake);
            g_waiting_for_key = false;
        } else if (byte == kKeyPacket) {
            g_waiting_for_key = true;
        } else if (byte == kRefreshPacket) {
            g_force_keyframe = true;
        }
    }
}

bool append_dirty_tile(int& packet_offset, int x, int y, int width, int height, bool force) {
    const int record_start = packet_offset;
    packet_offset += kRegionHeaderBytes;
    std::uint32_t hash = 2166136261u;

    // send_dirty_frame holds the lease for the whole frame; no tile-level
    // locks or framebuffer copies are required while its bytes are stable.
    for (int row = 0; row < height; ++row) {
        const int framebuffer_row = (y + row) * calc::kLcdWidth + x;
        for (int column = 0; column < width; ++column) {
            const int index = framebuffer_row + column;
            const calc::Color pixel = g_lcd[index];
            const std::uint8_t low = static_cast<std::uint8_t>(pixel & 0xffu);
            const std::uint8_t high = static_cast<std::uint8_t>((pixel >> 8u) & 0xffu);
            g_tx_packet[packet_offset++] = low;
            g_tx_packet[packet_offset++] = high;
            hash = (hash ^ low) * 16777619u;
            hash = (hash ^ high) * 16777619u;
        }
    }
    const int tile_index = (y / kTileHeight) * kTileColumns + x / kTileWidth;
    const bool changed = force || hash != g_sent_tile_hash[tile_index];
    if (changed) {
        g_sent_tile_hash[tile_index] = hash;
    }

    if (!changed) {
        packet_offset = record_start;
        return false;
    }
    encode_u16(g_tx_packet + record_start, static_cast<std::uint16_t>(x));
    encode_u16(g_tx_packet + record_start + 2, static_cast<std::uint16_t>(y));
    encode_u16(g_tx_packet + record_start + 4, static_cast<std::uint16_t>(width));
    encode_u16(g_tx_packet + record_start + 6, static_cast<std::uint16_t>(height));
    return true;
}

void send_batch(std::uint32_t sequence, std::uint16_t regions, int packet_bytes) {
    for (int index = 0; index < 4; ++index) g_tx_packet[index] = kBatchMagic[index];
    encode_u32(g_tx_packet + 4, sequence);
    encode_u16(g_tx_packet + 8, regions);
    encode_u16(g_tx_packet + 10, 0);
    send_bytes(g_tx_packet, packet_bytes);
}

std::uint32_t calculator_stack_high_water_bytes() {
    std::size_t untouched_words = 0;
    while (untouched_words < sizeof(g_calculator_stack) / sizeof(g_calculator_stack[0]) &&
           g_calculator_stack[untouched_words] == kStackCanary) {
        ++untouched_words;
    }
    return static_cast<std::uint32_t>(sizeof(g_calculator_stack) - untouched_words * sizeof(g_calculator_stack[0]));
}

bool send_dirty_frame(const FrameReady& frame, bool force) {
    std::uint16_t changed_tiles = 0;
    std::uint32_t payload_bytes = 0;
    std::uint16_t batch_regions = 0;
    int batch_offset = kBatchHeaderBytes;

    for (int y = 0; y < calc::kLcdHeight; y += kTileHeight) {
        const int height = y + kTileHeight <= calc::kLcdHeight ? kTileHeight : calc::kLcdHeight - y;
        for (int x = 0; x < calc::kLcdWidth; x += kTileWidth) {
            const int width = x + kTileWidth <= calc::kLcdWidth ? kTileWidth : calc::kLcdWidth - x;
            consume_host_packets();
            if (!stdio_usb_connected()) {
                g_reference_valid = false;
                return false;
            }
            const int tile_bytes = width * height * static_cast<int>(sizeof(calc::Color));
            const int record_bytes = kRegionHeaderBytes + tile_bytes;
            if (batch_regions > 0 && batch_offset + record_bytes > kBatchPacketBytes) {
                send_batch(frame.sequence, batch_regions, batch_offset);
                batch_regions = 0;
                batch_offset = kBatchHeaderBytes;
            }
            if (!append_dirty_tile(batch_offset, x, y, width, height, force)) {
                continue;
            }
            ++batch_regions;
            ++changed_tiles;
            payload_bytes += static_cast<std::uint32_t>(tile_bytes);
        }
    }

    if (batch_regions > 0) {
        send_batch(frame.sequence, batch_regions, batch_offset);
    }

    std::uint8_t end_packet[kEndPacketBytes]{};
    for (int index = 0; index < 4; ++index) {
        end_packet[index] = kEndMagic[index];
    }
    encode_u32(end_packet + 4, frame.sequence);
    encode_u16(end_packet + 8, changed_tiles);
    encode_u16(end_packet + 10, force ? 1u : 0u);
    encode_u32(end_packet + 12, payload_bytes);
    encode_u32(end_packet + 16, frame.render_us);
    encode_u32(end_packet + 20, frame.stack_used);
    send_bytes(end_packet, kEndPacketBytes);
    stdio_flush();

    g_reference_valid = true;
    return stdio_usb_connected();
}

bool take_latest_frame(FrameReady& frame, bool force) {
    // A graph render can hold this mutex for a while. Keep pumping USB input
    // until Core 1 publishes its completion instead of waiting behind it.
    if (!mutex_try_enter(&g_framebuffer_mutex, nullptr)) return false;
    const bool available = g_frame_ready && !g_frame_leased && (force || g_frame_pending);
    if (available) {
        frame = g_latest_frame;
        g_frame_pending = false;
        g_frame_leased = true;
    }
    mutex_exit(&g_framebuffer_mutex);
    return available;
}

void release_frame(bool sent) {
    mutex_enter_blocking(&g_framebuffer_mutex);
    g_frame_leased = false;
    if (!sent) g_frame_pending = true;
    mutex_exit(&g_framebuffer_mutex);
    // A dirty calculator may have deferred rendering until this lease ended.
    sem_release(&g_calculator_wake);
}

[[noreturn]] void usb_transport_main() {
    bool was_connected = false;

    for (;;) {
        const bool connected = stdio_usb_connected();
        if (!connected) {
            was_connected = false;
            g_reference_valid = false;
            g_waiting_for_key = false;
            sem_acquire_timeout_ms(&g_transport_wake, kConnectionPollMs);
            continue;
        }

        if (!was_connected) {
            was_connected = true;
            g_force_keyframe = true;
        }

        consume_host_packets();

        const bool force = g_force_keyframe || !g_reference_valid;
        FrameReady frame{};
        if (take_latest_frame(frame, force)) {
            g_force_keyframe = false;
            const bool sent = send_dirty_frame(frame, force);
            release_frame(sent);
            if (!sent) {
                was_connected = false;
                g_reference_valid = false;
            }
        } else {
            sem_acquire_timeout_ms(&g_transport_wake, kConnectionPollMs);
        }
    }
}

void process_calculator_keys() {
    std::uint8_t raw_key = 0;
    bool removed = false;
    for (int count = 0; count < kKeyQueueCapacity && queue_try_remove(&g_key_queue, &raw_key); ++count) {
        removed = true;
        if (raw_key == 0 || raw_key > static_cast<std::uint8_t>(calc::Key::ExpPower)) {
            continue;
        }
        const calc::Key key = static_cast<calc::Key>(raw_key);
        calc::calc_key_down(key);
        calc::calc_key_up(key);
    }
    if (removed) sem_release(&g_transport_wake);
}

bool render_calculator_frame() {
    mutex_enter_blocking(&g_framebuffer_mutex);
    if (g_frame_leased) {
        mutex_exit(&g_framebuffer_mutex);
        return false;
    }
    const std::uint32_t render_start_us = time_us_32();
    calc::calc_render();
    g_latest_frame.sequence = g_frame_sequence++;
    g_latest_frame.render_us = time_us_32() - render_start_us;
    // Inspect this core's own stack after rendering, never from the transport
    // core while calculator calls could be changing the stack concurrently.
    g_latest_frame.stack_used = calculator_stack_high_water_bytes();
    g_frame_ready = true;
    g_frame_pending = true;
    mutex_exit(&g_framebuffer_mutex);
    sem_release(&g_transport_wake);
    return true;
}

[[noreturn]] void calculator_core_main() {
    calc::Platform platform{};
    platform.display = {g_lcd, calc::kLcdWidth, calc::kLcdHeight};
    platform.clock = {nullptr, clock_millis};
    calc::calc_init(platform);

    render_calculator_frame();
    std::uint32_t last_render_ms = clock_millis(nullptr);
    for (;;) {
        process_calculator_keys();
        calc::calc_tick();

        const std::uint32_t elapsed = clock_millis(nullptr) - last_render_ms;
        std::uint32_t wait_ms = calc::calc_millis_until_tick();
        if (calc::calc_needs_render()) {
            if (elapsed < kRenderIntervalMs) {
                wait_ms = kRenderIntervalMs - elapsed;
            } else if (render_calculator_frame()) {
                last_render_ms = clock_millis(nullptr);
                wait_ms = calc::calc_millis_until_tick();
            } else {
                // The next input or lease release wakes us immediately. The
                // dirty core reports a zero deadline, which must not spin.
                wait_ms = 500;
            }
        }

        if (!queue_is_empty(&g_key_queue)) continue;
        if (wait_ms == UINT32_MAX) sem_acquire_blocking(&g_calculator_wake);
        else sem_acquire_timeout_ms(&g_calculator_wake, wait_ms);
    }
}

}  // namespace

int main() {
    stdio_init_all();
    for (auto& word : g_calculator_stack) word = kStackCanary;
    mutex_init(&g_framebuffer_mutex);
    sem_init(&g_calculator_wake, 0, 1);
    sem_init(&g_transport_wake, 0, 1);
    if (!queue_init(&g_key_queue, sizeof(std::uint8_t), kKeyQueueCapacity)) panic("Key queue allocation failed");
    stdio_set_chars_available_callback(host_chars_available, nullptr);

    multicore_launch_core1_with_stack(calculator_core_main, g_calculator_stack, sizeof(g_calculator_stack));
    usb_transport_main();
}
