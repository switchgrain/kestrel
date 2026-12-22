#pragma once

// The design system applied to Dear ImGui: its sizes and its colours, in the dark or light theme.

#include "ui/tokens.hpp"

#include <imgui.h>

namespace kestrel::ui {

// Sets Dear ImGui's sizes and colours from the design tokens. `scale` is the display's scale,
// 1 at 100 %: sizes in the tokens are logical pixels and are multiplied by it.
//
// Needs a Dear ImGui context. Call it between frames, never between NewFrame and Render. It
// starts from Dear ImGui's default style each time, so calling it again with another theme or
// scale replaces the style and does not compound the scaling.
void apply_theme(Theme theme, float scale);

// A colour in the theme last given to apply_theme; dark before any call.
[[nodiscard]] ImVec4 colour(Colour colour);

// The same, packed as Dear ImGui's drawing functions take a colour.
[[nodiscard]] ImU32 colour_u32(Colour colour);

// A colour in a named theme.
[[nodiscard]] ImVec4 colour_in(Theme theme, Colour colour);

} // namespace kestrel::ui
