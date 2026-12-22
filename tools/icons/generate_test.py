"""Tests of tools/icons/generate.py."""

import math
import unittest

import generate

SVG = (
    '<svg xmlns="http://www.w3.org/2000/svg" width="24" height="24" viewBox="0 0 24 24" fill="{fill}" '
    'stroke="currentColor" stroke-width="1.75" stroke-linecap="round" stroke-linejoin="round">{body}</svg>'
)


def svg(path, fill="none", more=""):
    return SVG.format(fill=fill, body=f'<path d="{path}"></path>{more}')


class PathLines(unittest.TestCase):
    def test_absolute_and_relative_lines(self):
        self.assertEqual(generate.path_lines("M6 9l6 6 6-6"), [([(6, 9), (12, 15), (18, 9)], False)])
        self.assertEqual(generate.path_lines("M6 9L12 15 18 9"), [([(6, 9), (12, 15), (18, 9)], False)])

    def test_horizontal_and_vertical_lines(self):
        self.assertEqual(generate.path_lines("M4 5h16v-2H7V10"), [([(4, 5), (20, 5), (20, 3), (7, 3), (7, 10)], False)])

    def test_a_path_may_hold_several_lines(self):
        lines = generate.path_lines("M6 6l12 12M18 6L6 18")
        self.assertEqual(lines, [([(6, 6), (18, 18)], False), ([(18, 6), (6, 18)], False)])

    def test_z_closes_a_line_and_returns_to_its_start(self):
        lines = generate.path_lines("M7 7h10v10h-10zm2 2h1")
        self.assertEqual(lines[0], ([(7, 7), (17, 7), (17, 17), (7, 17)], True))
        self.assertEqual(lines[1], ([(9, 9), (10, 9)], False))  # the relative move started from (7, 7)

    def test_an_arc_stays_on_its_circle(self):
        # A circle of radius 6 about (11, 11), as two half turns.
        (points, closed), = generate.path_lines("M11 5a6 6 0 1 0 0 12a6 6 0 1 0 0-12z")
        self.assertTrue(closed)
        self.assertGreater(len(points), 16)
        for point in points:
            self.assertAlmostEqual(math.dist(point, (11, 11)), 6, places=6)
        # No straight piece strays from the circle by more than the tolerance.
        for index in range(len(points)):
            a, b = points[index], points[(index + 1) % len(points)]
            middle = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            self.assertLessEqual(6 - math.dist(middle, (11, 11)), generate.FLATNESS + 1e-9)

    def test_an_arcs_sweep_flag_chooses_its_side(self):
        # A quarter turn from (0, 0) to (4, 4) with radius 4: sweeping, its centre is (0, 4); otherwise (4, 0).
        (sweeping, _), = generate.path_lines("M0 0a4 4 0 0 1 4 4")
        (other, _), = generate.path_lines("M0 0a4 4 0 0 0 4 4")
        self.assertAlmostEqual(math.dist(sweeping[len(sweeping) // 2], (0, 4)), 4, places=6)
        self.assertAlmostEqual(math.dist(other[len(other) // 2], (4, 0)), 4, places=6)
        self.assertEqual(sweeping[-1], (4, 4))

    def test_a_cubic_ends_where_it_says_and_stays_within_tolerance(self):
        # A curve that bends in x and in y at once, from (0, 0) to (12, 6).
        start, control_1, control_2, end = (0, 0), (10, 0), (2, 6), (12, 6)
        (points, _), = generate.path_lines("M0 0C10 0 2 6 12 6")
        self.assertEqual(points[0], start)
        self.assertAlmostEqual(points[-1][0], 12)
        self.assertAlmostEqual(points[-1][1], 6)

        def on_curve(t):
            u = 1 - t
            return tuple(
                u**3 * start[axis] + 3 * u * u * t * control_1[axis] + 3 * u * t * t * control_2[axis] + t**3 * end[axis]
                for axis in (0, 1)
            )

        # The middle of each straight piece is where it strays furthest from the curve.
        pieces = len(points) - 1
        for index in range(pieces):
            a, b = points[index], points[index + 1]
            middle = ((a[0] + b[0]) / 2, (a[1] + b[1]) / 2)
            self.assertLessEqual(math.dist(middle, on_curve((index + 0.5) / pieces)), generate.FLATNESS)

    def test_radii_too_small_to_reach_are_grown(self):
        # Radius 1 cannot join points 4 apart; SVG grows it to 2, a half circle about (2, 0).
        (points, _), = generate.path_lines("M0 0a1 1 0 0 1 4 0")
        self.assertGreater(len(points), 8)  # a curve, not the straight line between the ends
        for point in points:
            self.assertAlmostEqual(math.dist(point, (2, 0)), 2, places=6)
        # Sweeping from (0, 0) to (4, 0), the arc passes above them on screen, where y is negative.
        self.assertAlmostEqual(min(y for _, y in points), -2, places=2)

    def test_a_smooth_cubic_mirrors_the_last_control_point(self):
        (points, _), = generate.path_lines("M0 0c0 4 4 4 4 0s4-4 4 0")
        # The second half is the first turned upside down, so the curve passes through (4, 0) and ends at (8, 0).
        self.assertAlmostEqual(points[-1][0], 8)
        self.assertAlmostEqual(min(y for _, y in points), -3, delta=generate.FLATNESS)
        self.assertAlmostEqual(max(y for _, y in points), 3, delta=generate.FLATNESS)

    def refused(self, path, words):
        with self.assertRaises(generate.IconError) as raised:
            generate.path_lines(path)
        self.assertIn(words, str(raised.exception))

    def test_a_command_it_does_not_know(self):
        self.refused("M0 0q1 1 2 2", "'q' is not one this script knows")

    def test_too_few_numbers(self):
        self.refused("M0 0l5", "too few numbers")

    def test_an_arc_flag_that_is_not_0_or_1(self):
        self.refused("M0 0a4 4 0 2 1 4 4", "flags must each be 0 or 1")

    def test_text_that_is_neither_command_nor_number(self):
        self.refused("M0 0 L 5 5 #", "neither a command nor a number")

    def test_drawing_before_a_start(self):
        self.refused("l5 5", "before it has a starting point")
        self.refused("ZM6 9L12 15", "closes a line before it has a starting point")


class IconLines(unittest.TestCase):
    def test_a_plain_icon_is_stroked_and_not_filled(self):
        (line,) = generate.icon_lines(svg("M6 9l6 6 6-6"))
        self.assertEqual((line["is_stroked"], line["is_filled"], line["is_closed"], line["is_dot"]), (True, False, False, False))

    def test_a_very_short_line_is_a_dot(self):
        (line,) = generate.icon_lines(svg("M12 12h.01"))
        self.assertTrue(line["is_dot"])
        self.assertEqual(line["points"], [(12, 12)])

    def test_fill_on_the_icon_fills_and_strokes_its_shapes(self):
        (line,) = generate.icon_lines(svg("M7.5 7.5h9v9h-9z", fill="currentColor"))
        self.assertEqual((line["is_stroked"], line["is_filled"]), (True, True))
        self.assertEqual(len(line["points"]), 4)

    def test_a_path_may_be_filled_without_a_stroke(self):
        more = '<path d="M4 6h5v12h-5z" fill="currentColor" stroke="none"></path>'
        lines = generate.icon_lines(svg("M4 5h16", more=more))
        self.assertEqual((lines[0]["is_stroked"], lines[0]["is_filled"]), (True, False))
        self.assertEqual((lines[1]["is_stroked"], lines[1]["is_filled"]), (False, True))

    def refused(self, text, words):
        with self.assertRaises(generate.IconError) as raised:
            generate.icon_lines(text)
        self.assertIn(words, str(raised.exception))

    def test_a_filled_shape_is_made_to_run_clockwise(self):
        # Down, right, up: counter-clockwise on screen, where y grows downwards.
        (line,) = generate.icon_lines(svg("M4 4v16h16V4z", fill="currentColor"))
        self.assertEqual(line["points"], [(20, 4), (20, 20), (4, 20), (4, 4)])
        self.assertGreater(generate.signed_area(line["points"]), 0)

    def test_a_filled_shape_with_no_area(self):
        self.refused(svg("M4 4H20z", fill="currentColor"), "closed, convex and not flat")

    def test_an_attribute_that_would_change_the_picture(self):
        self.refused(svg("M0 0h5").replace("<svg ", '<svg transform="translate(2 0)" '), "'transform'")
        self.refused(svg("M0 0h5").replace("<svg ", '<svg opacity="0.5" '), "'opacity'")

    def test_a_path_that_is_neither_filled_nor_stroked(self):
        self.refused(svg("M4 5h16", more='<path d="M12 12h.01" stroke="none"></path>'), "neither filled nor stroked")

    def test_a_filled_shape_that_is_not_convex(self):
        self.refused(svg("M0 0h10v10h-5v-5h-5z", fill="currentColor"), "closed, convex and not flat")

    def test_another_line_width(self):
        self.refused(svg("M0 0h5").replace('stroke-width="1.75"', 'stroke-width="2"'), "stroke-width is '2'")

    def test_an_element_that_is_not_a_path(self):
        self.refused(SVG.format(fill="none", body='<circle cx="12" cy="12" r="6"></circle>'), "other than <path>")

    def test_a_point_outside_the_grid(self):
        self.refused(svg("M0 0h24.5"), "outside its 24 by 24 grid")

    def test_a_colour_that_is_not_the_icons_own(self):
        more = '<path d="M4 6h5v12h-5z" fill="black" stroke="none"></path>'
        self.refused(svg("M4 5h16", more=more), "fill 'black'")

    def test_a_path_that_draws_nothing(self):
        self.refused(svg("M4 5h16", more='<path d=""></path>'), "a path draws nothing")
        self.refused(svg("M4 5h16", more="<path></path>"), "a path draws nothing")

    def test_a_closed_line_of_one_point(self):
        self.refused(svg("M5 5z"), "fewer than two points")

    def test_a_file_that_is_not_xml(self):
        self.refused("<svg><path d='M0 0'>", "not well-formed XML")

    def test_an_icon_that_draws_nothing(self):
        self.refused(SVG.format(fill="none", body=""), "draws nothing")


class Names(unittest.TestCase):
    def test_hyphens_become_underscores(self):
        self.assertEqual(generate.enum_name("chevron-down.svg"), "chevron_down")

    def test_a_c_plus_plus_word_gets_an_underscore(self):
        self.assertEqual(generate.enum_name("case.svg"), "case_")

    def test_another_kind_of_name_is_refused(self):
        with self.assertRaises(generate.IconError):
            generate.enum_name("Chevron Down.svg")


class WhatIsWritten(unittest.TestCase):
    def test_icons_lines_and_points_are_indexed_in_order(self):
        first = generate.icon_lines(svg("M6 9l6 6 6-6"))
        second = generate.icon_lines(svg("M6 6l12 12M18 6L6 18"))
        logo = {"radius": 7.5, "ground_top": 25.5, "bird": [(16.0, 6.0), (30.5, 4.6), (1.5, 4.6)]}
        header, source = generate.generate([("chevron", first), ("case_", second)], logo)
        self.assertIn("inline constexpr float LOGO_RADIUS = 7.5F;", header)
        self.assertIn("inline constexpr float LOGO_GROUND_TOP = 25.5F;", header)
        self.assertIn("inline constexpr int LOGO_BIRD_POINTS = 3;", header)
        self.assertIn("const float LOGO_BIRD[LOGO_BIRD_POINTS][2] = {\n    {16.0F, 6.0F},", source)
        self.assertIn("    chevron,\n    case_,\n", header)
        self.assertIn("inline constexpr int ICON_COUNT = 2;", header)
        self.assertIn("inline constexpr int ICON_MOST_POINTS = 3;", header)
        self.assertIn("    {0, 1}, // chevron\n    {1, 2}, // case_", source)
        self.assertIn("    {0, 3, false, false, true, false},\n    {3, 2, false, false, true, false},\n    {5, 2,", source)
        self.assertIn('    "chevron",\n    "case",', source)
        self.assertIn("    {6.0F, 9.0F},\n    {12.0F, 15.0F},", source)

    def test_every_icon_of_the_design_system_is_read(self):
        files = generate.icon_files()
        self.assertEqual(len(files), 182)
        for path in files:
            generate.icon_lines(path.read_text(encoding="utf-8"))


class Logo(unittest.TestCase):
    def test_the_design_systems_logo_is_read(self):
        logo = generate.logo_shapes(generate.LOGO.read_text(encoding="utf-8"))
        self.assertEqual((logo["radius"], logo["ground_top"]), (7.5, 25.5))
        self.assertEqual(len(logo["bird"]), 20)
        self.assertEqual(logo["bird"][0], (16, 6))  # the top of its head
        # The bird is the same on both sides of the middle of the tile.
        mirrored = sorted((round(32 - x, 4), y) for x, y in logo["bird"])
        self.assertEqual(mirrored, sorted((round(x, 4), y) for x, y in logo["bird"]))

    def test_a_logo_in_another_form_is_refused(self):
        with self.assertRaises(generate.IconError):
            generate.logo_shapes('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 32 32"><path d="M0 0h5"/></svg>')
        # The real logo on another grid: nothing else about it is wrong.
        real = generate.LOGO.read_text(encoding="utf-8")
        self.assertIn('viewBox="0 0 32 32"', real)
        with self.assertRaises(generate.IconError):
            generate.logo_shapes(real.replace('viewBox="0 0 32 32"', 'viewBox="0 0 24 24"'))


if __name__ == "__main__":
    unittest.main()
