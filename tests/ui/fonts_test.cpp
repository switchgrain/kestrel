#include "support/check.hpp"
#include "ui/fonts.hpp"
#include "ui/ui_tests.hpp"

#include <imgui.h>

#include <cmath>
#include <string_view>

namespace {

namespace ui = kestrel::ui;

bool is_about(float value, float expected) {
    return std::abs(value - expected) < 0.001F;
}

void a_size_is_asked_for_by_line_height() {
    // Geist's line height is 1.3 ems, sans and mono alike, so each CSS size is asked for 1.3 times larger.
    KESTREL_CHECK(is_about(ui::text_pixels(ui::Text::body), 13.0F * 1.3F));
    KESTREL_CHECK(is_about(ui::text_pixels(ui::Text::display), 24.0F * 1.3F));
    KESTREL_CHECK(is_about(ui::text_pixels(ui::Text::data), 12.0F * 1.3F));
}

void the_fonts_load_and_geist_regular_is_the_default() {
    ImGui::CreateContext();
    const bool loaded = ui::load_fonts();
    KESTREL_CHECK(loaded);
    if (!loaded) {
        ImGui::DestroyContext();
        return; // the checks below would read fonts that are not there
    }

    // FreeType, not Dear ImGui's own rasteriser.
    KESTREL_CHECK(std::string_view(ImGui::GetIO().Fonts->FontLoaderName).contains("FreeType"));

    // Five faces, each with its Greek and the arrows merged into it, not added as fonts of their own.
    const ImGuiIO& io = ImGui::GetIO();
    KESTREL_CHECK(io.Fonts->Fonts.Size == 5);
    KESTREL_CHECK(io.FontDefault != nullptr && io.FontDefault == io.Fonts->Fonts[0]);
    for (const ImFont* font : io.Fonts->Fonts) {
        KESTREL_CHECK(font->Sources.Size == 3);
    }

    // A fallback is scaled by its line height over Geist's, to give it Geist's em: Noto Greek's
    // is 1.362 ems and the arrows' 1.492, against Geist's 1.3. Upside down, Greek would be small.
    const ImFont* regular = io.Fonts->Fonts[0];
    KESTREL_CHECK(regular->Sources.Size == 3 && is_about(regular->Sources[0]->ExtraSizeScale, 1.0F));
    KESTREL_CHECK(regular->Sources.Size == 3 && is_about(regular->Sources[1]->ExtraSizeScale, 1.362F / 1.3F));
    KESTREL_CHECK(regular->Sources.Size == 3 && is_about(regular->Sources[2]->ExtraSizeScale, 1.492F / 1.3F));
    ImGui::DestroyContext();
}

} // namespace

void test_fonts() {
    a_size_is_asked_for_by_line_height();
    the_fonts_load_and_geist_regular_is_the_default();
}
