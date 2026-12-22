#pragma once

// Kestrel's own title bar, and the hit test that lets Windows move and resize a window that has no
// frame of the operating system's.
//
//   +-------------------------------------------------------------------------------------------+
//   | [logo] Kestrel  [save][undo][redo] [folder][copy]  project      [palette] SI Field Metric  |
//   |                                                                          [theme] _ [] x     |
//   +-------------------------------------------------------------------------------------------+
//
// The bar is where the window is dragged. SDL asks, through the hit test, what is under the
// pointer: a button is Kestrel's, a thin border round the window's edge resizes it, and the rest
// of the bar drags it. Windows then does the moving, the snapping and the double-click to
// maximise itself, as for its own title bars.

#include "ui/tokens.hpp"

#include <SDL3/SDL_video.h>

namespace kestrel::app {

// What the person asked for in the title bar while a frame was built. The event loop carries
// these out once the frame is finished.
struct TitleBarRequests {
    bool switch_theme = false;
    bool minimize = false;
    bool toggle_maximize = false;
    bool close = false;
};

// The parts of the window's frame, in the window's pixels, as the title bar last drew them.
struct FrameAreas {
    struct Rectangle {
        float left, top, right, bottom;
    };
    static constexpr int MOST_CLICKABLE = 32;

    float bar_height = 0.0F;    // the title bar's
    float resize_border = 0.0F; // the width of the edge that resizes the window
    bool is_maximized = false;
    Rectangle clickable[MOST_CLICKABLE] = {}; // the bar's buttons, which are Kestrel's to handle
    int clickable_count = 0;
};

// What is at (`x`, `y`) of a window `width` by `height`: an edge or corner that resizes it, the
// title bar that drags it, or something of Kestrel's own. Corners win over edges, the edges over
// the bar, and a maximised window has no edges.
[[nodiscard]] SDL_HitTestResult frame_hit(const FrameAreas& areas, float x, float y, float width, float height);

// Hands the window's hit test to SDL. Call once, after the window is created. Returns false, with
// the reason in SDL_GetError, if SDL refuses; the window then cannot be dragged or resized.
[[nodiscard]] bool use_title_bar_as_frame(SDL_Window* window);

// Builds the title bar across the top of the window. Call between ImGui::NewFrame and
// ImGui::Render, before the dock space, which takes the room the bar leaves.
//
// The save, undo, redo, folder, copy, palette and units controls are shown and do nothing yet.
void build_title_bar(ui::Theme theme, bool window_is_maximized, bool window_has_focus, TitleBarRequests* requests);

} // namespace kestrel::app
