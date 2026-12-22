#include "app/run.hpp"

#include "app/arguments.hpp"
#include "base/defer.hpp"
#include "base/log.hpp"
#include "base/types.hpp"
#include "platform/places.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>

#include <algorithm>
#include <exception>
#include <filesystem>
#include <optional>

namespace kestrel::app {

namespace {

// Starts the log file in the settings folder. Kestrel runs without one if it cannot: the console
// still has every line, and a warning says why.
void open_log_file(const Arguments& arguments) {
    std::filesystem::path folder;
    if (arguments.settings_folder) {
        folder = *arguments.settings_folder;
    } else {
        const Result<std::filesystem::path> users_folder = platform::settings_folder();
        if (!users_folder) {
            KESTREL_WARNING("Running without a log file. {}", users_folder.error().message);
            return;
        }
        folder = *users_folder;
    }

    const Result<std::filesystem::path> file = log::open_file(folder);
    if (!file) {
        KESTREL_WARNING("Running without a log file. {}", file.error().message);
    }
}

// Creates Kestrel's window on the primary display. Returns null, after logging why, if SDL cannot.
SDL_Window* create_window() {
    // The size a person sees. On Windows SDL measures a window in real pixels, so on a display
    // scaled to 200 % the window needs twice as many each way.
    constexpr float WIDTH = 1280.0F;
    constexpr float HEIGHT = 800.0F;

    const SDL_DisplayID display = SDL_GetPrimaryDisplay();
    float scale = SDL_GetDisplayContentScale(display);
    if (scale <= 0.0F) {
        scale = 1.0F; // SDL could not tell
    }
    int width = static_cast<int>(WIDTH * scale);
    int height = static_cast<int>(HEIGHT * scale);

    // Keep the window, with its title bar, inside the desktop: a small display scaled up may have
    // fewer pixels than the window asks for.
    SDL_Rect desktop;
    if (SDL_GetDisplayUsableBounds(display, &desktop)) {
        width = std::min(width, desktop.w * 9 / 10);
        height = std::min(height, desktop.h * 9 / 10);
    }

    SDL_Window* window =
        SDL_CreateWindow("Kestrel", width, height, SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY);
    if (window == nullptr) {
        KESTREL_ERROR("Could not create the window: {}", SDL_GetError());
        return nullptr;
    }
    KESTREL_INFO("Opened the window, {} by {} pixels at {} % scale", width, height, static_cast<int>(scale * 100.0F));
    return window;
}

// Returns when the window is closed, or after `frames` turns if that is given.
void run_event_loop(std::optional<int> frames) {
    // With nothing to draw yet, a turn is one wait for an event. The wait ends at once when an
    // event arrives, so the window answers promptly, and otherwise after this long.
    constexpr Sint32 LONGEST_WAIT_MS = 100;

    i64 turns = 0;
    bool running = true;
    while (running) {
        SDL_Event event;
        bool has_event = SDL_WaitEventTimeout(&event, LONGEST_WAIT_MS);
        while (has_event) {
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            }
            has_event = SDL_PollEvent(&event);
        }

        turns += 1;
        if (frames && turns >= *frames) {
            running = false;
        }
    }
    KESTREL_INFO("Left the event loop after {} turns", turns);
}

// Everything Kestrel does, in order. Each thing acquired is released by the KESTREL_DEFER after
// it; they run in reverse order when this function returns, by whichever return.
int start_and_run(std::span<const std::string_view> arguments) {
    const Result<Arguments> parsed = parse_arguments(arguments);
    if (!parsed) {
        KESTREL_ERROR("{}", parsed.error().message);
        return EXIT_BAD_ARGUMENTS;
    }
    log::set_minimum_level(parsed->log_level);

    open_log_file(*parsed);

    // The versions built against, and for SDL also the DLL actually loaded.
    const int sdl = SDL_GetVersion();
    KESTREL_INFO("Kestrel {} (C++ {}, MSVC {})", KESTREL_VERSION, __cplusplus, _MSC_FULL_VER);
    KESTREL_INFO("SDL {}.{}.{} loaded, built against {}.{}.{}; Dear ImGui {}", SDL_VERSIONNUM_MAJOR(sdl),
                 SDL_VERSIONNUM_MINOR(sdl), SDL_VERSIONNUM_MICRO(sdl), SDL_MAJOR_VERSION, SDL_MINOR_VERSION,
                 SDL_MICRO_VERSION, IMGUI_VERSION);

    // Fails if the Dear ImGui that was compiled is not the one these headers describe.
    if (!IMGUI_CHECKVERSION()) {
        KESTREL_ERROR("The Dear ImGui library does not match its headers");
        return EXIT_FAILED;
    }

    if (!SDL_Init(SDL_INIT_VIDEO)) {
        KESTREL_ERROR("Could not start video: {}", SDL_GetError());
        return EXIT_FAILED;
    }
    KESTREL_DEFER { SDL_Quit(); };

    SDL_Window* window = create_window();
    if (window == nullptr) {
        return EXIT_FAILED;
    }
    KESTREL_DEFER { SDL_DestroyWindow(window); };

    run_event_loop(parsed->frames);
    return EXIT_OK;
}

} // namespace

int run(std::span<const std::string_view> arguments) {
    // Closed here and not where it is opened, so that the file is still open when the handler
    // below logs an unexpected failure.
    KESTREL_DEFER { log::close_file(); };

    // The one place where an exception from the standard library or a dependency stops.
    try {
        return start_and_run(arguments);
    } catch (const std::exception& failure) {
        KESTREL_ERROR("Kestrel stopped on an unexpected failure: {}", failure.what());
        return EXIT_FAILED;
    }
}

} // namespace kestrel::app
