"""Writes src/ui/tokens.hpp from assets/design/tokens.json, the Kestrel design system's tokens.

    python tools/tokens/generate.py            write the header
    python tools/tokens/generate.py --check    fail if the committed header is out of date

Every token in the file is generated. The file comes from a design system made for HTML and CSS,
so values arrive as CSS text ("8px", "120ms", "#0e1013", "cubic-bezier(...)", a box shadow) and
are turned here into numbers C++ can use. A value in a form this script does not know stops it
with a message that names the token: it never guesses.

Only the Python standard library is used.
"""

import json
import re
import sys
import textwrap
from pathlib import Path

REPOSITORY = Path(__file__).resolve().parents[2]
TOKENS_JSON = REPOSITORY / "assets" / "design" / "tokens.json"
TOKENS_HPP = REPOSITORY / "src" / "ui" / "tokens.hpp"

# A token's name becomes a C++ name, so it must not be one of the language's words.
CPP_WORDS = set(
    """alignas alignof and and_eq asm auto bitand bitor bool break case catch char char8_t char16_t
    char32_t class compl concept const consteval constexpr constinit const_cast continue co_await
    co_return co_yield decltype default delete do double dynamic_cast else enum explicit export
    extern false float for friend goto if inline int long mutable namespace new noexcept not not_eq
    nullptr operator or or_eq private protected public register reinterpret_cast requires return
    short signed sizeof static static_assert static_cast struct switch template this thread_local
    throw true try typedef typeid typename union unsigned using virtual void volatile wchar_t while
    xor xor_eq""".split()
)

# The groups of tokens that are lists of {name, value, usage}. Text styles have their own shape.
TOKEN_GROUPS = ["color", "spacing", "radius", "size", "duration", "easing", "shadow", "zIndex"]

COMMENT_WIDTH = 96


class TokenError(Exception):
    """A token this script cannot turn into C++. The message names the token."""


def identifier(name, upper):
    """A token's name as a C++ name: bg-panel -> bg_panel, or space-2 -> SPACE_2."""
    if not re.fullmatch(r"[a-z][a-z0-9]*(-[a-z0-9]+)*", name):
        raise TokenError(f"'{name}' is not a name of lower-case words joined by hyphens")
    result = name.replace("-", "_")
    if result in CPP_WORDS:
        raise TokenError(f"'{name}' is a word of the C++ language and cannot be a name")
    return result.upper() if upper else result


def number(value):
    """A number as a C++ float: 8 -> 8.0F, 0.58 -> 0.58F."""
    return f"{float(value)}F"


def with_unit(token_name, value, unit, signed=False):
    """The number in a value such as '8px' or '120ms'. A minus sign is accepted only if `signed`."""
    sign = "-?" if signed else ""
    match = re.fullmatch(f"({sign}\\d+(?:\\.\\d+)?){unit}", str(value))
    if not match:
        kind = "a number" if signed else "a number, zero or above,"
        raise TokenError(f"{token_name}: '{value}' is not {kind} followed by '{unit}'")
    return float(match.group(1))


def hex_colour(token_name, value):
    """A colour written #rrggbb or #rrggbbaa as a C++ number 0xRRGGBBAA."""
    match = re.fullmatch(r"#([0-9a-fA-F]{6})([0-9a-fA-F]{2})?", value)
    if not match:
        raise TokenError(f"{token_name}: '{value}' is not a colour written #rrggbb or #rrggbbaa")
    return "0x" + match.group(1).lower() + (match.group(2) or "ff").lower()


def rgba_colour(token_name, value):
    """A colour written rgba(r,g,b,a) as a C++ number 0xRRGGBBAA."""
    match = re.fullmatch(r"rgba\((\d+),\s*(\d+),\s*(\d+),\s*(\d*\.?\d+)\)", value)
    if not match:
        raise TokenError(f"{token_name}: '{value}' is not a colour written rgba(r,g,b,a)")
    red, green, blue = (int(part) for part in match.group(1, 2, 3))
    if max(red, green, blue) > 255 or float(match.group(4)) > 1:
        raise TokenError(f"{token_name}: '{value}' has a part above its range")
    alpha = int(float(match.group(4)) * 255 + 0.5)  # round() would take an exact half to the even number
    return f"0x{red:02x}{green:02x}{blue:02x}{alpha:02x}"


def comment(text, indent=""):
    """A token's usage sentence as C++ comment lines."""
    lines = textwrap.wrap(" ".join(text.split()), COMMENT_WIDTH - len(indent))
    return [f"{indent}// {line}" for line in lines]


def unique(names, what):
    seen = set()
    for name in names:
        if name in seen:
            raise TokenError(f"the {what} '{name}' appears twice")
        seen.add(name)


