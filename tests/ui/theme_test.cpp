#include "support/check.hpp"
#include "ui/fonts.hpp"
#include "ui/theme.hpp"
#include "ui/ui_tests.hpp"

#include <cmath>

namespace {

namespace ui = kestrel::ui;

bool is_colour(ImVec4 colour, int red, int green, int blue, int alpha) {
    const auto matches = [](float part, int expected) {
        return std::abs(part - static_cast<float>(expected) / 255.0F) < 0.0001F;
    };
    return matches(colour.x, red) && matches(colour.y, green) && matches(colour.z, blue) && matches(colour.w, alpha);
}

void a_colour_is_read_as_red_green_blue_alpha() {
    // tokens.json gives bg-panel as #15181c in dark and #e6e9ed in light.
    KESTREL_CHECK(is_colour(ui::colour_in(ui::Theme::dark, ui::Colour::bg_panel), 0x15, 0x18, 0x1c, 0xff));
    KESTREL_CHECK(is_colour(ui::colour_in(ui::Theme::light, ui::Colour::bg_panel), 0xe6, 0xe9, 0xed, 0xff));

    // bg-hover is #ffffff0f in dark: white at 6 % opacity.
    KESTREL_CHECK(is_colour(ui::colour_in(ui::Theme::dark, ui::Colour::bg_hover), 0xff, 0xff, 0xff, 0x0f));
}

void a_colour_that_refers_to_another_has_its_value() {
    // tokens.json gives window-button-hover as {bg-hover} in both themes.
    for (const ui::Theme theme : {ui::Theme::dark, ui::Theme::light}) {
        const ImVec4 reference = ui::colour_in(theme, ui::Colour::window_button_hover);
        const ImVec4 target = ui::colour_in(theme, ui::Colour::bg_hover);
        KESTREL_CHECK(reference.x == target.x && reference.y == target.y && reference.z == target.z &&
                      reference.w == target.w);
    }
}

void applying_a_theme_sets_dear_imguis_colours() {
    ui::apply_theme(ui::Theme::dark, 1.0F);
    KESTREL_CHECK(is_colour(ImGui::GetStyle().Colors[ImGuiCol_WindowBg], 0x15, 0x18, 0x1c, 0xff));
    KESTREL_CHECK(is_colour(ui::colour(ui::Colour::bg_panel), 0x15, 0x18, 0x1c, 0xff));

    ui::apply_theme(ui::Theme::light, 1.0F);
    KESTREL_CHECK(is_colour(ImGui::GetStyle().Colors[ImGuiCol_WindowBg], 0xe6, 0xe9, 0xed, 0xff));
    KESTREL_CHECK(is_colour(ui::colour(ui::Colour::bg_panel), 0xe6, 0xe9, 0xed, 0xff));
}

void a_hover_colour_is_the_overlay_on_its_surface() {
    // A hovered button is bg-hover laid over bg-raised. In light that is #101828 at 0x12 of 255
    // over #f7f8fa: a dark overlay, with a different amount in each of red, green and blue.
    ui::apply_theme(ui::Theme::light, 1.0F);
    const float share = 0x12 / 255.0F;
    const ImVec4 hovered = ImGui::GetStyle().Colors[ImGuiCol_ButtonHovered];
    KESTREL_CHECK(std::abs(hovered.x - (share * (0x10 / 255.0F) + (1.0F - share) * (0xf7 / 255.0F))) < 0.0001F);
    KESTREL_CHECK(std::abs(hovered.y - (share * (0x18 / 255.0F) + (1.0F - share) * (0xf8 / 255.0F))) < 0.0001F);
    KESTREL_CHECK(std::abs(hovered.z - (share * (0x28 / 255.0F) + (1.0F - share) * (0xfa / 255.0F))) < 0.0001F);
    KESTREL_CHECK(hovered.w == 1.0F);
}

void sizes_follow_the_scale_without_compounding() {
    ui::apply_theme(ui::Theme::dark, 1.0F);
    KESTREL_CHECK(ImGui::GetStyle().WindowPadding.x == ui::SPACE_3);
    KESTREL_CHECK(ImGui::GetStyle().FrameRounding == ui::RADIUS_SM);

    // WindowMinSize is a size the theme does not set, so it shows what scaling alone does to the
    // style: applied twice at 200 %, it must be doubled once, not twice.
    const float unscaled = ImGui::GetStyle().WindowMinSize.x;
    ui::apply_theme(ui::Theme::dark, 2.0F);
    ui::apply_theme(ui::Theme::dark, 2.0F);
    KESTREL_CHECK(ImGui::GetStyle().WindowMinSize.x == unscaled * 2.0F);
    KESTREL_CHECK(ImGui::GetStyle().WindowPadding.x == ui::SPACE_3 * 2.0F);
    KESTREL_CHECK(ImGui::GetStyle().FontScaleDpi == 2.0F);

    // The base font size is the body text's as Dear ImGui must be asked for it, 16.9, not CSS's 13.
    KESTREL_CHECK(ImGui::GetStyle().FontSizeBase == ui::text_pixels(ui::Text::body));
    KESTREL_CHECK(ImGui::GetStyle().FontSizeBase > 16.0F);
}

} // namespace

void test_theme() {
    a_colour_is_read_as_red_green_blue_alpha();
    a_colour_that_refers_to_another_has_its_value();

    // The style lives in a Dear ImGui context. One needs no window or GPU.
    ImGui::CreateContext();
    applying_a_theme_sets_dear_imguis_colours();
    a_hover_colour_is_the_overlay_on_its_surface();
    sizes_follow_the_scale_without_compounding();
    ImGui::DestroyContext();
}
