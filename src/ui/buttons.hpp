#pragma once

// Kestrel's own buttons, drawn to the design system.

#include "ui/icons.hpp"
#include "ui/tokens.hpp"

namespace kestrel::ui {

// A small square button showing one icon, as in a toolbar. `id` tells it from other buttons in
// the window; `tooltip` is shown while the pointer rests on it. `size` is its side in logical
// pixels.
//
// A button that is not available is drawn faint and never reports a click.
// Returns true in the frame it is clicked.
bool tool_button(const char* id, Icon icon, const char* tooltip, float size = SIZE_CONTROL, bool is_available = true);

// The three buttons at the right of the title bar.
enum class WindowButton {
    minimize,
    maximize,
    restore,
    close,
};

// One of the window's own buttons, as tall as the title bar. `window_has_focus` dims its glyph
// when Kestrel is not the window being worked in. Returns true in the frame it is clicked.
bool window_button(WindowButton button, bool window_has_focus);

// A row of choices of which one is chosen, such as the unit systems. `chosen` is the index of the
// chosen one and is changed on a click. Returns true in the frame it changes.
bool segmented(const char* id, const char* const* options, int option_count, int* chosen, float size = SIZE_CONTROL);

// How wide `segmented` draws these options, in real pixels, for placing it from the right.
[[nodiscard]] float segmented_width(const char* const* options, int option_count);

} // namespace kestrel::ui
