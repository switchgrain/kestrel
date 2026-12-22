#include "ui/fonts.hpp"

#include "font_files.hpp"

#include <imgui.h>

namespace kestrel::ui {

namespace {

// A Geist face with the Noto files merged behind it, and the font Dear ImGui made of them.
struct Face {
    const FontFile* geist;
    const FontFile* greek;
    ImFont* font;
};

enum FaceIndex {
    sans_regular,  // weight 400
    sans_medium,   // 500
    sans_semibold, // 600
    mono_regular,  // 400
    mono_medium,   // 500
    face_count,
};

Face faces[face_count] = {
    {&GEIST_REGULAR, &NOTO_SANS_GREEK_REGULAR, nullptr},
    {&GEIST_MEDIUM, &NOTO_SANS_GREEK_MEDIUM, nullptr},
    {&GEIST_SEMIBOLD, &NOTO_SANS_GREEK_SEMIBOLD, nullptr},
    {&GEIST_MONO_REGULAR, &NOTO_SANS_MONO_GREEK_REGULAR, nullptr},
    {&GEIST_MONO_MEDIUM, &NOTO_SANS_MONO_GREEK_MEDIUM, nullptr},
};

// The face a text style is drawn in, from its family and weight. The design system's weights are
// 400, 500 and 600; Geist Mono has no semibold, so mono text at 500 or above is medium.
FaceIndex face_of(Text style) {
    const TextStyle& text = TEXT_STYLES[static_cast<int>(style)];
    if (text.is_mono) {
        return text.weight >= 500 ? mono_medium : mono_regular;
    }
    if (text.weight >= 600) {
        return sans_semibold;
    }
    return text.weight >= 500 ? sans_medium : sans_regular;
}

// Adds one font file to Dear ImGui, at the body size. `merge_into_last` adds it as a fallback of the font added
// before it; `scale` then makes its em the same as that font's.
ImFont* add_font(const FontFile& file, bool merge_into_last, float scale) {
    ImFontConfig config;
    config.FontDataOwnedByAtlas = false; // the bytes are part of the program; Dear ImGui must not free them
    config.MergeMode = merge_into_last;
    config.ExtraSizeScale = scale;
    // Dear ImGui's function takes a pointer it may write through only when it owns the data.
    void* data = const_cast<unsigned char*>(file.data);
    return ImGui::GetIO().Fonts->AddFontFromMemoryTTF(data, file.size, text_pixels(Text::body), &config);
}

} // namespace

float text_pixels(Text style) {
    return TEXT_STYLES[static_cast<int>(style)].size * faces[face_of(style)].geist->line_per_em;
}

bool load_fonts() {
    for (Face& face : faces) {
        const float geist_line = face.geist->line_per_em;
        face.font = add_font(*face.geist, false, 1.0F);
        if (face.font == nullptr) {
            return false; // nothing to merge the fallbacks into
        }

        // Dear ImGui sizes each file by its own line height. A fallback's line height in ems
        // differs from Geist's, so it is scaled by the ratio of the two to give it Geist's em.
        const ImFont* greek = add_font(*face.greek, true, face.greek->line_per_em / geist_line);
        const ImFont* arrows =
            add_font(NOTO_SANS_MATH_ARROWS_REGULAR, true, NOTO_SANS_MATH_ARROWS_REGULAR.line_per_em / geist_line);
        if (greek == nullptr || arrows == nullptr) {
            return false;
        }
    }
    ImGui::GetIO().FontDefault = faces[sans_regular].font;
    return true;
}

void push_text(Text style) {
    // Dear ImGui makes each size of a font when it is first drawn, so every size is sharp.
    ImGui::PushFont(faces[face_of(style)].font, text_pixels(style));
}

void push_text_sized(Text style, float size) {
    const Face& face = faces[face_of(style)];
    ImGui::PushFont(face.font, size * face.geist->line_per_em);
}

void pop_text() {
    ImGui::PopFont();
}

} // namespace kestrel::ui
