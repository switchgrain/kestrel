"""Tests of generate.py: what it writes for a small set of tokens, and what it refuses."""

import copy
import unittest

import generate

SMALL = {
    "color": {
        "themes": [{"id": "dark", "name": "Dark"}, {"id": "light", "name": "Light"}],
        "tokens": [
            {"name": "bg-app", "value": {"dark": "#0e1013", "light": "#d8dce2"}, "usage": "Outer chrome."},
            {"name": "bg-hover", "value": {"dark": "#ffffff0f", "light": "#10182812"}, "usage": "Hover."},
            {"name": "window-hover", "value": {"dark": "{bg-hover}", "light": "{bg-hover}"}, "usage": "Refers."},
            {"name": "well-oil", "value": "#3fa66b", "usage": "The same in both themes."},
        ],
    },
    "type": {
        "families": {"sans": '"Geist", sans-serif', "mono": '"Geist Mono", monospace'},
        "groups": [
            {
                "name": "Interface",
                "family": "sans",
                "styles": [
                    {"name": "body", "fontSize": "13px", "lineHeight": "18px", "fontWeight": 400, "usage": "Text."},
                    {
                        "name": "overline",
                        "fontSize": "10px",
                        "lineHeight": "14px",
                        "fontWeight": 600,
                        "letterSpacing": "0.06em",
                        "usage": "Labels.",
                    },
                ],
            },
            {
                "name": "Data",
                "family": "mono",
                "styles": [
                    {"name": "data", "fontSize": "12px", "lineHeight": "16px", "fontWeight": 400, "usage": "Numbers."}
                ],
            },
        ],
    },
    "spacing": {"tokens": [{"name": "space-2", "value": "8px", "usage": "A gap."}]},
    "radius": {"tokens": [{"name": "radius-sm", "value": "4px", "usage": "A corner."}]},
    "size": {"tokens": [{"name": "size-row", "value": "24px", "usage": "A row."}]},
    "duration": {"tokens": [{"name": "dur-fast", "value": "80ms", "usage": "A hover."}]},
    "easing": {"tokens": [{"name": "ease-out", "value": "cubic-bezier(0, 0, 0.58, 1)", "usage": "A curve."}]},
    "shadow": {
        "tokens": [
            {
                "name": "shadow-floating",
                "value": {
                    "dark": "0 2px 8px rgba(0,0,0,0.35), 0 0 0 1px rgba(255,255,255,0.05)",
                    "light": "0 2px 8px rgba(16,24,40,0.10)",
                },
                "usage": "A toolbar.",
            }
        ]
    },
    "zIndex": {"tokens": [{"name": "z-dock", "value": "10", "usage": "A layer."}]},
}


def changed(path, value):
    """SMALL with the item at `path` replaced by `value`."""
    tokens = copy.deepcopy(SMALL)
    target = tokens
    for key in path[:-1]:
        target = target[key]
    target[path[-1]] = value
    return tokens


class WhatIsWritten(unittest.TestCase):
    def setUp(self):
        self.header = generate.generate(SMALL)

    def test_colours_are_rrggbbaa_and_opaque_when_no_alpha_is_given(self):
        self.assertIn("0x0e1013ff, // bg_app", self.header)
        self.assertIn("0xffffff0f, // bg_hover", self.header)

    def test_a_reference_takes_the_other_colours_value_in_each_theme(self):
        dark, light = self.header.split("{ // light")
        self.assertIn("0xffffff0f, // window_hover", dark)
        self.assertIn("0x10182812, // window_hover", light)

    def test_a_value_given_once_is_used_in_both_themes(self):
        self.assertEqual(self.header.count("0x3fa66bff, // well_oil"), 2)

    def test_sizes_are_pixels_and_durations_seconds(self):
        self.assertIn("inline constexpr float SPACE_2 = 8.0F;", self.header)
        self.assertIn("inline constexpr float RADIUS_SM = 4.0F;", self.header)
        self.assertIn("inline constexpr float SIZE_ROW = 24.0F;", self.header)
        self.assertIn("inline constexpr float DUR_FAST = 0.08F;", self.header)

    def test_a_z_order_is_written_as_a_decimal_number(self):
        self.assertIn("inline constexpr int Z_DOCK = 10;", self.header)
        # C++ would read 010 as eight.
        self.assertIn("Z_DOCK = 10;", generate.generate(changed(["zIndex", "tokens", 0, "value"], "010")))

    def test_a_family_lists_its_fonts(self):
        self.assertIn('FONT_FAMILY_SANS[] = {"Geist", "sans-serif"};', self.header)
        self.assertIn('FONT_FAMILY_MONO[] = {"Geist Mono", "monospace"};', self.header)

    def test_an_easing_is_its_four_numbers(self):
        self.assertIn("inline constexpr Easing EASE_OUT = {0.0F, 0.0F, 0.58F, 1.0F};", self.header)

    def test_a_shadow_has_its_layers_with_alpha_from_0_to_255(self):
        self.assertIn("{2, {{0.0F, 2.0F, 8.0F, 0.0F, 0x00000059}, {0.0F, 0.0F, 0.0F, 1.0F, 0xffffff0d}}}, // dark", self.header)
        self.assertIn("{1, {{0.0F, 2.0F, 8.0F, 0.0F, 0x1018281a}}}, // light", self.header)

    def test_a_text_style_has_its_spacing_and_family(self):
        self.assertIn("{13.0F, 18.0F, 400, 0.0F, false}, // body", self.header)
        self.assertIn("{10.0F, 14.0F, 600, 0.06F, false}, // overline", self.header)
        self.assertIn("{12.0F, 16.0F, 400, 0.0F, true}, // data", self.header)

    def test_the_same_tokens_give_the_same_text(self):
        self.assertEqual(self.header, generate.generate(copy.deepcopy(SMALL)))


