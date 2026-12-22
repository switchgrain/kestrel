#pragma once

// What Kestrel shows in its window: for now a dock space and placeholder panes.

#include "app/title_bar.hpp"
#include "ui/tokens.hpp"

struct SDL_GPUDevice;

namespace kestrel::app {

// What the interface needs to know about the window it is drawn in.
struct WindowState {
    ui::Theme theme;
    bool is_maximized;
    bool has_focus;
};

// Builds this frame's interface. Call between ImGui::NewFrame and ImGui::Render.
//
// What the person asks for in the title bar is put in `requests`. The interface carries none of
// it out: the whole style must not be replaced while a frame is being built, and the window's
// state belongs to the event loop.
void build_interface(SDL_GPUDevice* device, const WindowState& window, TitleBarRequests* requests);

} // namespace kestrel::app
