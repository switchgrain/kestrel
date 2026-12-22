#include "app/title_bar.hpp"

#include "ui/buttons.hpp"
#include "ui/fonts.hpp"
#include "ui/logo.hpp"
#include "ui/theme.hpp"

#include <SDL3/SDL_video.h>
#include <imgui.h>
#include <imgui_internal.h> // BeginViewportSideBar, which Dear ImGui keeps out of imgui.h

namespace kestrel::app {

namespace {

// The frame as the title bar last drew it. build_title_bar writes it while a frame is built, and
// SDL calls hit_test from the window's own thread, which on Windows is the one that builds the
// frames, so the two never run at once.
FrameAreas frame_areas;

// Keeps the item just built as Kestrel's own, so that the hit test does not drag the window by it.
void keep_last_item_clickable() {
    if (frame_areas.clickable_count < FrameAreas::MOST_CLICKABLE) {
        const ImVec2 low = ImGui::GetItemRectMin();
        const ImVec2 high = ImGui::GetItemRectMax();
        frame_areas.clickable[frame_areas.clickable_count] = FrameAreas::Rectangle{low.x, low.y, high.x, high.y};
        frame_areas.clickable_count += 1;
    }
}

// SDL calls this from C code to ask what is under the pointer.
SDL_HitTestResult hit_test(SDL_Window* window, const SDL_Point* point, void*) {
    int width = 0;
    int height = 0;
    if (!SDL_GetWindowSizeInPixels(window, &width, &height)) {
        return SDL_HITTEST_NORMAL;
    }
    return frame_hit(frame_areas, static_cast<float>(point->x), static_cast<float>(point->y), static_cast<float>(width),
                     static_cast<float>(height));
}

} // namespace

SDL_HitTestResult frame_hit(const FrameAreas& areas, float x, float y, float width, float height) {
    // A maximised window has no edges to resize by.
    if (!areas.is_maximized) {
        const bool left = x < areas.resize_border;
        const bool right = x >= width - areas.resize_border;
        const bool top = y < areas.resize_border;
        const bool bottom = y >= height - areas.resize_border;
        if (top && left) {
            return SDL_HITTEST_RESIZE_TOPLEFT;
        }
        if (top && right) {
            return SDL_HITTEST_RESIZE_TOPRIGHT;
        }
        if (bottom && left) {
            return SDL_HITTEST_RESIZE_BOTTOMLEFT;
        }
        if (bottom && right) {
            return SDL_HITTEST_RESIZE_BOTTOMRIGHT;
        }
        if (top) {
            return SDL_HITTEST_RESIZE_TOP;
        }
        if (bottom) {
            return SDL_HITTEST_RESIZE_BOTTOM;
        }
        if (left) {
            return SDL_HITTEST_RESIZE_LEFT;
        }
        if (right) {
            return SDL_HITTEST_RESIZE_RIGHT;
        }
    }

    if (y >= areas.bar_height) {
        return SDL_HITTEST_NORMAL;
    }
    for (int index = 0; index < areas.clickable_count; index += 1) {
        const FrameAreas::Rectangle& area = areas.clickable[index];
        if (x >= area.left && x < area.right && y >= area.top && y < area.bottom) {
            return SDL_HITTEST_NORMAL;
        }
    }
    return SDL_HITTEST_DRAGGABLE;
}

bool use_title_bar_as_frame(SDL_Window* window) {
    return SDL_SetWindowHitTest(window, hit_test, nullptr);
}

void build_title_bar(ui::Theme theme, bool window_is_maximized, bool window_has_focus, TitleBarRequests* requests) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float height = ui::SIZE_TITLEBAR * scale;
    frame_areas.bar_height = height;
    frame_areas.resize_border = 6.0F * scale;
    frame_areas.is_maximized = window_is_maximized;
    frame_areas.clickable_count = 0;

