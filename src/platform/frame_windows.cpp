#include "platform/frame.hpp"

#include <SDL3/SDL_properties.h>
#include <SDL3/SDL_video.h>

// windows.h must come before commctrl.h, which the formatter would otherwise sort ahead of it.
// clang-format off
#include <windows.h>
#include <commctrl.h>
// clang-format on

namespace kestrel::platform {

namespace {

// Tells Kestrel's change to the window apart from anyone else's: "KS".
constexpr UINT_PTR SUBCLASS_ID = 0x4b53;

// Windows asks a window how large it may be when maximised by sending WM_GETMINMAXINFO. The
// answer given here is the work area of the monitor the window is on: the screen without the
// taskbar.
//
//     +----------- screen -----------+
//     |                              |   maximised: the work area
//     |          work area           |
//     +------------------------------+
//     | taskbar                      |   left to Windows, not covered
//     +------------------------------+
//
// Windows calls this before SDL's own handling of the window's messages. Every message is passed
// on first, so SDL sees them all as before.
LRESULT CALLBACK maximized_size(HWND window, UINT message, WPARAM w, LPARAM l, UINT_PTR id, DWORD_PTR) {
    // A subclass must be taken off before its window is gone; this is the last message a window gets.
    if (message == WM_NCDESTROY) {
        RemoveWindowSubclass(window, maximized_size, id);
    }
    const LRESULT result = DefSubclassProc(window, message, w, l);
    if (message != WM_GETMINMAXINFO) {
        return result;
    }

    const HMONITOR monitor = MonitorFromWindow(window, MONITOR_DEFAULTTONEAREST);
    MONITORINFO info = {};
    info.cbSize = sizeof(info);
    if (monitor == nullptr || !GetMonitorInfoW(monitor, &info)) {
        return result;
    }

    // The position is measured from the monitor's own corner; the size is the work area's.
    MINMAXINFO* limits = reinterpret_cast<MINMAXINFO*>(l);
    limits->ptMaxPosition.x = info.rcWork.left - info.rcMonitor.left;
    limits->ptMaxPosition.y = info.rcWork.top - info.rcMonitor.top;
    limits->ptMaxSize.x = info.rcWork.right - info.rcWork.left;
    limits->ptMaxSize.y = info.rcWork.bottom - info.rcWork.top;
    return result;
}

} // namespace

bool keep_maximized_to_work_area(SDL_Window* window) {
    // SDL owns the native window and destroys it with its own; maximized_size takes itself off then.
    void* handle = SDL_GetPointerProperty(SDL_GetWindowProperties(window), SDL_PROP_WINDOW_WIN32_HWND_POINTER, nullptr);
    if (handle == nullptr) {
        return false;
    }
    return SetWindowSubclass(static_cast<HWND>(handle), maximized_size, SUBCLASS_ID, 0) != FALSE;
}

} // namespace kestrel::platform
