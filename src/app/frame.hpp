#pragma once

// One frame of Kestrel: build the interface with Dear ImGui, draw it and present it.

#include "ui/tokens.hpp"

struct SDL_Window;
struct SDL_GPUDevice;

namespace kestrel::app {

// Draws and presents one frame. Call between frames on the main thread, after Dear ImGui and its
// two backends have been started for this window and device.
//
// Returns false, after logging why, when SDL reports that a step failed; Kestrel then stops.
// Dear ImGui's own uploads to the GPU report nothing, so a failure there is not seen here. When
// the window has no picture to draw into, minimised for instance, nothing is presented and that
// is success.
//
// `wanted_theme` holds the theme in use. The interface sets it to the other one when the person
// chooses that; the caller applies it after this returns.
[[nodiscard]] bool draw_frame(SDL_Window* window, SDL_GPUDevice* device, ui::Theme* wanted_theme);

} // namespace kestrel::app
