#include "ui/icons.hpp"

#include "ui/theme.hpp"

namespace kestrel::ui {

void draw_icon(ImDrawList* draw_list, Icon icon, ImVec2 at, float size, ImU32 colour, float line_width) {
    // The icons are drawn on a 24 by 24 grid with lines 1.75 units wide. At a size of 24 and
    // above the design system thins them to 1.5. That rule is about the logical size: a 16 pixel
    // icon on a display at 150 % is 24 real pixels and keeps its 1.75.
    const float unit = size * ImGui::GetStyle().FontScaleDpi / 24.0F;
    const float width = line_width > 0.0F ? line_width : (size >= 24.0F ? 1.5F : 1.75F) * unit;

    const IconShape& shape = ICONS[static_cast<int>(icon)];
    for (int index = 0; index < shape.line_count; index += 1) {
        const IconLine& line = ICON_LINES[shape.first_line + index];

        ImVec2 points[ICON_MOST_POINTS];
        for (int point = 0; point < line.point_count; point += 1) {
            const float* on_grid = ICON_POINTS[line.first_point + point];
            points[point] = ImVec2(at.x + on_grid[0] * unit, at.y + on_grid[1] * unit);
        }

        if (line.is_dot) {
            draw_list->AddCircleFilled(points[0], width / 2.0F, colour);
            continue;
        }
        if (line.is_filled) {
            draw_list->AddConvexPolyFilled(points, line.point_count, colour);
        }
        if (line.is_stroked) {
            draw_list->AddPolyline(points, line.point_count, colour, width, line.is_closed ? ImDrawFlags_Closed : 0);
            // SVG gives an open line round ends; Dear ImGui's lines end square.
            if (!line.is_closed) {
                draw_list->AddCircleFilled(points[0], width / 2.0F, colour);
                draw_list->AddCircleFilled(points[line.point_count - 1], width / 2.0F, colour);
            }
        }
    }
}

void icon(Icon icon, float size, Colour colour) {
    const float pixels = size * ImGui::GetStyle().FontScaleDpi;
    const ImVec2 at = ImGui::GetCursorScreenPos();
    ImGui::Dummy(ImVec2(pixels, pixels));
    if (ImGui::IsItemVisible()) { // not scrolled out of sight
        draw_icon(ImGui::GetWindowDrawList(), icon, at, size, ImGui::GetColorU32(ui::colour(colour)));
    }
}

} // namespace kestrel::ui
