#include "app/frame.hpp"

#include "app/interface.hpp"
#include "app/shader_fixture.hpp"
#include "base/log.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_error.h>
#include <SDL3/SDL_gpu.h>
#include <SDL3/SDL_pixels.h>
#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_impl_sdl3.h>
#include <imgui_impl_sdlgpu3.h>

namespace kestrel::app {

bool draw_frame(SDL_Window* window, SDL_GPUDevice* device, ui::Theme theme, TitleBarRequests* requests) {
    ImGui_ImplSDLGPU3_NewFrame();
    ImGui_ImplSDL3_NewFrame();
    ImGui::NewFrame();
    const SDL_WindowFlags window_flags = SDL_GetWindowFlags(window);
    const WindowState state = {
        .theme = theme,
        .is_maximized = (window_flags & SDL_WINDOW_MAXIMIZED) != 0,
        .has_focus = (window_flags & SDL_WINDOW_INPUT_FOCUS) != 0,
    };
    build_interface(device, state, requests);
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
        const ImVec4 background = ui::colour(ui::Colour::bg_viewport);
        target.clear_color = SDL_FColor{background.x, background.y, background.z, background.w};
        target.load_op = SDL_GPU_LOADOP_CLEAR;
        target.store_op = SDL_GPU_STOREOP_STORE;

        SDL_GPURenderPass* pass = SDL_BeginGPURenderPass(commands, &target, 1, nullptr);
        if (pass == nullptr) {
            KESTREL_ERROR("Could not begin drawing the frame: {}", SDL_GetError());
            SDL_SubmitGPUCommandBuffer(commands);
            return false;
        }
        ImGui_ImplSDLGPU3_RenderDrawData(draw_data, commands, pass);
        draw_shader_fixture(commands, pass);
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
