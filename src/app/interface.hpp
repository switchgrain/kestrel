#pragma once

// What Kestrel shows in its window: for now a dock space and placeholder panes.

struct SDL_GPUDevice;

namespace kestrel::app {

// Builds this frame's interface. Call between ImGui::NewFrame and ImGui::Render.
void build_interface(SDL_GPUDevice* device);

} // namespace kestrel::app
