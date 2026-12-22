#pragma once

// What Kestrel shows in its window: for now a dock space and placeholder panes.

#include "ui/tokens.hpp"

struct SDL_GPUDevice;

namespace kestrel::app {

// Builds this frame's interface. Call between ImGui::NewFrame and ImGui::Render.
//
// `wanted_theme` holds the theme in use, and is set to the other one when the person chooses it.
// The interface does not apply it: the whole style must not be replaced while a frame is being
// built.
void build_interface(SDL_GPUDevice* device, ui::Theme* wanted_theme);

} // namespace kestrel::app