def check_token(group, token):
    """Stops on a token that is not exactly a name, a value and a usage, each of them text."""
    name = token.get("name") if isinstance(token, dict) else None
    if not isinstance(name, str):
        raise TokenError(f"a token in '{group}' has no name")
    if set(token) != {"name", "value", "usage"}:
        raise TokenError(f"{name}: a token is a name, a value and a usage; this one has {sorted(token)}")
    value = token["value"]
    values = list(value.values()) if isinstance(value, dict) else [value]
    if not values or not all(isinstance(item, str) for item in values + [token["usage"]]):
        raise TokenError(f"{name}: its value and its usage must be text")


def themed(token, theme_ids):
    """A token's value in each theme. A value given once is the same in every theme."""
    value = token["value"]
    if isinstance(value, str):
        return {theme: value for theme in theme_ids}
    missing = [theme for theme in theme_ids if theme not in value]
    if missing:
        raise TokenError(f"{token['name']}: no value for the theme '{missing[0]}'")
    extra = [theme for theme in value if theme not in theme_ids]
    if extra:
        raise TokenError(f"{token['name']}: a value for '{extra[0]}', which is not a theme")
    return value


def generate_colours(tokens, theme_ids, out):
    colours = tokens["color"]["tokens"]
    unique([token["name"] for token in colours], "colour")
    by_name = {token["name"]: token for token in colours}

    def resolved(token, theme):
        """The colour's value in a theme, following references such as {bg-hover} to their end."""
        followed = [token["name"]]
        while True:
            value = themed(by_name[followed[-1]], theme_ids)[theme]
            reference = re.fullmatch(r"\{(.+)\}", value)
            if not reference:
                return hex_colour(followed[-1], value)
            if reference.group(1) not in by_name:
                raise TokenError(f"{followed[-1]}: '{value}' refers to no colour")
            if reference.group(1) in followed:
                raise TokenError(f"{token['name']}: its references lead back to '{reference.group(1)}'")
            followed.append(reference.group(1))

    out.append("// A colour of the design system, by its token's name. ui::colour gives it in the theme in use.")
    out.append("enum class Colour {")
    for token in colours:
        out.extend(comment(token["usage"], "    "))
        out.append(f"    {identifier(token['name'], upper=False)},")
    out.append("};")
    out.append(f"inline constexpr int COLOUR_COUNT = {len(colours)};")
    out.append("")
    out.append("// Each colour in each theme, as 0xRRGGBBAA: the design system's own order, so that a value")
    out.append("// here can be read against tokens.json. Index it with a Theme and a Colour.")
    out.append("inline constexpr u32 COLOURS[THEME_COUNT][COLOUR_COUNT] = {")
    for theme in theme_ids:
        out.append(f"    {{ // {theme}")
        for token in colours:
            out.append(f"        {resolved(token, theme)}, // {identifier(token['name'], upper=False)}")
        out.append("    },")
    out.append("};")


def generate_numbers(tokens, group, unit, scale, title, out):
    """A group of tokens that are each one number, as named constants."""
    group_tokens = tokens[group]["tokens"]
    unique([token["name"] for token in group_tokens], group + " token")
    out.append(f"// {title}")
    for token in group_tokens:
        out.extend(comment(token["usage"]))
        value = with_unit(token["name"], token["value"], unit) * scale
        out.append(f"inline constexpr float {identifier(token['name'], upper=True)} = {number(round(value, 6))};")


def generate_z_order(tokens, out):
    z_tokens = tokens["zIndex"]["tokens"]
    unique([token["name"] for token in z_tokens], "zIndex token")
    out.append("// Which layer draws over which: a higher number is nearer the person.")
    for token in z_tokens:
        if not re.fullmatch(r"-?\d{1,9}", token["value"]):
            raise TokenError(f"{token['name']}: '{token['value']}' is not a whole number of up to nine digits")
        out.extend(comment(token["usage"]))
        # Written from the number, not the text: C++ would read "010" as eight.
        out.append(f"inline constexpr int {identifier(token['name'], upper=True)} = {int(token['value'])};")


def generate_easing(tokens, out):
    easing = tokens["easing"]["tokens"]
    unique([token["name"] for token in easing], "easing token")
    out.append("// A timing curve: the two inner control points of a cubic Bezier from (0, 0) to (1, 1), where x")
    out.append("// is the share of the time gone and y the share of the change made.")
    out.append("struct Easing {")
    out.append("    float x1, y1, x2, y2;")
    out.append("};")
    for token in easing:
        match = re.fullmatch(r"cubic-bezier\(([^)]*)\)", token["value"])
        parts = [part.strip() for part in match.group(1).split(",")] if match else []
        if len(parts) != 4 or not all(re.fullmatch(r"-?\d*\.?\d+", part) for part in parts):
            raise TokenError(f"{token['name']}: '{token['value']}' is not cubic-bezier(x1, y1, x2, y2)")
        if not (0 <= float(parts[0]) <= 1 and 0 <= float(parts[2]) <= 1):
            raise TokenError(f"{token['name']}: x1 and x2 of '{token['value']}' must be from 0 to 1")
        out.extend(comment(token["usage"]))
        numbers = ", ".join(number(part) for part in parts)
        out.append(f"inline constexpr Easing {identifier(token['name'], upper=True)} = {{{numbers}}};")


