#include "app/frame.hpp"

#include "base/log.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_pixels.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

namespace kestrel::app {

namespace {

// What Kestrel shows until it has panes: one window saying what is running.
void build_interface(SDL_GPUDevice* device) {
    ImGui::SetNextWindowPos(ImVec2(24.0F, 24.0F), ImGuiCond_FirstUseEver);
    ImGui::Begin("Kestrel");
    ImGui::Text("Kestrel %s", KESTREL_VERSION);
    ImGui::Text("Dear ImGui %s, drawn by SDL's %s backend", IMGUI_VERSION, SDL_GetGPUDeviceDriver(device));
    ImGui::Text("%.1f ms a frame", 1000.0F / ImGui::GetIO().Framerate);
    ImGui::End();
}

} // namespace

bool draw_frame(SDL_Window* window, SDL_GPUDevice* device) {
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    build_interface(device);
    ImGui::Render();
    ImDrawData* draw_data = ImGui::GetDrawData();

    // A command buffer must be either submitted or cancelled; every path below does one of them.
    // SDL allows cancelling only before the window's picture has been acquired.
    SDL_GPUCommandBuffer* commands = SDL_AcquireGPUCommandBuffer(device);
    if (commands == nullptr) {
        KESTREL_ERROR("Could not get a GPU command buffer: {}", SDL_GetError());
        return false;
    }

    // Waits until the window has a picture free to draw into, which is what paces the frames to
    // the display. The picture belongs to SDL; it is null when the window has none, minimised for
    // instance.
    SDL_GPUTexture* picture = nullptr;
    if (!SDL_WaitAndAcquireGPUSwapchainTexture(commands, window, &picture, nullptr, nullptr)) {
        KESTREL_ERROR("Could not get the window's picture to draw into: {}", SDL_GetError());
        SDL_CancelGPUCommandBuffer(commands);
        return false;
    }

    if (picture != nullptr) {
        // Uploads the interface's vertices. It needs the command buffer and must come before the
        // render pass begins.
        ImGui_ImplSDLGPU3_PrepareDrawData(draw_data, commands);

        SDL_GPUColorTargetInfo target = {};
        target.texture = picture;
        target.clear_color = SDL_FColor{0.09F, 0.10F, 0.12F, 1.0F};
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
        if (pass == nullptr) {
            KESTREL_ERROR("Could not begin drawing the frame: {}", SDL_GetError());
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        ImGui_ImplSDLGPU3_RenderDrawData(draw_data, commands, pass);
        SDL_EndGPURenderPass(pass);
        KESTREL_DEBUG("Drew a frame");
    }

    if (!SDL_SubmitGPUCommandBuffer(commands)) {
        KESTREL_ERROR("Could not submit the frame to the GPU: {}", SDL_GetError());
        return false;
    }
    return true;
}

} // namespace kestrel::app
