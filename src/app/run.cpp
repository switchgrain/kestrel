#include "app/run.hpp"

#include "app/arguments.hpp"
#include "app/frame.hpp"
#include "app/settings.hpp"
#include "app/shader_fixture.hpp"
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
#include <string>
#include <string_view>

namespace kestrel::app {

namespace {

// The folder for the log and for what Kestrel remembers between runs, with the log file started
// in it. Kestrel runs without either if it cannot have them: the console still has every line,
// a warning says why, and this returns an empty path.
std::filesystem::path open_settings_folder(const Arguments& arguments) {
    std::filesystem::path folder;
    if (arguments.settings_folder) {
        folder = *arguments.settings_folder;
    } else {
        const Result<std::filesystem::path> users_folder = platform::settings_folder();
        if (!users_folder) {
            KESTREL_WARNING("Running without a log file or settings. {}", users_folder.error().message);
            return {};
        }
        folder = *users_folder;
    }

    // This also creates the folder.
    const Result<std::filesystem::path> file = log::open_file(folder);
    if (!file) {
        KESTREL_WARNING("Running without a log file or settings. {}", file.error().message);
        return {};
    }
    return folder;
}

// Writes where the panes are docked to layout.ini in the settings folder, if there is one.
void save_layout(const std::filesystem::path& settings_folder) {
    if (!settings_folder.empty()) {
        std::size_t size = 0;
        const char* text = ImGui::SaveIniSettingsToMemory(&size);
        write_text_file(settings_folder / "layout.ini", std::string_view(text, size));
    }
    ImGui::GetIO().WantSaveIniSettings = false;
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

// What the event loop shares with redraw_while_resizing.
struct Loop {
    SDL_Window* window = nullptr;
    SDL_GPUDevice* device = nullptr;
    ui::Theme* theme = nullptr; // the one applied now
    bool is_drawing = false;    // a frame is being drawn now
    bool has_failed = false;    // a frame drawn while resizing could not be drawn
    i64 drawn_while_resizing = 0;
};

// Draws a frame the moment the window's size changes. While an edge of the window is dragged,
// Windows runs a loop of its own and the event loop below does not get a turn until the button is
// let go; SDL still calls this, as it raises each event, from inside that loop.
//
// SDL calls this from C code, which an exception must never pass through.
bool redraw_while_resizing(void* userdata, SDL_Event* event) {
    Loop* loop = static_cast<Loop*>(userdata);
    if (event->type != SDL_EVENT_WINDOW_PIXEL_SIZE_CHANGED || loop->is_drawing || loop->has_failed) {
        return true;
    }
    loop->is_drawing = true;
    try {
        // The title bar is not in use while the window changes size, so what it asks for in
        // this frame is dropped.
        TitleBarRequests requests;
        loop->has_failed = !draw_frame(loop->window, loop->device, *loop->theme, &requests);
    } catch (...) {
        loop->has_failed = true;
    }
    loop->is_drawing = false;
    loop->drawn_while_resizing += 1;
    return true; // SDL ignores what a watch returns
}

// Draws frames and handles events until the window is closed, or for `frames` turns. `theme` is
// the one already applied, and is changed when the person switches it. The layout is saved to
// `settings_folder`, if that is not empty, a few seconds after the person changes it. Returns
// false if a frame could not be drawn.
bool run_event_loop(SDL_Window* window, SDL_GPUDevice* device, std::optional<int> frames, ui::Theme* theme,
                    const std::filesystem::path& settings_folder) {
    // Dear ImGui needs a few frames after an input to settle: a click opens a menu on the next
    // frame, for instance. So input is followed by this many frames drawn without waiting.
    // Otherwise a turn waits for an event, at most this long, and then draws once.
    constexpr int FRAMES_AFTER_INPUT = 3;
    constexpr Sint32 LONGEST_WAIT_MS = 100;

    Loop loop = {.window = window, .device = device, .theme = theme};
    if (!SDL_AddEventWatch(redraw_while_resizing, &loop)) {
        KESTREL_WARNING("The window will not be redrawn while it is resized: {}", SDL_GetError());
    }
    KESTREL_DEFER { SDL_RemoveEventWatch(redraw_while_resizing, &loop); };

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
                ui::apply_theme(*theme, scale);
                set_smallest_size(window);
                KESTREL_INFO("The display's scale is now {} %", static_cast<int>(scale * 100.0F));
            }
            frames_owed = FRAMES_AFTER_INPUT;
            has_event = SDL_PollEvent(&event);
        }
        if (loop.has_failed) {
            break;
        }
        if (!running) {
            break; // closed: no frame for a window that is going away
        }

