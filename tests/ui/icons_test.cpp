#include "support/check.hpp"
#include "ui/icons.hpp"
#include "ui/ui_tests.hpp"

#include <string_view>

namespace {

namespace ui = kestrel::ui;

void an_icon_is_found_by_its_files_name() {
    KESTREL_CHECK(ui::ICON_COUNT == 182);
    KESTREL_CHECK(std::string_view(ui::ICON_NAMES[static_cast<int>(ui::Icon::chevron_down)]) == "chevron-down");
    // "case" is a word of C++, so the icon is case_; its name is still the file's.
    KESTREL_CHECK(std::string_view(ui::ICON_NAMES[static_cast<int>(ui::Icon::case_)]) == "case");
}

void every_icons_lines_fit_the_buffer_they_are_drawn_from() {
    bool every_line_fits = true;
    bool every_point_is_on_the_grid = true;
    for (int icon = 0; icon < ui::ICON_COUNT; icon += 1) {
        const ui::IconShape& shape = ui::ICONS[icon];
        KESTREL_CHECK(shape.line_count > 0);
        for (int index = 0; index < shape.line_count; index += 1) {
            const ui::IconLine& line = ui::ICON_LINES[shape.first_line + index];
            every_line_fits = every_line_fits && line.point_count >= 1 && line.point_count <= ui::ICON_MOST_POINTS;
            for (int point = 0; point < line.point_count; point += 1) {
                const float* on_grid = ui::ICON_POINTS[line.first_point + point];
                every_point_is_on_the_grid = every_point_is_on_the_grid && on_grid[0] >= 0.0F && on_grid[0] <= 24.0F &&
                                             on_grid[1] >= 0.0F && on_grid[1] <= 24.0F;
            }
        }
    }
    KESTREL_CHECK(every_line_fits);
    KESTREL_CHECK(every_point_is_on_the_grid);
}

void a_cross_is_two_open_lines() {
    // x.svg is "M6 6l12 12M18 6L6 18".
    const ui::IconShape& shape = ui::ICONS[static_cast<int>(ui::Icon::x)];
    KESTREL_CHECK(shape.line_count == 2);
    const ui::IconLine& first = ui::ICON_LINES[shape.first_line];
    KESTREL_CHECK(first.point_count == 2 && !first.is_closed && first.is_stroked && !first.is_filled);
    const float* start = ui::ICON_POINTS[first.first_point];
    const float* end = ui::ICON_POINTS[first.first_point + 1];
    KESTREL_CHECK(start[0] == 6.0F && start[1] == 6.0F && end[0] == 18.0F && end[1] == 18.0F);

    const ui::IconLine& second = ui::ICON_LINES[shape.first_line + 1];
    KESTREL_CHECK(second.point_count == 2 && !second.is_closed && second.is_stroked && !second.is_filled);
    const float* second_start = ui::ICON_POINTS[second.first_point];
    const float* second_end = ui::ICON_POINTS[second.first_point + 1];
    KESTREL_CHECK(second_start[0] == 18.0F && second_start[1] == 6.0F && second_end[0] == 6.0F &&
                  second_end[1] == 18.0F);
}

} // namespace

void test_icons() {
    an_icon_is_found_by_its_files_name();
    every_icons_lines_fit_the_buffer_they_are_drawn_from();
    a_cross_is_two_open_lines();
}
