// Exercise the real transport code with deterministic Pico API substitutes.
// Transfer callbacks model interleavings; these tests do not measure USB
// timing, IRQ behavior, battery consumption, or on-device multicore races.
#define main firmware_main
#include "../firmware/tether_main.cpp"
#undef main
#include <algorithm>
#include <cstring>
#include <cstdio>
#include <string>

namespace {
int failures = 0, checks = 0;
calc::Platform test_platform{};
std::vector<calc::Color> expected_frame;
int injected = 0;

void check(bool value, const char* text) {
    ++checks;
    if (!value) { ++failures; std::printf("FAIL: %s\n", text); }
}
unsigned u16(std::size_t offset) { return mock_tx[offset] | (unsigned(mock_tx[offset + 1]) << 8); }
unsigned u32(std::size_t offset) { return u16(offset) | (u16(offset + 2) << 16); }

void reset() {
    mock_rx.clear();
    mock_tx.clear();
    mock_connected = true;
    mock_write_hook = nullptr;
    mock_clock_us = 0;
    g_key_queue.data.clear();
    queue_init(&g_key_queue, 1, kKeyQueueCapacity);
    sem_init(&g_calculator_wake, 0, 1);
    sem_init(&g_transport_wake, 0, 1);
    g_latest_frame = {};
    g_frame_sequence = 0;
    g_frame_ready = g_frame_pending = g_frame_leased = false;
    g_reference_valid = g_force_keyframe = g_waiting_for_key = false;
    for (auto& value : g_calculator_stack) value = kStackCanary;
    std::memset(g_sent_tile_hash, 0, sizeof(g_sent_tile_hash));
    test_platform = {};
    test_platform.display = {g_lcd, calc::kLcdWidth, calc::kLcdHeight};
    test_platform.clock = {nullptr, clock_millis};
    calc::calc_init(test_platform);
}

void verify_wire(const FrameReady& frame, unsigned tiles, const std::vector<calc::Color>& expected) {
    std::vector<calc::Color> decoded(calc::kLcdWidth * calc::kLcdHeight);
    std::size_t offset = 0;
    unsigned records = 0, payload = 0;
    bool ended = false;
    while (offset < mock_tx.size()) {
        if (std::memcmp(mock_tx.data() + offset, "CBAT", 4) == 0) {
            check(u32(offset + 4) == frame.sequence, "every batch uses claimed generation");
            const unsigned count = u16(offset + 8);
            offset += 12;
            for (unsigned i = 0; i < count; ++i) {
                const unsigned x = u16(offset), y = u16(offset + 2), w = u16(offset + 4), h = u16(offset + 6);
                offset += 8;
                check(x + w <= 320 && y + h <= 240 && w == 16 && h == 16, "tile bounds remain protocol-compatible");
                for (unsigned row = 0; row < h; ++row) {
                    for (unsigned col = 0; col < w; ++col) {
                        decoded[(y + row) * 320 + x + col] = u16(offset);
                        offset += 2;
                    }
                }
                ++records;
                payload += w * h * 2;
            }
        } else if (std::memcmp(mock_tx.data() + offset, "CEND", 4) == 0) {
            check(u32(offset + 4) == frame.sequence && u16(offset + 8) == tiles && u32(offset + 12) == payload,
                  "frame summary matches transmitted records");
            check(u32(offset + 16) == frame.render_us && u32(offset + 20) == frame.stack_used,
                  "frame telemetry belongs to the claimed image");
            offset += 24;
            ended = true;
        } else {
            check(false, "stream has known packet magic");
            break;
        }
    }
    check(ended && offset == mock_tx.size() && records == tiles, "exact protocol packet length and end marker");
    if (tiles == kTileCount) check(decoded == expected, "reconstructed keyframe is exactly one rendered image");
}

void inject_input_during_send() {
    if (injected++) return;
    mock_rx.push_back('K');
    mock_rx.push_back(static_cast<std::uint8_t>(calc::Key::Digit7));
    consume_host_packets();
    process_calculator_keys();
    check(std::strcmp(calc::calc_debug_home_expression(), "7") == 0, "calculator accepts input while transport owns framebuffer");
    check(calc::calc_needs_render(), "input leaves deferred render pending");
    check(!render_calculator_frame(), "lease prevents redraw during USB packet writes");
    check(std::equal(expected_frame.begin(), expected_frame.end(), g_lcd), "deferred redraw leaves transmitted pixels immutable");
    // Model deeper stack use after publication; CEND must retain the
    // already-published measurement instead of scanning this active stack.
    g_calculator_stack[1000] = 0;
}

void disconnect_during_send() {
    mock_connected = false;
    mock_write_hook = nullptr;
}
}  // namespace