    // A bar across the top of the window that takes its room from everything below it. It has no
    // padding, border or gaps of its own: every item is placed by hand.
    ImGuiViewport* viewport = ImGui::GetMainViewport();
    const ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove |
                                   ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoDocking |
                                   ImGuiWindowFlags_NoFocusOnAppearing;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0F, 0.0F));
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0F);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(0.0F, 0.0F));
    ImGui::PushStyleColor(ImGuiCol_WindowBg, ui::colour(ui::Colour::bg_app));
    const bool is_open = ImGui::BeginViewportSideBar("##title bar", viewport, ImGuiDir_Up, height, flags);
    ImGui::PopStyleColor();
    ImGui::PopStyleVar(3);
    if (!is_open) {
        ImGui::End();
        return;
    }

    const ImVec2 origin = ImGui::GetCursorScreenPos();
    const float gap = ui::SPACE_2 * scale;
    const float small = ui::SIZE_CONTROL_SM;
    const float small_side = small * scale;
    const float small_top = origin.y + (height - small_side) / 2.0F;

    // From the left: the logo, a little further from what follows than the rest.
    constexpr float LOGO_SIZE = 18.0F;
    float x = origin.x + ui::SPACE_3 * scale;
    ImGui::SetCursorScreenPos(ImVec2(x, origin.y + (height - LOGO_SIZE * scale) / 2.0F));
    ui::logo(LOGO_SIZE);
    x = ImGui::GetItemRectMax().x + 2.0F * gap;

    // Save, undo and redo, then show in folder and copy path: two groups 8 px apart, the buttons
    // of a group 2 px apart. They act on a project, which Kestrel cannot open yet.
    struct QuickAccess {
        const char* id;
        ui::Icon icon;
        const char* tooltip;
        float gap_before; // logical pixels
    };
    const QuickAccess quick_access[] = {
        {"save", ui::Icon::save, "Save", 0.0F},
        {"undo", ui::Icon::undo, "Undo", ui::SPACE_0},
        {"redo", ui::Icon::redo, "Redo", ui::SPACE_0},
        {"show in folder", ui::Icon::external, "Show the project in its folder", ui::SPACE_2},
        {"copy path", ui::Icon::copy, "Copy the project's path", ui::SPACE_0},
    };
    for (const QuickAccess& button : quick_access) {
        x += button.gap_before * scale;
        ImGui::SetCursorScreenPos(ImVec2(x, small_top));
        ui::tool_button(button.id, button.icon, button.tooltip, small, false);
        keep_last_item_clickable();
        x += small_side;
    }
    x += gap;

    // The project's name. It is not clickable, so the window is dragged by it too.
    ui::push_text(ui::Text::label);
    const char* project = "No project";
    const float text_height = ImGui::GetFontSize();
    ImGui::GetWindowDrawList()->AddText(ImVec2(x, origin.y + (height - text_height) / 2.0F),
                                        ui::colour_u32(ui::Colour::ink_muted), project);
    ui::pop_text();

    // From the right: the window's own buttons flush with the edge, then the theme, the units and
    // the command palette, 8 px apart.
    float right = origin.x + viewport->Size.x - 3.0F * ui::SIZE_WINDOW_BUTTON * scale;
    ImGui::SetCursorScreenPos(ImVec2(right, origin.y));
    requests->minimize = ui::window_button(ui::WindowButton::minimize, window_has_focus);
    keep_last_item_clickable();
    ImGui::SameLine(0.0F, 0.0F);
    const ui::WindowButton maximize = window_is_maximized ? ui::WindowButton::restore : ui::WindowButton::maximize;
    requests->toggle_maximize = ui::window_button(maximize, window_has_focus);
    keep_last_item_clickable();
    ImGui::SameLine(0.0F, 0.0F);
    requests->close = ui::window_button(ui::WindowButton::close, window_has_focus);
    keep_last_item_clickable();

    // The button shows the theme it switches to: a sun while dark, a moon while light.
    const bool is_dark = theme == ui::Theme::dark;
    right -= gap + small_side;
    ImGui::SetCursorScreenPos(ImVec2(right, small_top));
    requests->switch_theme = ui::tool_button("theme", is_dark ? ui::Icon::sun : ui::Icon::moon,
                                             is_dark ? "Light theme" : "Dark theme", small);
    keep_last_item_clickable();

    // The unit systems. Kestrel has no units yet, so a click changes nothing and SI stays chosen.
    int unit_system = 0;
    const char* const unit_systems[] = {"SI", "Field", "Metric"};
    const float units_width = ui::segmented_width(unit_systems, 3);
    right -= gap + units_width;
    ImGui::SetCursorScreenPos(ImVec2(right, small_top));
    ui::segmented("units", unit_systems, 3, &unit_system, small);
    ImGui::SetCursorScreenPos(ImVec2(right, small_top));
    ImGui::Dummy(ImVec2(units_width, small_side)); // one item over the whole control, for the hit test
    keep_last_item_clickable();

    right -= gap + small_side;
    ImGui::SetCursorScreenPos(ImVec2(right, small_top));
    ui::tool_button("palette", ui::Icon::command, "Find a command, object or setting", small, false);
    keep_last_item_clickable();

    ImGui::End();
}

} // namespace kestrel::app
