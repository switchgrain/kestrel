#pragma once

// Kestrel's fonts and the design system's text styles.
//
// Geist and Geist Mono are built into the program; nothing is read from the operating system.
// Geist has no Greek letters and Geist Mono lacks some arrows, so each face has Noto merged
// behind it for those characters. Geist's own glyphs always come first.

#include "ui/tokens.hpp"

namespace kestrel::ui {

// Adds the fonts to Dear ImGui and makes Geist regular, at the body size, the default. Call it
// once, after the Dear ImGui context is created and before the first frame.
//
// Returns false if Dear ImGui refuses a font.
[[nodiscard]] bool load_fonts();

// Draws text in a style of the design system until pop_text. Call both between NewFrame and
// Render, and pop every push.
void push_text(Text style);
void pop_text();

// The same as push_text, in the style's font but at another size, in logical pixels as CSS gives
// one. For text whose size follows something else, such as the logo's wordmark.
void push_text_sized(Text style, float size);

// A text style's size as Dear ImGui must be asked for it, in logical pixels.
//
// The design system gives a size as CSS does, by the font's em. Dear ImGui with FreeType sizes a
// font by its line height instead, ascender to descender, which for Geist is 1.3 ems. So 13 px
// body text is asked for as 16.9; asking for 13 would draw it at 10.
[[nodiscard]] float text_pixels(Text style);

} // namespace kestrel::ui
