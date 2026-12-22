#pragma once

// What a window without the operating system's own frame needs from the operating system.

struct SDL_Window;

namespace kestrel::platform {

// Makes a maximised frameless window exactly as large as the desktop without the taskbar.
// Windows otherwise sizes such a window from the primary display, which is wrong on a second
// display; SDL keeps what is drawn inside the work area either way.
//
// Call once after the window is created. Returns false if the window's native handle could not
// be had or the change could not be installed; the window then still works, and may reach past
// its display when maximised.
[[nodiscard]] bool keep_maximized_to_work_area(SDL_Window* window);

} // namespace kestrel::platform