class WhatIsRefused(unittest.TestCase):
    def refused(self, tokens, words):
        with self.assertRaises(generate.TokenError) as raised:
            generate.generate(tokens)
        self.assertIn(words, str(raised.exception))

    def test_a_name_given_twice(self):
        tokens = copy.deepcopy(SMALL)
        tokens["color"]["tokens"].append(tokens["color"]["tokens"][0])
        self.refused(tokens, "the colour 'bg-app' appears twice")

    def test_a_reference_to_nothing(self):
        self.refused(changed(["color", "tokens", 2, "value"], {"dark": "{nothing}", "light": "#000000"}), "window-hover")

    def test_a_reference_to_itself(self):
        value = {"dark": "{window-hover}", "light": "{window-hover}"}
        self.refused(changed(["color", "tokens", 2, "value"], value), "window-hover: its references lead back")

    def test_a_colour_that_is_not_hex(self):
        self.refused(changed(["color", "tokens", 0, "value"], {"dark": "red", "light": "#000000"}), "bg-app: 'red'")

    def test_a_colour_missing_in_a_theme(self):
        self.refused(changed(["color", "tokens", 0, "value"], {"dark": "#000000"}), "no value for the theme 'light'")

    def test_a_size_in_another_unit(self):
        self.refused(changed(["spacing", "tokens", 0, "value"], "0.5rem"), "space-2: '0.5rem'")

    def test_a_name_that_is_a_c_plus_plus_word(self):
        self.refused(changed(["color", "tokens", 0, "name"], "default"), "'default' is a word of the C++ language")

    def test_a_name_with_other_characters(self):
        self.refused(changed(["color", "tokens", 0, "name"], "Bg App"), "'Bg App' is not a name")

    def test_an_easing_in_another_form(self):
        self.refused(changed(["easing", "tokens", 0, "value"], "ease-in"), "ease-out: 'ease-in'")

    def test_a_group_it_does_not_know(self):
        tokens = copy.deepcopy(SMALL)
        tokens["opacity"] = {"tokens": [{"name": "opacity-dim", "value": "0.5", "usage": "Dimmed."}]}
        self.refused(tokens, "does not know the group 'opacity'")

    def test_a_misspelt_part_of_a_text_style(self):
        style = dict(SMALL["type"]["groups"][0]["styles"][1])
        style["letterspacing"] = style.pop("letterSpacing")
        self.refused(changed(["type", "groups", 0, "styles", 1], style), "overline: this script does not know")

    def test_a_value_for_a_theme_that_does_not_exist(self):
        value = {"dark": "#000000", "light": "#ffffff", "sepia": "#704214"}
        self.refused(changed(["color", "tokens", 0, "value"], value), "bg-app: a value for 'sepia'")

    def test_a_third_font_family(self):
        families = {"sans": '"Geist"', "mono": '"Geist Mono"', "serif": '"Georgia"'}
        self.refused(changed(["type", "families"], families), "the font families must be 'sans' and 'mono'")

    def test_a_token_with_another_part(self):
        token = {"name": "bg-app", "value": "#000000", "usage": "Chrome.", "opacity": "0.5"}
        self.refused(changed(["color", "tokens", 0], token), "bg-app: a token is a name, a value and a usage")

    def test_a_value_that_is_not_text(self):
        self.refused(changed(["color", "tokens", 0, "value"], None), "bg-app: its value and its usage must be text")

    def test_a_text_style_with_a_part_missing(self):
        style = {"name": "body", "lineHeight": "18px", "fontWeight": 400, "usage": "Text."}
        self.refused(changed(["type", "groups", 0, "styles", 0], style), "body: the text style has no 'fontSize'")

    def test_a_weight_that_is_not_a_number(self):
        self.refused(changed(["type", "groups", 0, "styles", 0, "fontWeight"], True), "body: the weight")

    def test_an_alpha_above_one(self):
        value = {"dark": "0 2px 8px rgba(0,0,0,1.001)", "light": "0 2px 8px rgba(0,0,0,0.1)"}
        self.refused(changed(["shadow", "tokens", 0, "value"], value), "shadow-floating")

    def test_a_negative_size_or_blur(self):
        self.refused(changed(["radius", "tokens", 0, "value"], "-4px"), "radius-sm: '-4px'")
        value = {"dark": "0 2px -8px rgba(0,0,0,0.1)", "light": "0 2px 8px rgba(0,0,0,0.1)"}
        self.refused(changed(["shadow", "tokens", 0, "value"], value), "shadow-floating: '-8px'")

    def test_an_easing_that_runs_backwards_in_time(self):
        self.refused(changed(["easing", "tokens", 0, "value"], "cubic-bezier(2, 0, 0.5, 1)"), "ease-out: x1 and x2")

    def test_a_name_that_is_a_newer_c_plus_plus_word(self):
        self.refused(changed(["color", "tokens", 0, "name"], "concept"), "'concept' is a word of the C++ language")

    def test_two_constants_of_one_name_in_different_groups(self):
        self.refused(changed(["size", "tokens", 0, "name"], "space-2"), "the constant 'space-2' appears twice")

    def test_a_reference_that_leads_back(self):
        tokens = changed(["color", "tokens", 1, "value"], {"dark": "{window-hover}", "light": "#000000"})
        self.refused(tokens, "its references lead back to")

    def test_a_shadow_in_another_form(self):
        value = {"dark": "inset 0 1px #000", "light": "0 2px 8px rgba(0,0,0,0.1)"}
        self.refused(changed(["shadow", "tokens", 0, "value"], value), "shadow-floating")


if __name__ == "__main__":
    unittest.main()