        // What the person asked for in the title bar is carried out here, once the frame is
        // finished: the whole style must not be replaced in the middle of one.
        TitleBarRequests requests;
        loop.is_drawing = true;
        const bool was_drawn = draw_frame(window, device, *theme, &requests);
        loop.is_drawing = false;
        if (!was_drawn) {
            return false;
        }
        if (requests.switch_theme) {
            *theme = *theme == ui::Theme::dark ? ui::Theme::light : ui::Theme::dark;
            ui::apply_theme(*theme, display_scale(window));
            frames_owed = FRAMES_AFTER_INPUT;
        }
        // Dear ImGui asks for this a few seconds after a pane is moved or resized, so that a
        // Kestrel that later stops badly has still kept the layout.
        if (ImGui::GetIO().WantSaveIniSettings) {
            save_layout(settings_folder);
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
    KESTREL_INFO("Left the event loop after {} turns and {} frames drawn while resizing", turns,
                 loop.drawn_while_resizing);
    // The watch can also fail after the loop's last look at it, when the window is maximised
    // for instance. draw_frame has logged why, unless it threw.
    if (loop.has_failed) {
        KESTREL_ERROR("A frame could not be drawn while the window's size changed");
        return false;
    }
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

    const std::filesystem::path settings_folder = open_settings_folder(*parsed);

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

    // Kestrel without a window, for programs that will drive it. Nothing can drive it yet, so
    // it only shows that Kestrel starts this far without video or a GPU.
    if (parsed->headless) {
        KESTREL_INFO("Running headless, with no window and no GPU. There is nothing to run yet");
        return EXIT_OK;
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

    // The GPU device. Kestrel's shaders are SPIR-V for Vulkan and DXIL for Direct3D 12; Dear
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
    io.IniFilename = nullptr; // Kestrel keeps the layout itself; Dear ImGui must not write imgui.ini
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard | ImGuiConfigFlags_DockingEnable;

    if (!ui::load_fonts()) {
        KESTREL_ERROR("Could not load Kestrel's fonts");
        return EXIT_FAILED;
    }

    // What the last run left: the theme, unless the command line names one, and where the panes
    // were docked. Without a layout the interface builds the default one in its first frame.
    Settings settings;
    if (!settings_folder.empty()) {
        if (const std::optional<std::string> text = read_text_file(settings_folder / "settings.txt")) {
            settings = parse_settings(*text);
        }
        if (const std::optional<std::string> layout = read_text_file(settings_folder / "layout.ini")) {
            ImGui::LoadIniSettingsFromMemory(layout->data(), layout->size());
            KESTREL_INFO("Read the layout of the last run");
        }
    }
    if (parsed->theme) {
        settings.theme = *parsed->theme;
    }
    KESTREL_INFO("Using the {} theme", settings.theme == ui::Theme::light ? "light" : "dark");

    // The design system's sizes and colours. The event loop applies them again when the theme or
    // the display's scale changes.
    ui::apply_theme(settings.theme, display_scale(window));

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

    if (!create_shader_fixture(device, drawing.ColorTargetFormat)) {
        return EXIT_FAILED;
    }
    KESTREL_DEFER { destroy_shader_fixture(device); };

    if (!run_event_loop(window, device, parsed->frames, &settings.theme, settings_folder)) {
        return EXIT_FAILED;
    }

    // The GPU works behind the program; this waits for the last frames to finish. It fails if the
    // GPU was lost meanwhile, which must not be reported as a successful run.
    if (!SDL_WaitForGPUIdle(device)) {
        KESTREL_ERROR("The GPU did not finish its work: {}", SDL_GetError());
        return EXIT_FAILED;
    }

    // Kept for the next run. A run that failed above keeps what it last saved.
    if (!settings_folder.empty()) {
        save_layout(settings_folder);
        write_text_file(settings_folder / "settings.txt", settings_text(settings));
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
