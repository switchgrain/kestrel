#pragma once

// The shader fixture: one triangle drawn by a shader of Kestrel's own, shader_fixture.slang, in
// the window beside Dear ImGui's drawing. It proves the path from a .slang file to pixels on
// Direct3D 12 and on Vulkan. The 3D view replaces it.
//
// There is one fixture, kept in shader_fixture.cpp. Every function here is for the main thread.

#include <SDL3/SDL_gpu.h>

namespace kestrel::app {

// Makes the fixture's shaders and pipeline for pictures of `target_format`. Returns false, after
// logging why, if the GPU refuses any of them. Call once, after the device has the window.
[[nodiscard]] bool create_shader_fixture(SDL_GPUDevice* device, SDL_GPUTextureFormat target_format);

// Releases what create_shader_fixture made. Call before the device is destroyed.
void destroy_shader_fixture(SDL_GPUDevice* device);

// A Dear ImGui item `size` by `size`, in the design system's pixels, that marks where this
// frame's triangle goes. Call inside a Dear ImGui window while the frame is built. A frame in
// which this is not called, or in which any of the item is scrolled out of sight, draws no triangle.
void shader_fixture(float size);

// Draws the triangle where shader_fixture marked it this frame, if it did. Call inside the render
// pass, after Dear ImGui's drawing, so that the triangle is on top.
void draw_shader_fixture(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass);

} // namespace kestrel::app