MOST_SHADOW_LAYERS = 4


def shadow_layers(token_name, value):
    """The layers of a CSS box shadow: 'x y blur [spread] colour', separated by commas."""
    layers = []
    # A comma inside rgba(...) does not separate layers.
    for layer in re.split(r",\s*(?![^(]*\))", value):
        match = re.fullmatch(r"(\S+) (\S+) (\S+)(?: (\S+))? (rgba\([^)]*\))", layer.strip())
        if not match:
            raise TokenError(f"{token_name}: '{layer.strip()}' is not 'x y blur [spread] rgba(...)'")
        lengths = []
        # The offsets and the spread may be negative; the blur may not.
        for position, length in enumerate(match.group(1, 2, 3, 4)):
            if length is None or length == "0":
                lengths.append(0.0)
            else:
                lengths.append(with_unit(token_name, length, "px", signed=position != 2))
        layers.append((lengths, rgba_colour(token_name, match.group(5))))
    if not 1 <= len(layers) <= MOST_SHADOW_LAYERS:
        raise TokenError(f"{token_name}: a shadow has 1 to {MOST_SHADOW_LAYERS} layers, not {len(layers)}")
    return layers


def generate_shadows(tokens, theme_ids, out):
    shadows = tokens["shadow"]["tokens"]
    unique([token["name"] for token in shadows], "shadow token")
    out.append("// One layer of a shadow: its offset, how far it blurs and spreads, in logical pixels, and its")
    out.append("// colour as 0xRRGGBBAA. A layer with no blur and a spread of 1 is a hairline round the surface.")
    out.append("struct ShadowLayer {")
    out.append("    float x, y, blur, spread;")
    out.append("    u32 colour;")
    out.append("};")
    out.append("")
    out.append(f"inline constexpr int MOST_SHADOW_LAYERS = {MOST_SHADOW_LAYERS};")
    out.append("")
    out.append("// A shadow is its layers in CSS's order, the first on top: draw them last to first. Index a")
    out.append("// shadow with a Theme.")
    out.append("struct Shadow {")
    out.append("    int layer_count;")
    out.append("    ShadowLayer layers[MOST_SHADOW_LAYERS];")
    out.append("};")
    for token in shadows:
        out.extend(comment(token["usage"]))
        out.append(f"inline constexpr Shadow {identifier(token['name'], upper=True)}[THEME_COUNT] = {{")
        values = themed(token, theme_ids)
        for theme in theme_ids:
            layers = shadow_layers(token["name"], values[theme])
            text = ", ".join(
                "{" + ", ".join([*map(number, lengths), colour]) + "}" for lengths, colour in layers
            )
            out.append(f"    {{{len(layers)}, {{{text}}}}}, // {theme}")
        out.append("};")


def generate_text(tokens, out):
    families = tokens["type"]["families"]
    # The header says only whether a style is monospaced, so a third family could not be told apart.
    if set(families) != {"sans", "mono"}:
        raise TokenError(f"the font families must be 'sans' and 'mono', not {sorted(families)}")
    groups = tokens["type"]["groups"]
    styles = [(group, style) for group in groups for style in group["styles"]]
    unique([style["name"] for _, style in styles], "text style")

    out.append("// The fonts of each family, first choice first, as the design system lists them for a browser.")
    for family, stack in families.items():
        names = [name.strip().strip('"') for name in stack.split(",")]
        listed = ", ".join(json.dumps(name) for name in names)
        out.append(f"inline constexpr const char* FONT_FAMILY_{identifier(family, upper=True)}[] = {{{listed}}};")
    out.append("")
    out.append("// A text style of the design system, by its name.")
    out.append("enum class Text {")
    for _, style in styles:
        out.extend(comment(style["usage"], "    "))
        out.append(f"    {identifier(style['name'], upper=False)},")
    out.append("};")
    out.append(f"inline constexpr int TEXT_COUNT = {len(styles)};")
    out.append("")
    out.append("// `size` and `line_height` are in logical pixels. `weight` is the CSS font weight: 400 regular,")
    out.append("// 500 medium, 600 semibold. `letter_spacing` is in ems, a share of the size. `is_mono` chooses the")
    out.append("// monospaced family.")
    out.append("struct TextStyle {")
    out.append("    float size;")
    out.append("    float line_height;")
    out.append("    int weight;")
    out.append("    float letter_spacing;")
    out.append("    bool is_mono;")
    out.append("};")
    out.append("")
    out.append("// Index it with a Text.")
    out.append("inline constexpr TextStyle TEXT_STYLES[TEXT_COUNT] = {")
    for group, style in styles:
        name = style["name"]
        unknown = set(style) - {"name", "fontSize", "lineHeight", "fontWeight", "letterSpacing", "usage", "sample"}
        if unknown:
            raise TokenError(f"{name}: this script does not know the text style's '{sorted(unknown)[0]}'")
        if group["family"] not in families:
            raise TokenError(f"{name}: its group names the family '{group['family']}', which is not listed")
        missing = {"fontSize", "lineHeight", "fontWeight", "usage"} - set(style)
        if missing:
            raise TokenError(f"{name}: the text style has no '{sorted(missing)[0]}'")
        if type(style["fontWeight"]) is not int:  # isinstance would accept true and false
            raise TokenError(f"{name}: the weight '{style['fontWeight']}' is not a whole number")
        size = number(with_unit(name, style["fontSize"], "px"))
        line_height = number(with_unit(name, style["lineHeight"], "px"))
        spacing = number(with_unit(name, style.get("letterSpacing", "0em"), "em", signed=True))
        is_mono = "true" if group["family"] == "mono" else "false"
        out.append(
            f"    {{{size}, {line_height}, {style['fontWeight']}, {spacing}, {is_mono}}}, "
            f"// {identifier(name, upper=False)}"
        )
    out.append("};")


