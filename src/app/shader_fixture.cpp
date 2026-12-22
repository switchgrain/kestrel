#include "app/shader_fixture.hpp"

#include "base/defer.hpp"
#include "base/log.hpp"
#include "shader_data.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_error.h>
#include <imgui.h>

namespace kestrel::app {

namespace {

SDL_GPUGraphicsPipeline* pipeline = nullptr;

// Where the triangle goes, in the window's pixels, and the Dear ImGui frame that was marked in.
// A mark is good for its own frame only: a frame that has no picture to draw into must not
// leave its mark for the next.
int marked_frame = -1;
SDL_GPUViewport item = {};

// Makes one shader from the compiled form the device takes. Direct3D 12 takes DXIL and Vulkan
// takes SPIR-V. Returns null, after logging why, if the GPU refuses it.
SDL_GPUShader* create_shader(SDL_GPUDevice* device, const ShaderCode& code) {
    const bool takes_dxil = (SDL_GetGPUShaderFormats(device) & SDL_GPU_SHADERFORMAT_DXIL) != 0;
    SDL_GPUShaderCreateInfo info = {};
    info.code = takes_dxil ? code.dxil : code.spirv;
    info.code_size = static_cast<size_t>(takes_dxil ? code.dxil_size : code.spirv_size);
    info.entrypoint = code.entry;
    info.format = takes_dxil ? SDL_GPU_SHADERFORMAT_DXIL : SDL_GPU_SHADERFORMAT_SPIRV;
    info.stage = code.is_fragment ? SDL_GPU_SHADERSTAGE_FRAGMENT : SDL_GPU_SHADERSTAGE_VERTEX;
    info.num_uniform_buffers = static_cast<Uint32>(code.uniform_buffers);
    SDL_GPUShader* shader = SDL_CreateGPUShader(device, &info);
    if (shader == nullptr) {
        KESTREL_ERROR("Could not make the shader {} from its {}: {}", code.entry, takes_dxil ? "DXIL" : "SPIR-V",
                      SDL_GetError());
    }
    return shader;
}

} // namespace

bool create_shader_fixture(SDL_GPUDevice* device, SDL_GPUTextureFormat target_format) {
    // The pipeline keeps what it needs of the shaders, so they are released when this returns.
    SDL_GPUShader* vertex = create_shader(device, FIXTURE_VERTEX);
    if (vertex == nullptr) {
        return false;
    }
    KESTREL_DEFER { SDL_ReleaseGPUShader(device, vertex); };
    SDL_GPUShader* fragment = create_shader(device, FIXTURE_FRAGMENT);
    if (fragment == nullptr) {
        return false;
    }
    KESTREL_DEFER { SDL_ReleaseGPUShader(device, fragment); };

    // The triangle's corners are in the shader, so the pipeline has no vertex buffers. It draws
    // into one picture, without blending or a depth buffer.
    SDL_GPUColorTargetDescription target = {};
    target.format = target_format;
    SDL_GPUGraphicsPipelineCreateInfo info = {};
    info.vertex_shader = vertex;
    info.fragment_shader = fragment;
    info.primitive_type = SDL_GPU_PRIMITIVETYPE_TRIANGLELIST;
    info.target_info.color_target_descriptions = &target;
    info.target_info.num_color_targets = 1;
    pipeline = SDL_CreateGPUGraphicsPipeline(device, &info);
    if (pipeline == nullptr) {
        KESTREL_ERROR("Could not make the shader fixture's pipeline: {}", SDL_GetError());
        return false;
    }
    KESTREL_INFO("Made the shader fixture from {} and {}", FIXTURE_VERTEX.entry, FIXTURE_FRAGMENT.entry);
    return true;
}

void destroy_shader_fixture(SDL_GPUDevice* device) {
    SDL_ReleaseGPUGraphicsPipeline(device, pipeline);
    pipeline = nullptr;
}

void shader_fixture(float size) {
    const float side = size * ImGui::GetStyle().FontScaleDpi;
    ImGui::Dummy(ImVec2(side, side));
    const ImVec2 low = ImGui::GetItemRectMin();
    const ImVec2 high = ImGui::GetItemRectMax();

    // Only an item wholly inside what its pane shows is marked: SDL's validation refuses a
    // viewport that reaches past the window's picture, and a triangle cut off by its pane would need a
    // scissor as well. So the triangle is not drawn while it is partly scrolled out of sight.
    const ImVec2 clip_low = ImGui::GetWindowDrawList()->GetClipRectMin();
    const ImVec2 clip_high = ImGui::GetWindowDrawList()->GetClipRectMax();
    if (low.x < clip_low.x || low.y < clip_low.y || high.x > clip_high.x || high.y > clip_high.y) {
        return;
    }
    item = SDL_GPUViewport{low.x, low.y, high.x - low.x, high.y - low.y, 0.0F, 1.0F};
    marked_frame = ImGui::GetFrameCount();
}

void draw_shader_fixture(SDL_GPUCommandBuffer* commands, SDL_GPURenderPass* pass) {
    if (marked_frame != ImGui::GetFrameCount()) {
        return;
    }

    // The triangle fills the item. Dear ImGui's backend leaves the scissor at the whole picture.
    SDL_BindGPUGraphicsPipeline(pass, pipeline);
    SDL_SetGPUViewport(pass, &item);
    const ImVec4 colour = ui::colour(ui::Colour::brand_blue);
    SDL_PushGPUFragmentUniformData(commands, 0, &colour, sizeof(colour)); // FixtureLook in the shader
    SDL_DrawGPUPrimitives(pass, 3, 1, 0, 0);
}

} // namespace kestrel::app
