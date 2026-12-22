#include "ui/logo.hpp"

#include "icon_data.hpp"
#include "ui/fonts.hpp"
#include "ui/theme.hpp"

#include <imgui.h>

namespace kestrel::ui {

void logo(float size) {
    // The logo's shapes are on a 32 by 32 grid; see tools/icons/generate.py for where they come from.
    const float side = size * ImGui::GetStyle().FontScaleDpi;
    const float unit = side / 32.0F;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImDrawList* draw_list = ImGui::GetWindowDrawList();

    // The tile, then the ground: the same tile again in sand, cut off above LOGO_GROUND_TOP, so
    // that its two lower corners are the tile's own.
    const ImVec2 corner = ImVec2(at.x + side, at.y + side);
    draw_list->AddRectFilled(at, corner, colour_u32(Colour::brand_blue), LOGO_RADIUS * unit);
    draw_list->PushClipRect(ImVec2(at.x, at.y + LOGO_GROUND_TOP * unit), corner, true);
    draw_list->AddRectFilled(at, corner, colour_u32(Colour::brand_sand), LOGO_RADIUS * unit);
    draw_list->PopClipRect();

    ImVec2 bird[LOGO_BIRD_POINTS];
    for (int point = 0; point < LOGO_BIRD_POINTS; point += 1) {
        bird[point] = ImVec2(at.x + LOGO_BIRD[point][0] * unit, at.y + LOGO_BIRD[point][1] * unit);
    }
    draw_list->AddConcavePolyFilled(bird, LOGO_BIRD_POINTS, colour_u32(Colour::brand_white));

    // The name, in the design system's proportions: four fifths of the tile's height, and three
    // eighths of it away.
    push_text_sized(Text::title, size * 0.8F);
    const float gap = side * 0.375F;
    const ImVec2 word = ImGui::CalcTextSize("Kestrel");
    draw_list->AddText(ImVec2(at.x + side + gap, at.y + (side - ImGui::GetFontSize()) / 2.0F), colour_u32(Colour::ink),
                       "Kestrel");
    pop_text();

    ImGui::Dummy(ImVec2(side + gap + word.x, side));
}

} // namespace kestrel::ui
