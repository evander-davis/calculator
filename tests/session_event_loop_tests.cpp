#include "calc/calculator.hpp"

#include <SDL.h>

#include <chrono>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <thread>
#include <vector>

int run_emulator(int argc, char** argv);

int main(int, char**) {
    namespace fs = std::filesystem;
    using namespace std::chrono_literals;
    SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
    SDL_SetHint(SDL_HINT_RENDER_DRIVER, "software");
    // Initialize on the main thread before the event producer starts. In
    // particular SDL2-compat lazily loads SDL3 during its first API calls.
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_EVENTS) != 0) {
        std::fprintf(stderr, "Dummy video initialization failed: %s\n", SDL_GetError());
        return 1;
    }
    const auto unique = std::chrono::high_resolution_clock::now().time_since_epoch().count();
    const fs::path directory = fs::temp_directory_path() / ("calculator-event-test-" + std::to_string(unique));
    const fs::path snapshot = directory / (sizeof(calc::CalcReal) == sizeof(float)
        ? "session-v1.float.bin" : "session-v1.double.bin");
    std::string folder = directory.u8string();
    char program[] = "calc_emulator";
    char option[] = "--state-dir";
    char* arguments[] = {program, option, folder.data(), nullptr};
    bool idle_saved = false;
    bool events_ok = true;
    std::atomic<bool> finished{false};
    std::thread input([&] {
        std::this_thread::sleep_for(150ms);
        if (finished.load()) { events_ok = false; return; }
        auto key = [&](SDL_Keycode symbol, SDL_Scancode scan) {
            SDL_Event event{};
            event.type = SDL_KEYDOWN;
            event.key.keysym.sym = symbol;
            event.key.keysym.scancode = scan;
            event.key.state = SDL_PRESSED;
            events_ok &= SDL_PushEvent(&event) == 1;
            event = {};
            event.type = SDL_KEYUP;
            event.key.keysym.sym = symbol;
            event.key.keysym.scancode = scan;
            event.key.state = SDL_RELEASED;
            events_ok &= SDL_PushEvent(&event) == 1;
        };
        // Numpad keys exercise real key events without synthesizing text
        // events, which SDL2-compat does not support via SDL_PushEvent.
        key(SDLK_KP_4, SDL_SCANCODE_KP_4);
        key(SDLK_KP_2, SDL_SCANCODE_KP_2);
        // Graph has no blinking input cursor. The save deadline must still
        // wake SDL_WaitEvent; a core-only deadline would never save here.
        key(SDLK_F5, SDL_SCANCODE_F5);
        for (int i = 0; i < 500; ++i) {
            std::error_code error;
            if (fs::file_size(snapshot, error) == calc::kSessionSnapshotSize && !error) {
                idle_saved = true;
                break;
            }
            std::this_thread::sleep_for(10ms);
        }
        SDL_Event quit{};
        quit.type = SDL_QUIT;
        events_ok &= SDL_PushEvent(&quit) == 1;
    });
    const int exit_code = run_emulator(3, arguments);
    finished.store(true);
    input.join();
    SDL_Quit();
    const bool expression_ok = std::strcmp(calc::calc_debug_home_expression(), "42") == 0;
    const bool graph_ok = calc::calc_screen() == calc::Screen::Graph;
    std::error_code ignored;
    fs::remove_all(directory, ignored);
    std::printf("Session event loop: exit=%d, events=%d, idle save=%d, draft=%d, static screen=%d\n",
                exit_code, events_ok, idle_saved, expression_ok, graph_ok);
    return exit_code || !events_ok || !idle_saved || !expression_ok || !graph_ok ? 1 : 0;
}
