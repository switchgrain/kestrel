#include "app/run.hpp"

#include "app/arguments.hpp"
#include "app/frame.hpp"
#include "app/title_bar.hpp"
#include "base/defer.hpp"
#include "base/log.hpp"
#include "base/types.hpp"
#include "platform/frame.hpp"
#include "platform/places.hpp"
#include "ui/fonts.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_events.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_hints.h>
#include <SDL3/SDL_init.h>
#include <SDL3/SDL_log.h>
#include <SDL3/SDL_rect.h>
#include <SDL3/SDL_version.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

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

    // Hidden until the first frame has been attempted, so that it does not appear before Kestrel
    // can draw. The first picture may still be only the background.
    SDL_Window* window = SDL_CreateWindow("Kestrel", width, height,
                                          SDL_WINDOW_RESIZABLE | SDL_WINDOW_HIGH_PIXEL_DENSITY | SDL_WINDOW_HIDDEN |
                                              SDL_WINDOW_BORDERLESS);
    if (window == nullptr) {
        KESTREL_ERROR("Could not create the window: {}", SDL_GetError());
        return nullptr;
    }
    KESTREL_INFO("Opened the window, {} by {} pixels at {} % scale", width, height, static_cast<int>(scale * 100.0F));
    return window;
}

// The scale of the display the window is on: 1 at 100 %. SDL returns 0 when it cannot tell.
float display_scale(SDL_Window* window) {
    const float scale = SDL_GetWindowDisplayScale(window);
    return scale > 0.0F ? scale : 1.0F;
}

// Stops the window being made smaller than its title bar needs: narrower than this, the bar's two
// groups of buttons run into each other and the window's own buttons are covered. The size
// follows the display's scale, so this is called again when that changes.
void set_smallest_size(SDL_Window* window) {
    constexpr float NARROWEST = 640.0F;
    constexpr float SHORTEST = 360.0F;
    const float scale = display_scale(window);
    if (!SDL_SetWindowMinimumSize(window, static_cast<int>(NARROWEST * scale), static_cast<int>(SHORTEST * scale))) {
        KESTREL_WARNING("Could not set the window's smallest size: {}", SDL_GetError());
    }
}

// Draws frames and handles events until the window is closed, or for `frames` turns. `theme` is
// the one already applied. Returns false if a frame could not be drawn.
bool run_event_loop(SDL_Window* window, SDL_GPUDevice* device, std::optional<int> frames, ui::Theme theme) {
    // Dear ImGui needs a few frames after an input to settle: a click opens a menu on the next
    // frame, for instance. So input is followed by this many frames drawn without waiting.
    // Otherwise a turn waits for an event, at most this long, and then draws once.
    constexpr int FRAMES_AFTER_INPUT = 3;
    constexpr Sint32 LONGEST_WAIT_MS = 100;

    i64 turns = 0;
    int frames_owed = FRAMES_AFTER_INPUT;
    bool running = true;
    while (running) {
        SDL_Event event;
        bool has_event = SDL_WaitEventTimeout(&event, frames_owed > 0 ? 0 : LONGEST_WAIT_MS);
        while (has_event) {
            ImGui_ImplSDL3_ProcessEvent(&event);
            if (event.type == SDL_EVENT_QUIT || event.type == SDL_EVENT_WINDOW_CLOSE_REQUESTED) {
                running = false;
            }
            // The window moved to a display of another scale, or its display's scale was changed.
            // No frame is being built here, so the style can be replaced at once.
            if (event.type == SDL_EVENT_WINDOW_DISPLAY_SCALE_CHANGED) {
                const float scale = display_scale(window);
                ui::apply_theme(theme, scale);
                set_smallest_size(window);
                KESTREL_INFO("The display's scale is now {} %", static_cast<int>(scale * 100.0F));
            }
            frames_owed = FRAMES_AFTER_INPUT;
            has_event = SDL_PollEvent(&event);
        }
        if (!running) {
            break; // closed: no frame for a window that is going away
        }

        // What the person asked for in the title bar is carried out here, once the frame is
        // finished: the whole style must not be replaced in the middle of one.
        TitleBarRequests requests;
        if (!draw_frame(window, device, theme, &requests)) {
            return false;
        }
        if (requests.switch_theme) {
            theme = theme == ui::Theme::dark ? ui::Theme::light : ui::Theme::dark;
            ui::apply_theme(theme, display_scale(window));
            frames_owed = FRAMES_AFTER_INPUT;
        }
        if (requests.minimize && !SDL_MinimizeWindow(window)) {
            KESTREL_WARNING("Could not minimise the window: {}", SDL_GetError());
        }
        if (requests.toggle_maximize) {
            const bool is_maximized = (SDL_GetWindowFlags(window) & SDL_WINDOW_MAXIMIZED) != 0;
            if (!(is_maximized ? SDL_RestoreWindow(window) : SDL_MaximizeWindow(window))) {
                KESTREL_WARNING("Could not {} the window: {}", is_maximized ? "restore" : "maximise", SDL_GetError());
            }
        }
        if (requests.close) {
            running = false;
        }
        if (turns == 0) {
            SDL_ShowWindow(window);
        }
        frames_owed = std::max(frames_owed - 1, 0);

        turns += 1;
        if (frames && turns >= *frames) {
            running = false;
        }
    }
    KESTREL_INFO("Left the event loop after {} turns", turns);
    return true;
}