def generate(tokens):
    """The whole text of tokens.hpp for the tokens of a design system."""
    # A group this script has never seen must stop it, or its tokens would be left out unnoticed.
    known = {"name", "version", "color", "type", "spacing", "radius", "size", "duration", "easing", "shadow", "zIndex"}
    unknown = set(tokens) - known
    if unknown:
        raise TokenError(f"this script does not know the group '{sorted(unknown)[0]}'")

    for group in TOKEN_GROUPS:
        for token in tokens[group]["tokens"]:
            check_token(group, token)
    # Every group but the colours becomes constants in one namespace, so their names must not clash.
    unique([token["name"] for group in TOKEN_GROUPS[1:] for token in tokens[group]["tokens"]], "constant")

    theme_ids = [theme["id"] for theme in tokens["color"]["themes"]]
    unique(theme_ids, "theme")

    out = [
        "// Generated by tools/tokens/generate.py from assets/design/tokens.json, the Kestrel design",
        "// system's tokens. Do not edit: copy the design system's new tokens.json into assets/design/",
        "// and run `task tokens`.",
        "//",
        "// The comment on each token is the design system's own sentence on where to use it. It may",
        "// describe things the value does not hold, such as an opacity to draw a colour at.",
        "//",
        "// clang-format off",
        "#pragma once",
        "",
        '#include "base/types.hpp"',
        "",
        "namespace kestrel::ui {",
        "",
        "enum class Theme {",
    ]
    out.extend(f"    {identifier(theme, upper=False)}," for theme in theme_ids)
    out.append("};")
    out.append(f"inline constexpr int THEME_COUNT = {len(theme_ids)};")

    out.append("")
    generate_colours(tokens, theme_ids, out)
    out.append("")
    generate_numbers(tokens, "spacing", "px", 1, "Spacing, in logical pixels.", out)
    out.append("")
    generate_numbers(tokens, "radius", "px", 1, "Corner radii, in logical pixels.", out)
    out.append("")
    generate_numbers(tokens, "size", "px", 1, "Sizes, in logical pixels.", out)
    out.append("")
    generate_numbers(tokens, "duration", "ms", 0.001, "Durations, in seconds.", out)
    out.append("")
    generate_easing(tokens, out)
    out.append("")
    generate_shadows(tokens, theme_ids, out)
    out.append("")
    generate_z_order(tokens, out)
    out.append("")
    generate_text(tokens, out)

    out.extend(["", "} // namespace kestrel::ui", ""])
    return "\n".join(out)


def main(arguments):
    try:
        header = generate(json.loads(TOKENS_JSON.read_text(encoding="utf-8")))
    except (TokenError, KeyError, json.JSONDecodeError) as failure:
        print(f"tokens: {TOKENS_JSON.name}: {failure}", file=sys.stderr)
        return 1

    if arguments == ["--check"]:
        committed = TOKENS_HPP.read_text(encoding="utf-8") if TOKENS_HPP.exists() else ""
        if committed != header:
            print(f"tokens: {TOKENS_HPP.name} is out of date. Run `task tokens` and commit it.", file=sys.stderr)
            return 1
        return 0
    if arguments:
        print("tokens: the only argument is --check", file=sys.stderr)
        return 2

    TOKENS_HPP.write_text(header, encoding="utf-8", newline="\n")
    print(f"tokens: wrote {TOKENS_HPP.relative_to(REPOSITORY).as_posix()}")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
