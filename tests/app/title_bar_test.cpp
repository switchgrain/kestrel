#include "app/app_tests.hpp"
#include "app/title_bar.hpp"
#include "support/check.hpp"

namespace {

using kestrel::app::frame_hit;
using kestrel::app::FrameAreas;

// A window 1000 by 600 with a title bar 36 high, a border 6 wide, and two buttons in the bar from
// y 4 to 32: one from x 800 to 850 and one from x 900 to 950.
constexpr float WIDTH = 1000.0F;
constexpr float HEIGHT = 600.0F;

FrameAreas a_frame() {
    FrameAreas areas;
    areas.bar_height = 36.0F;
    areas.resize_border = 6.0F;
    areas.clickable[0] = FrameAreas::Rectangle{800.0F, 4.0F, 850.0F, 32.0F};
    areas.clickable[1] = FrameAreas::Rectangle{900.0F, 4.0F, 950.0F, 32.0F};
    areas.clickable_count = 2;
    return areas;
}

void the_bar_drags_and_its_buttons_do_not() {
    const FrameAreas areas = a_frame();
    KESTREL_CHECK(frame_hit(areas, 500.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
    KESTREL_CHECK(frame_hit(areas, 920.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 820.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 875.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE); // between the two
    // A button's rectangle includes its left and top edges and not its right and bottom ones.
    KESTREL_CHECK(frame_hit(areas, 900.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 950.0F, 18.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
    KESTREL_CHECK(frame_hit(areas, 920.0F, 31.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 920.0F, 32.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
}

void below_the_bar_is_kestrels_own() {
    const FrameAreas areas = a_frame();
    KESTREL_CHECK(frame_hit(areas, 500.0F, 36.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 500.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
}

void the_edges_and_corners_resize() {
    const FrameAreas areas = a_frame();
    KESTREL_CHECK(frame_hit(areas, 500.0F, 2.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_TOP);
    KESTREL_CHECK(frame_hit(areas, 500.0F, 597.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_BOTTOM);
    KESTREL_CHECK(frame_hit(areas, 2.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_LEFT);
    KESTREL_CHECK(frame_hit(areas, 997.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_RIGHT);
    KESTREL_CHECK(frame_hit(areas, 2.0F, 2.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_TOPLEFT);
    KESTREL_CHECK(frame_hit(areas, 997.0F, 2.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_TOPRIGHT);
    KESTREL_CHECK(frame_hit(areas, 2.0F, 597.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_BOTTOMLEFT);
    KESTREL_CHECK(frame_hit(areas, 997.0F, 597.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_BOTTOMRIGHT);

    // The border is 6 wide on every side: the seventh pixel in is not part of it.
    KESTREL_CHECK(frame_hit(areas, 500.0F, 5.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_TOP);
    KESTREL_CHECK(frame_hit(areas, 500.0F, 6.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
    KESTREL_CHECK(frame_hit(areas, 5.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_LEFT);
    KESTREL_CHECK(frame_hit(areas, 6.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 994.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_RIGHT);
    KESTREL_CHECK(frame_hit(areas, 993.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 500.0F, 594.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_BOTTOM);
    KESTREL_CHECK(frame_hit(areas, 500.0F, 593.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);

    // An edge wins over a button under it, so the window can always be resized there.
    KESTREL_CHECK(frame_hit(areas, 920.0F, 4.0F, WIDTH, HEIGHT) == SDL_HITTEST_RESIZE_TOP);
}

void a_maximised_window_has_no_edges() {
    FrameAreas areas = a_frame();
    areas.is_maximized = true;
    KESTREL_CHECK(frame_hit(areas, 2.0F, 2.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
    KESTREL_CHECK(frame_hit(areas, 2.0F, 300.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    // With no edge over it, a button reaches its own top and no higher.
    KESTREL_CHECK(frame_hit(areas, 920.0F, 4.0F, WIDTH, HEIGHT) == SDL_HITTEST_NORMAL);
    KESTREL_CHECK(frame_hit(areas, 920.0F, 3.0F, WIDTH, HEIGHT) == SDL_HITTEST_DRAGGABLE);
}

} // namespace

void test_title_bar() {
    the_bar_drags_and_its_buttons_do_not();
    below_the_bar_is_kestrels_own();
    the_edges_and_corners_resize();
    a_maximised_window_has_no_edges();
}
