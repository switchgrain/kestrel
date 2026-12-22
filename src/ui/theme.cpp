#include "ui/theme.hpp"

#include "ui/fonts.hpp"

namespace kestrel::ui {

namespace {

Theme theme_in_use = Theme::dark;

// What is seen when `top`, which may be partly transparent, lies over the opaque `bottom`. The
// design system's hover and pressed colours are such overlays; Dear ImGui wants one colour.
ImVec4 over(ImVec4 top, ImVec4 bottom) {
    const float keep = 1.0F - top.w;
    return ImVec4(top.x * top.w + bottom.x * keep, top.y * top.w + bottom.y * keep, top.z * top.w + bottom.z * keep,
                  1.0F);
}

} // namespace

ImVec4 colour_in(Theme theme, Colour colour) {
    const u32 rgba = COLOURS[static_cast<int>(theme)][static_cast<int>(colour)];
    const float red = static_cast<float>((rgba >> 24) & 0xFF) / 255.0F;
    const float green = static_cast<float>((rgba >> 16) & 0xFF) / 255.0F;
    const float blue = static_cast<float>((rgba >> 8) & 0xFF) / 255.0F;
    const float alpha = static_cast<float>(rgba & 0xFF) / 255.0F;
    return ImVec4(red, green, blue, alpha);
}

ImVec4 colour(Colour colour) {
    return colour_in(theme_in_use, colour);
}

ImU32 colour_u32(Colour colour) {
    return ImGui::GetColorU32(ui::colour(colour));
}

void apply_theme(Theme theme, float scale) {
    theme_in_use = theme;

    // The mapping below is V1's (src/ui/theme.odin at 60d688b3), which was tuned against the
    // design system's previews.
    ImGuiStyle style;
    const float body_text = text_pixels(Text::body);
    style.FontSizeBase = body_text;
    style.WindowPadding = ImVec2(SPACE_3, SPACE_3);
    style.FramePadding = ImVec2(SPACE_2, (SIZE_CONTROL - body_text) / 2.0F);
    style.CellPadding = ImVec2(SPACE_2, SPACE_1);
    style.ItemSpacing = ImVec2(SPACE_2, SPACE_1);
    style.ItemInnerSpacing = ImVec2(SPACE_1, SPACE_1);
    style.IndentSpacing = SPACE_4;
    style.ScrollbarSize = 10.0F;
    style.GrabMinSize = 10.0F;
    style.WindowRounding = 0.0F;
    style.ChildRounding = 0.0F;
    style.FrameRounding = RADIUS_SM;
    style.PopupRounding = RADIUS_MD;
    style.GrabRounding = RADIUS_SM;
    style.TabRounding = RADIUS_SM;
    style.ScrollbarRounding = 5.0F;
    style.WindowBorderSize = 1.0F;
    style.ChildBorderSize = 1.0F;
    style.PopupBorderSize = 1.0F;
    style.FrameBorderSize = 1.0F;
    style.TabBorderSize = 0.0F;
    style.TabBarBorderSize = 1.0F;
    style.TabBarOverlineSize = 2.0F;
    style.DockingSeparatorSize = 1.0F;
    style.WindowMenuButtonPosition = ImGuiDir_None;
    style.HoverDelayNormal = DUR_TOOLTIP;
    style.ScaleAllSizes(scale);
    style.FontScaleDpi = scale;

    const ImVec4 none = ImVec4(0.0F, 0.0F, 0.0F, 0.0F);
    const ImVec4 panel = colour(Colour::bg_panel);
    const ImVec4 raised = colour(Colour::bg_raised);
    const ImVec4 input = colour(Colour::bg_input);
    const ImVec4 app = colour(Colour::bg_app);
    const ImVec4 hover = colour(Colour::bg_hover);
    const ImVec4 pressed = colour(Colour::bg_pressed);
    const ImVec4 accent = colour(Colour::accent);

    ImVec4* c = style.Colors;
    c[ImGuiCol_Text] = colour(Colour::ink);
    c[ImGuiCol_TextDisabled] = colour(Colour::ink_faint);
    c[ImGuiCol_WindowBg] = panel;
    c[ImGuiCol_ChildBg] = none;
    c[ImGuiCol_PopupBg] = raised;
    c[ImGuiCol_Border] = colour(Colour::line);
    c[ImGuiCol_BorderShadow] = none;
    c[ImGuiCol_FrameBg] = input;
    c[ImGuiCol_FrameBgHovered] = input;
    c[ImGuiCol_FrameBgActive] = input;
    c[ImGuiCol_TitleBg] = app;
    c[ImGuiCol_TitleBgActive] = app;
    c[ImGuiCol_TitleBgCollapsed] = app;
    c[ImGuiCol_MenuBarBg] = app;
    c[ImGuiCol_ScrollbarBg] = colour(Colour::bg_trough);
    c[ImGuiCol_ScrollbarGrab] = colour(Colour::line);
    c[ImGuiCol_ScrollbarGrabHovered] = colour(Colour::line_strong);
    c[ImGuiCol_ScrollbarGrabActive] = colour(Colour::ink_muted);
    c[ImGuiCol_CheckMark] = accent;
    c[ImGuiCol_CheckboxSelectedBg] = input;
    c[ImGuiCol_SliderGrab] = accent;
    c[ImGuiCol_SliderGrabActive] = colour(Colour::accent_hover);
    c[ImGuiCol_Button] = raised;
    c[ImGuiCol_ButtonHovered] = over(hover, raised);
    c[ImGuiCol_ButtonActive] = over(pressed, raised);
    c[ImGuiCol_Header] = colour(Colour::bg_selected);
    c[ImGuiCol_HeaderHovered] = over(hover, panel);
    c[ImGuiCol_HeaderActive] = over(pressed, panel);
    c[ImGuiCol_Separator] = colour(Colour::line_subtle);
    c[ImGuiCol_SeparatorHovered] = colour(Colour::line_strong);
    c[ImGuiCol_SeparatorActive] = accent;
    c[ImGuiCol_ResizeGrip] = none;
    c[ImGuiCol_ResizeGripHovered] = colour(Colour::line_strong);
    c[ImGuiCol_ResizeGripActive] = accent;
    c[ImGuiCol_InputTextCursor] = colour(Colour::ink);
    c[ImGuiCol_Tab] = panel;
    c[ImGuiCol_TabHovered] = over(hover, panel);
    c[ImGuiCol_TabSelected] = panel;
    c[ImGuiCol_TabSelectedOverline] = accent;
    c[ImGuiCol_TabDimmed] = panel;
    c[ImGuiCol_TabDimmedSelected] = panel;
    c[ImGuiCol_TabDimmedSelectedOverline] = colour(Colour::line);
    // Dear ImGui shades where a dragged pane would land with this at 40 % and fills the guide
    // under the pointer at 100 %: the accent reads in either theme.
    c[ImGuiCol_DockingPreview] = accent;
    c[ImGuiCol_DockingEmptyBg] = colour(Colour::bg_viewport);
    c[ImGuiCol_PlotLines] = colour(Colour::accent_text);
    c[ImGuiCol_PlotLinesHovered] = colour(Colour::select);
    c[ImGuiCol_PlotHistogram] = accent;
    c[ImGuiCol_PlotHistogramHovered] = colour(Colour::select);
    c[ImGuiCol_TableHeaderBg] = panel;
    c[ImGuiCol_TableBorderStrong] = colour(Colour::line);
    c[ImGuiCol_TableBorderLight] = colour(Colour::line_subtle);
    c[ImGuiCol_TableRowBg] = none;
    c[ImGuiCol_TableRowBgAlt] = none;
    c[ImGuiCol_TextLink] = colour(Colour::accent_text);
    c[ImGuiCol_TextSelectedBg] = colour(Colour::accent_soft);
    c[ImGuiCol_TreeLines] = colour(Colour::line_subtle);
    c[ImGuiCol_DragDropTarget] = colour(Colour::focus);
    c[ImGuiCol_DragDropTargetBg] = colour(Colour::accent_soft);
    c[ImGuiCol_UnsavedMarker] = colour(Colour::ink_muted);
    // V1 switches these two off because its own widgets draw the focus ring and the scrim.
    // Kestrel V2 has no widgets of its own yet, so Dear ImGui draws them.
    c[ImGuiCol_NavCursor] = colour(Colour::focus);
    c[ImGuiCol_NavWindowingHighlight] = colour(Colour::focus);
    c[ImGuiCol_NavWindowingDimBg] = colour(Colour::scrim);
    c[ImGuiCol_ModalWindowDimBg] = colour(Colour::scrim);

    ImGui::GetStyle() = style;
}

} // namespace kestrel::ui