int main() {
    reset();
    FrameReady frame{};
    check(!take_latest_frame(frame, true), "connection cannot transmit uninitialized pixels");
    check(render_calculator_frame(), "initial frame renders");
    mutex_enter_blocking(&g_framebuffer_mutex);
    check(!take_latest_frame(frame, true) && g_frame_pending && !g_frame_leased,
          "busy framebuffer defers transport without consuming pending publication");
    mock_rx.push_back('K');
    mock_rx.push_back(static_cast<std::uint8_t>(calc::Key::Digit1));
    consume_host_packets();
    check(g_key_queue.data.size() == 1 && mock_rx.empty(), "USB input pumping continues during a busy render");
    mutex_exit(&g_framebuffer_mutex);
    check(take_latest_frame(frame, false), "published frame remains claimable after render contention ends");
    release_frame(true);
    reset();
    check(render_calculator_frame(), "fresh initial frame renders after contention test");
    expected_frame.assign(g_lcd, g_lcd + 320 * 240);
    check(take_latest_frame(frame, true), "transport can lease a completed frame");
    check(!take_latest_frame(frame, true), "a leased frame cannot be claimed twice");
    injected = 0;
    mock_write_hook = inject_input_during_send;
    check(send_dirty_frame(frame, true), "keyframe sends while calculator input continues");
    mock_write_hook = nullptr;
    verify_wire(frame, 300, expected_frame);
    release_frame(true);
    check(g_calculator_wake.count == 1, "lease release signals calculator once");
    check(render_calculator_frame() && take_latest_frame(frame, false),
          "deferred input renders and publishes immediately after lease");
    check(frame.sequence == 1, "deferred render creates the next generation");
    release_frame(true);
    for (int i = 0; i < 20; ++i) {
        calc::calc_key_down(calc::Key::Digit1);
        check(render_calculator_frame(), "unclaimed render publishes without queue capacity loss");
    }
    check(g_transport_wake.count == 1 && take_latest_frame(frame, false) && frame.sequence == 21,
          "binary wake coalesces while mailbox retains newest generation");
    expected_frame.assign(g_lcd, g_lcd + 320 * 240);
    mock_tx.clear();
    mock_write_hook = disconnect_during_send;
    check(!send_dirty_frame(frame, true) && !g_reference_valid, "disconnect aborts transfer and invalidates reference");
    release_frame(false);
    check(!g_frame_leased && g_frame_pending, "failed transfer releases lease and preserves pending image");
    mock_connected = true;
    mock_tx.clear();
    check(take_latest_frame(frame, true), "reconnection can reclaim current complete image");
    check(send_dirty_frame(frame, true), "reconnection keyframe completes");
    verify_wire(frame, 300, expected_frame);
    release_frame(true);
    mock_tx.clear();
    check(take_latest_frame(frame, true), "explicit refresh can claim an unchanged image");
    check(send_dirty_frame(frame, false), "unchanged image supports zero-tile acknowledgment");
    verify_wire(frame, 0, {});
    release_frame(true);

    reset();
    g_frame_sequence = UINT32_MAX;
    check(render_calculator_frame() && take_latest_frame(frame, false) && frame.sequence == UINT32_MAX,
          "last sequence value can be published");
    release_frame(true);
    check(render_calculator_frame() && take_latest_frame(frame, false) && frame.sequence == 0,
          "sequence wrap retains a pending frame without equality ambiguity");
    release_frame(true);

    reset();
    std::string input;
    for (int i = 0; i < 40; ++i) {
        input += static_cast<char>('1' + i % 9);
        mock_rx.push_back('K');
        mock_rx.push_back(static_cast<std::uint8_t>(calc::Key::Digit1) + i % 9);
    }
    consume_host_packets();
    consume_host_packets();
    check(g_key_queue.data.size() == 32 && g_waiting_for_key && !mock_rx.empty(),
          "full key queue backpressures USB before consuming the next value");
    process_calculator_keys();
    consume_host_packets();
    process_calculator_keys();
    check(input == calc::calc_debug_home_expression() && mock_rx.empty() && g_key_queue.data.empty(),
          "backpressure preserves all key bytes in order");
    reset();
    for (int i = 0; i < 1000; ++i) mock_rx.push_back('R');
    consume_host_packets();
    check(mock_rx.size() == 1000 - kHostBytesPerPass && g_force_keyframe,
          "host byte budget prevents receive flood starving other work");
    std::printf("Firmware transport: %d checks, %d failures\n", checks, failures);
    return failures ? 1 : 0;
}
