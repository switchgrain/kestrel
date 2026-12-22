#pragma once

// The design system's icons, drawn as lines so that they are sharp at any size.
//
// The build writes each icon's lines from its SVG file in assets/design/icons; see
// tools/icons/generate.py. An icon is named by its file: chevron-down.svg is Icon::chevron_down.

#include "icon_data.hpp"
#include "ui/tokens.hpp"

#include <imgui.h>

namespace kestrel::ui {

// Draws an icon into `draw_list` with its top left corner at `at`, in the window's real pixels.
// `size` is the icon's width and height in logical pixels; it is drawn larger by the display's
// scale. Lines are the design system's width for that size.
//
// `line_width`, in real pixels, replaces the design system's width when it is above zero: the
// window's own buttons are drawn with hairlines.
void draw_icon(ImDrawList* draw_list, Icon icon, ImVec2 at, float size, ImU32 colour, float line_width = 0.0F);

// An icon as an item in the current window, like ImGui::Text: it takes its place in the layout.
// `size` is in logical pixels and follows the display's scale.
void icon(Icon icon, float size = SIZE_ICON, Colour colour = Colour::ink);

} // namespace kestrel::ui