// Sends what SDL itself logs, such as the GPU's debug messages, into Kestrel's log. SDL calls
// this from C code, which an exception must never pass through.
void log_from_sdl(void*, int, SDL_LogPriority priority, const char* message) {
    try {
        if (priority >= SDL_LOG_PRIORITY_ERROR) {
            KESTREL_ERROR("SDL: {}", message);
        } else if (priority >= SDL_LOG_PRIORITY_WARN) {
            KESTREL_WARNING("SDL: {}", message);
        } else {
            KESTREL_DEBUG("SDL: {}", message);
        }
    } catch (const std::exception&) {
    }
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

    SDL_SetLogOutputFunction(log_from_sdl, nullptr);
    // SDL passes on only errors from its GPU code unless asked. Its warnings matter: one of them
    // says that a debug build is running without the GPU's validation.
    SDL_SetLogPriority(SDL_LOG_CATEGORY_GPU, SDL_LOG_PRIORITY_WARN);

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

    // The window has no frame of Windows' own; Kestrel's title bar is its frame. Without the hit
    // test the window could not be moved or resized, so Kestrel does not start without it.
    if (!use_title_bar_as_frame(window)) {
        KESTREL_ERROR("Could not make the title bar the window's frame: {}", SDL_GetError());
        return EXIT_FAILED;
    }
    if (!platform::keep_maximized_to_work_area(window)) {
        KESTREL_WARNING("A maximised window may reach past the screen: Windows refused the change that prevents it");
    }
    set_smallest_size(window);

    // The GPU device. Kestrel's shaders will be SPIR-V for Vulkan and DXIL for Direct3D 12; Dear
    // ImGui's own are DXBC on Direct3D 12. SDL picks the backend; SDL_GPU_DRIVER overrides it.
    // A debug build asks for the GPU's validation; what SDL reports of it arrives through
    // log_from_sdl.
#ifdef NDEBUG
    const bool validate = false;
#else
    const bool validate = true;
#endif
    SDL_GPUDevice* device = SDL_CreateGPUDevice(
        SDL_GPU_SHADERFORMAT_SPIRV | SDL_GPU_SHADERFORMAT_DXBC | SDL_GPU_SHADERFORMAT_DXIL, validate, nullptr);
    if (device == nullptr) {
        KESTREL_ERROR("Could not start the GPU: {}", SDL_GetError());
        return EXIT_FAILED;
    }
    KESTREL_DEFER { SDL_DestroyGPUDevice(device); };

    // Gives the window a swapchain, the pictures that frames are drawn into, on this device.
    if (!SDL_ClaimWindowForGPUDevice(device, window)) {
        KESTREL_ERROR("Could not connect the window to the GPU: {}", SDL_GetError());
        return EXIT_FAILED;
    }
    KESTREL_DEFER { SDL_ReleaseWindowFromGPUDevice(device, window); };
    KESTREL_INFO("Drawing with SDL's {} backend", SDL_GetGPUDeviceDriver(device));

    // Dear ImGui: its context, then the backend that feeds it SDL's input, then the backend that
    // draws it with the GPU device.
    ImGui::CreateContext();
    KESTREL_DEFER { ImGui::DestroyContext(); };

    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr; // Kestrel will keep the layout itself; Dear ImGui must not write imgui.ini
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;

    if (!ui::load_fonts()) {
        KESTREL_ERROR("Could not load Kestrel's fonts");
        return EXIT_FAILED;
    }

    // The design system's sizes and colours. The event loop applies them again when the theme or
    // the display's scale changes.
    ui::apply_theme(parsed->theme, display_scale(window));

    if (!ImGui_ImplSDL3_InitForSDLGPU(window)) {
        KESTREL_ERROR("Could not connect Dear ImGui to the window");
        return EXIT_FAILED;
    }
    KESTREL_DEFER { ImGui_ImplSDL3_Shutdown(); };

    // Dear ImGui's backend has just told SDL to give frameless windows a bare style, for windows
    // of its own that Kestrel does not use. SDL applies that to Kestrel's window the next time it
    // is restored, and Windows then stops snapping it to the screen's edges like other windows.
    if (!SDL_SetHint("SDL_BORDERLESS_WINDOWED_STYLE", "1")) {
        KESTREL_WARNING("The window may not snap to the screen's edges: {}", SDL_GetError());
    }

    ImGui_ImplSDLGPU3_InitInfo drawing = {};
    drawing.Device = device;
    drawing.ColorTargetFormat = SDL_GetGPUSwapchainTextureFormat(device, window);
    drawing.MSAASamples = SDL_GPU_SAMPLECOUNT_1;
    if (drawing.ColorTargetFormat == SDL_GPU_TEXTUREFORMAT_INVALID) {
        KESTREL_ERROR("Could not read the format of the window's pictures: {}", SDL_GetError());
        return EXIT_FAILED;
    }
    if (!ImGui_ImplSDLGPU3_Init(&drawing)) {
        KESTREL_ERROR("Could not connect Dear ImGui to the GPU");
        return EXIT_FAILED;
    }
    KESTREL_DEFER { ImGui_ImplSDLGPU3_Shutdown(); };

    if (!run_event_loop(window, device, parsed->frames, parsed->theme)) {
        return EXIT_FAILED;
    }

    // The GPU works behind the program; this waits for the last frames to finish. It fails if the
    // GPU was lost meanwhile, which must not be reported as a successful run.
    if (!SDL_WaitForGPUIdle(device)) {
        KESTREL_ERROR("The GPU did not finish its work: {}", SDL_GetError());
        return EXIT_FAILED;
    }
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
