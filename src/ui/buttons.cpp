#include "ui/buttons.hpp"

#include "ui/fonts.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

#include <algorithm>
#include <cmath>

namespace kestrel::ui {

bool tool_button(const char* id, Icon icon, const char* tooltip, float size, bool is_available) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float side = size * scale;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(id, ImVec2(side, side)) && is_available;

    // The button's ground shows what the pointer is doing; the icon is quiet until then.
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    Colour ink = Colour::ink_muted;
    if (!is_available) {
        ink = Colour::ink_faint;
    } else if (ImGui::IsItemActive() || ImGui::IsItemHovered()) {
        const Colour ground = ImGui::IsItemActive() ? Colour::bg_pressed : Colour::bg_hover;
        draw_list->AddRectFilled(at, ImVec2(at.x + side, at.y + side), colour_u32(ground), RADIUS_SM * scale);
        ink = Colour::ink;
    }
    const float inset = (side - SIZE_ICON * scale) / 2.0F;
    draw_icon(draw_list, icon, ImVec2(at.x + inset, at.y + inset), SIZE_ICON, colour_u32(ink));

    ImGui::SetItemTooltip("%s", tooltip);
    return clicked;
}

bool window_button(WindowButton button, bool window_has_focus) {
    struct Look {
        const char* id;
        Icon icon;
        const char* tooltip;
    };
    constexpr Look LOOKS[] = {
        {"minimize", Icon::window_minimize, "Minimise"},
        {"maximize", Icon::window_maximize, "Maximise"},
        {"restore", Icon::window_restore, "Restore down"},
        {"close", Icon::window_close, "Close"},
    };
    const Look& look = LOOKS[static_cast<int>(button)];

    const float scale = ImGui::GetStyle().FontScaleDpi;
    const ImVec2 size(SIZE_WINDOW_BUTTON * scale, SIZE_TITLEBAR * scale);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    const bool clicked = ImGui::InvisibleButton(look.id, size);
    const bool is_held = ImGui::IsItemActive();

    // As Windows draws its own: the close button turns red under the pointer, the others grey.
    ImDrawList* draw_list = ImGui::GetWindowDrawList();
    Colour glyph = window_has_focus ? Colour::ink : Colour::ink_muted;
    if (is_held || ImGui::IsItemHovered()) {
        Colour ground = is_held ? Colour::window_button_pressed : Colour::window_button_hover;
        glyph = Colour::window_button_glyph_hover;
        if (button == WindowButton::close) {
            ground = is_held ? Colour::window_close_pressed : Colour::window_close_hover;
            glyph = Colour::window_close_glyph;
        }
        draw_list->AddRectFilled(at, ImVec2(at.x + size.x, at.y + size.y), colour_u32(ground));
    }

    // On whole pixels and one pixel wide at 100 %, so the glyph's straight lines stay sharp.
    const float glyph_side = SIZE_WINDOW_GLYPH * scale;
    const ImVec2 glyph_at(std::floor(at.x + (size.x - glyph_side) / 2.0F),
                          std::floor(at.y + (size.y - glyph_side) / 2.0F));
    draw_icon(draw_list, look.icon, glyph_at, SIZE_WINDOW_GLYPH, colour_u32(glyph), std::max(1.0F, std::round(scale)));

    ImGui::SetItemTooltip("%s", look.tooltip);
    return clicked;
}

bool segmented(const char* id, const char* const* options, int option_count, int* chosen, float size) {
    const float scale = ImGui::GetStyle().FontScaleDpi;
    const float height = size * scale;
    const float padding = SPACE_2 * scale;
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    // The trough behind all the options is drawn first.
    const float width = segmented_width(options, option_count);
    const ImVec2 at = ImGui::GetCursorScreenPos();
    draw_list->AddRectFilled(at, ImVec2(at.x + width, at.y + height), colour_u32(Colour::bg_trough), RADIUS_SM * scale);

    push_text(Text::label);
    ImGui::PushID(id);
    // Every option is drawn from the choice as it was when this frame began: read again after a
    // click changed it, two options would show as chosen for a frame.
    const int chosen_now = *chosen;
    bool changed = false;
    float x = at.x;
    for (int index = 0; index < option_count; index += 1) {
        const ImVec2 text = ImGui::CalcTextSize(options[index]);
        const float option_width = text.x + 2.0F * padding;
        ImGui::SetCursorScreenPos(ImVec2(x, at.y));
        if (ImGui::InvisibleButton(options[index], ImVec2(option_width, height)) && *chosen != index) {
            *chosen = index;
            changed = true;
        }

        // The chosen option is lifted out of the trough.
        Colour ink = Colour::ink_muted;
        if (chosen_now == index) {
            draw_list->AddRectFilled(ImVec2(x + 1.0F, at.y + 1.0F),
                                     ImVec2(x + option_width - 1.0F, at.y + height - 1.0F),
                                     colour_u32(Colour::bg_raised), RADIUS_SM * scale);
            ink = Colour::ink;
        } else if (ImGui::IsItemHovered()) {
            ink = Colour::ink;
        }
        draw_list->AddText(ImVec2(x + padding, at.y + (height - text.y) / 2.0F), colour_u32(ink), options[index]);
        x += option_width;
    }

    ImGui::PopID();
    pop_text();
    return changed;
}

float segmented_width(const char* const* options, int option_count) {
    const float padding = SPACE_2 * ImGui::GetStyle().FontScaleDpi;
    push_text(Text::label);
    float width = 0.0F;
    for (int index = 0; index < option_count; index += 1) {
        width += ImGui::CalcTextSize(options[index]).x + 2.0F * padding;
    }
    pop_text();
    return width;
}

} // namespace kestrel::ui
