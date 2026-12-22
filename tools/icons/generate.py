"""Writes the icons in assets/design/icons as C++ data, for building into Kestrel.

    python tools/icons/generate.py <folder to write into>

It writes icon_data.hpp and icon_data.cpp, which also hold the shapes of the logo in
assets/design/logo. Each icon is an SVG file from the design system, drawn
on a 24 by 24 grid as lines 1.75 units wide with round ends. A GPU draws straight edges, so every
curve in a path is cut here into short straight pieces, close enough to the curve that the
difference cannot be seen. Kestrel then only draws lines: it has no SVG reader of its own.

A file in a form this script does not know stops it with a message naming the file.

Only the Python standard library is used.
"""

import math
import re
import sys
from pathlib import Path
from xml.etree import ElementTree

ICONS = Path(__file__).resolve().parents[2] / "assets" / "design" / "icons"
LOGO = Path(__file__).resolve().parents[2] / "assets" / "design" / "logo" / "kestrel-icon.svg"

# How far a straight piece may stray from the curve it stands for, in grid units: about a
# hundredth of a pixel on a 16-pixel icon. The points are then written to four decimal places,
# which can add a twentieth of a thousandth to that.
FLATNESS = 0.02

# An open line shorter than this is drawn as a dot. The icons write a dot as "h.01", a line too
# short to see, which SVG shows as its two round ends on top of each other.
DOT_LENGTH = 0.05

# A name that is one of these cannot be an enum value in C++; it gets an underscore after it.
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


class IconError(Exception):
    """An icon file this script cannot turn into lines."""


def cubic_points(start, control_1, control_2, end):
    """The points after `start` of a cubic Bezier curve cut into straight pieces."""
    # How sharply the curve bends, from its second differences, decides how many pieces it needs.
    # The bound below needs the length of each second difference, not its larger part.
    bend = max(
        math.hypot(*(start[axis] - 2 * control_1[axis] + control_2[axis] for axis in (0, 1))),
        math.hypot(*(control_1[axis] - 2 * control_2[axis] + end[axis] for axis in (0, 1))),
    )
    pieces = max(1, math.ceil(math.sqrt(3 * bend / (4 * FLATNESS))))
    points = []
    for step in range(1, pieces + 1):
        t = step / pieces
        u = 1 - t
        points.append(
            tuple(
                u**3 * start[axis] + 3 * u * u * t * control_1[axis] + 3 * u * t * t * control_2[axis] + t**3 * end[axis]
                for axis in (0, 1)
            )
        )
    return points


def arc_points(start, radius_x, radius_y, rotation_degrees, large_arc, sweep, end):
    """The points after `start` of an SVG elliptical arc cut into straight pieces.

    SVG gives an arc by its two ends, its radii and two flags; drawing it needs its centre and its
    two angles. The conversion is the one in the SVG specification, "Conversion from endpoint to
    center parameterization".
    """
    if start == end:
        return []
    radius_x, radius_y = abs(radius_x), abs(radius_y)
    if radius_x == 0 or radius_y == 0:
        return [end]
    cos_r = math.cos(math.radians(rotation_degrees))
    sin_r = math.sin(math.radians(rotation_degrees))

    # The start, seen from the midpoint of the two ends, in the ellipse's own axes.
    half_x, half_y = (start[0] - end[0]) / 2, (start[1] - end[1]) / 2
    x1 = cos_r * half_x + sin_r * half_y
    y1 = -sin_r * half_x + cos_r * half_y

    # Radii too small to reach from one end to the other are grown until they just do.
    too_small = (x1 / radius_x) ** 2 + (y1 / radius_y) ** 2
    if too_small > 1:
        radius_x *= math.sqrt(too_small)
        radius_y *= math.sqrt(too_small)

    numerator = (radius_x * radius_y) ** 2 - (radius_x * y1) ** 2 - (radius_y * x1) ** 2
    denominator = (radius_x * y1) ** 2 + (radius_y * x1) ** 2
    factor = math.sqrt(max(numerator / denominator, 0))
    if large_arc == sweep:
        factor = -factor
    centre_x1 = factor * radius_x * y1 / radius_y
    centre_y1 = -factor * radius_y * x1 / radius_x
    centre_x = cos_r * centre_x1 - sin_r * centre_y1 + (start[0] + end[0]) / 2
    centre_y = sin_r * centre_x1 + cos_r * centre_y1 + (start[1] + end[1]) / 2

    first_angle = math.atan2((y1 - centre_y1) / radius_y, (x1 - centre_x1) / radius_x)
    last_angle = math.atan2((-y1 - centre_y1) / radius_y, (-x1 - centre_x1) / radius_x)
    turn = last_angle - first_angle
    if sweep and turn < 0:
        turn += 2 * math.pi
    if not sweep and turn > 0:
        turn -= 2 * math.pi

    # A chord of a circle of radius r strays from it by r * (1 - cos(half its angle)).
    largest_radius = max(radius_x, radius_y)
    step = 2 * math.acos(max(1 - FLATNESS / largest_radius, -1))
    pieces = max(1, math.ceil(abs(turn) / step))
    points = []
    for index in range(1, pieces + 1):
        angle = first_angle + turn * index / pieces
        x, y = radius_x * math.cos(angle), radius_y * math.sin(angle)
        points.append((cos_r * x - sin_r * y + centre_x, sin_r * x + cos_r * y + centre_y))
    points[-1] = end  # exactly, so that lines meet
    return points


# How many numbers each path command takes.
NUMBERS = {"M": 2, "L": 2, "H": 1, "V": 1, "C": 6, "S": 4, "A": 7, "Z": 0}


def path_lines(path):
    """The lines of an SVG path: a list of (points, is_closed)."""
    tokens = re.findall(r"[A-Za-z]|-?(?:\d+\.?\d*|\.\d+)(?:[eE][-+]?\d+)?", path)
    if "".join(tokens) != re.sub(r"[\s,]+", "", path):
        raise IconError(f"the path has something that is neither a command nor a number: '{path}'")

    lines = []
    points = []  # the line being drawn
    current = (0.0, 0.0)
    last_control = None  # the second control point of the cubic just drawn, for S
    started = False  # an M has been seen
    position = 0

    def finish(closed):
        nonlocal points
        if len(points) > 1 or (closed and points):
            lines.append((points, closed))
        points = []

    while position < len(tokens):
        command = tokens[position]
        position += 1
        if command.upper() not in NUMBERS:
            raise IconError(f"the path command '{command}' is not one this script knows")
        relative = command.islower()
        kind = command.upper()
        count = NUMBERS[kind]

        if kind == "Z":  # back to where the line started
            if not started:
                raise IconError("the path closes a line before it has a starting point")
            if points:
                current = points[0]
            finish(closed=True)
            last_control = None
            continue

        # A command's numbers may repeat without the letter: "l6 6 6-6" is two lines.
        while True:
            numbers = tokens[position : position + count]
            if len(numbers) < count or any(number.isalpha() for number in numbers):
                raise IconError(f"the path command '{command}' has too few numbers")
            values = [float(number) for number in numbers]
            position += count
            base = current if relative else (0.0, 0.0)

            # Any other command needs a starting point. After a Z it starts from where that
            # line began, as SVG says.
            if kind != "M":
                if not started:
                    raise IconError("the path draws before it has a starting point")
                if not points:
                    points = [current]

            if kind == "M":
                started = True
                finish(closed=False)
                current = (base[0] + values[0], base[1] + values[1])
                points = [current]
                kind = "L"  # numbers after the first pair of an M are lines
            elif kind == "L":
                current = (base[0] + values[0], base[1] + values[1])
                points.append(current)
            elif kind == "H":
                current = (base[0] + values[0], current[1])
                points.append(current)
            elif kind == "V":
                current = (current[0], base[1] + values[0])
                points.append(current)
            elif kind in ("C", "S"):
                if kind == "C":
                    control_1 = (base[0] + values[0], base[1] + values[1])
                    values = values[2:]
                elif last_control is not None:  # S: the last control point, mirrored in the current point
                    control_1 = (2 * current[0] - last_control[0], 2 * current[1] - last_control[1])
                else:
                    control_1 = current
                control_2 = (base[0] + values[0], base[1] + values[1])
                end = (base[0] + values[2], base[1] + values[3])
                points.extend(cubic_points(current, control_1, control_2, end))
                current = end
                last_control = control_2
            else:  # A
                if values[3] not in (0, 1) or values[4] not in (0, 1):
                    raise IconError("an arc's two flags must each be 0 or 1")
                end = (base[0] + values[5], base[1] + values[6])
                points.extend(arc_points(current, values[0], values[1], values[2], values[3] == 1, values[4] == 1, end))
                current = end

            if kind not in ("C", "S"):
                last_control = None
            if position == len(tokens) or tokens[position].isalpha():
                break

    finish(closed=False)
    return lines


def is_convex(points):
    """Whether a closed line turns the same way at every corner."""
    signs = set()
    for index in range(len(points)):
        a, b, c = points[index], points[(index + 1) % len(points)], points[(index + 2) % len(points)]
        cross = (b[0] - a[0]) * (c[1] - b[1]) - (b[1] - a[1]) * (c[0] - b[0])
        if abs(cross) > 1e-9:
            signs.add(cross > 0)
    return len(signs) <= 1


SVG_NAMESPACE = "{http://www.w3.org/2000/svg}"


def signed_area(points):
    """A closed line's area: above zero if it runs clockwise on screen, where y grows downwards."""
    return sum(
        points[index][0] * points[(index + 1) % len(points)][1] - points[(index + 1) % len(points)][0] * points[index][1]
        for index in range(len(points))
    ) / 2


def icon_lines(svg):
    """An icon's lines: dictionaries with points, is_closed, is_dot, is_stroked and is_filled."""
    try:
        root = ElementTree.fromstring(svg)
    except ElementTree.ParseError as failure:
        raise IconError(f"it is not well-formed XML: {failure}") from failure
    if root.tag != SVG_NAMESPACE + "svg":
        raise IconError("it is not one <svg> element")
    # Exactly the attributes the design system's icons have. Another one, a transform or an
    # opacity for instance, would change the picture in a way this script does not carry out.
    expected = {
        "width": "24",
        "height": "24",
        "viewBox": "0 0 24 24",
        "stroke": "currentColor",
        "stroke-width": "1.75",
        "stroke-linecap": "round",
        "stroke-linejoin": "round",
    }
    for name, value in expected.items():
        if root.get(name) != value:
            raise IconError(f"its {name} is '{root.get(name)}', not '{value}'")
    if root.get("fill") not in ("none", "currentColor"):
        raise IconError(f"its fill is '{root.get('fill')}', not 'none' or 'currentColor'")
    unknown = set(root.keys()) - set(expected) - {"fill"}
    if unknown:
        raise IconError(f"its <svg> has an attribute this script does not know: '{sorted(unknown)[0]}'")

    lines = []
    for path in root:
        if path.tag != SVG_NAMESPACE + "path":
            raise IconError("it has something other than <path> elements")
        if set(path.keys()) - {"d", "fill", "stroke"} or len(path) > 0:
            raise IconError(f"a path has an attribute or a child this script does not know: {sorted(path.keys())}")
        fill = path.get("fill", root.get("fill"))
        stroke = path.get("stroke", "currentColor")
        if fill not in ("none", "currentColor") or stroke not in ("none", "currentColor"):
            raise IconError(f"a path's fill '{fill}' or stroke '{stroke}' is not 'none' or 'currentColor'")
        is_filled = fill == "currentColor"
        is_stroked = stroke == "currentColor"
        if not is_filled and not is_stroked:
            raise IconError("a path is neither filled nor stroked")

        lines_of_path = path_lines(path.get("d", ""))
        if not lines_of_path:
            raise IconError("a path draws nothing")
        for points, is_closed in lines_of_path:
            length = sum(math.dist(points[index], points[index + 1]) for index in range(len(points) - 1))
            is_dot = not is_closed and length < DOT_LENGTH
            if is_closed and len(points) > 1 and math.dist(points[0], points[-1]) < 1e-9:
                points = points[:-1]  # the closing point repeats the first
            if is_closed and len(points) < 2:
                raise IconError("a closed line has fewer than two points")
            if is_filled:
                if not (is_closed and is_convex(points)) or signed_area(points) == 0:
                    raise IconError("a filled shape must be closed, convex and not flat, which is all Kestrel can fill")
                # Dear ImGui smooths a filled shape's edge correctly only if it runs clockwise on screen.
                if signed_area(points) < 0:
                    points = points[::-1]
            lines.append(
                {
                    "points": points[:1] if is_dot else points,
                    "is_closed": is_closed,
                    "is_dot": is_dot,
                    "is_stroked": is_stroked,
                    "is_filled": is_filled,
                }
            )
    if not lines:
        raise IconError("it draws nothing")
    for line in lines:
        for x, y in line["points"]:
            if not (0 <= x <= 24 and 0 <= y <= 24):
                raise IconError(f"a point ({x:.2f}, {y:.2f}) lies outside its 24 by 24 grid")
    return lines


def enum_name(file_name):
    """An icon's name in C++, from its file's: chevron-down.svg -> chevron_down, case.svg -> case_."""
    stem = Path(file_name).stem
    if not re.fullmatch(r"[a-z][a-z0-9]*(-[a-z0-9]+)*", stem):
        raise IconError("its name is not lower-case words joined by hyphens")
    name = stem.replace("-", "_")
    return name + "_" if name in CPP_WORDS else name


HEADER = """\
// Generated by tools/icons/generate.py from the files in assets/design/icons. Do not edit.
#pragma once

namespace kestrel::ui {

// One line of an icon. Its points are `point_count` entries of ICON_POINTS from `first_point`, on
// the icon's 24 by 24 grid. A closed line ends where it began. A dot is one point, drawn as a
// disc. A filled line is a convex shape filled with the icon's colour; a line that is not stroked
// is only filled.
struct IconLine {
    int first_point;
    int point_count;
    bool is_closed;
    bool is_dot;
    bool is_stroked;
    bool is_filled;
};

// An icon is `line_count` entries of ICON_LINES from `first_line`.
struct IconShape {
    int first_line;
    int line_count;
};

"""


def logo_shapes(svg):
    """The logo's shapes: its tile's corner radius, where its ground starts, and its bird's outline.

    The logo is drawn on a 32 by 32 grid: a blue tile with rounded corners, a sand-coloured ground
    across its foot, and a white bird. The file gives the tile as a rounded rectangle that clips
    two plain ones, and the bird as a path of straight lines. Its colours are the brand colours
    in the design tokens, which is where Kestrel takes them from.
    """
    try:
        root = ElementTree.fromstring(svg)
    except ElementTree.ParseError as failure:
        raise IconError(f"it is not well-formed XML: {failure}") from failure
    if root.get("viewBox") != "0 0 32 32":
        raise IconError(f"its viewBox is '{root.get('viewBox')}', not '0 0 32 32'")

    tile = root.find(f"{SVG_NAMESPACE}defs/{SVG_NAMESPACE}clipPath/{SVG_NAMESPACE}rect")
    rectangles = root.findall(f"{SVG_NAMESPACE}g/{SVG_NAMESPACE}rect")
    birds = root.findall(f"{SVG_NAMESPACE}path")
    if tile is None or len(rectangles) != 2 or len(birds) != 1:
        raise IconError("it is not a clipped tile, a ground and one bird, the form this script knows")
    if (tile.get("width"), tile.get("height")) != ("32", "32") or rectangles[1].get("width") != "32":
        raise IconError("its tile or its ground does not span the 32 by 32 grid")

    lines = path_lines(birds[0].get("d", ""))
    if len(lines) != 1 or not lines[0][1]:
        raise IconError("its bird is not one closed outline")
    bird = lines[0][0]
    if math.dist(bird[0], bird[-1]) < 1e-9:
        bird = bird[:-1]
    return {"radius": float(tile.get("rx")), "ground_top": float(rectangles[1].get("y")), "bird": bird}


def generate(icons, logo):
    """The text of icon_data.hpp and icon_data.cpp for (name, lines) pairs and the logo's shapes."""
    header = [HEADER, "// An icon of the design system, by its file's name.\n", "enum class Icon {\n"]
    header.extend(f"    {name},\n" for name, _ in icons)
    header.append("};\n")
    header.append(f"inline constexpr int ICON_COUNT = {len(icons)};\n\n")

    points = []
    line_rows = []
    icon_rows = []
    most_points = 0
    for name, lines in icons:
        icon_rows.append(f"    {{{len(line_rows)}, {len(lines)}}}, // {name}")
        for line in lines:
            flags = ", ".join("true" if line[flag] else "false" for flag in ("is_closed", "is_dot", "is_stroked", "is_filled"))
            line_rows.append(f"    {{{len(points)}, {len(line['points'])}, {flags}}},")
            points.extend(line["points"])
            most_points = max(most_points, len(line["points"]))

    header.append("// The most points any one line has, for a buffer to draw it from.\n")
    header.append(f"inline constexpr int ICON_MOST_POINTS = {most_points};\n\n")
    header.append("// Index ICONS and ICON_NAMES with an Icon. A name is the icon's file name without .svg.\n")
    header.append("extern const IconShape ICONS[ICON_COUNT];\n")
    header.append("extern const char* const ICON_NAMES[ICON_COUNT];\n")
    header.append("extern const IconLine ICON_LINES[];\n")
    header.append("extern const float ICON_POINTS[][2];\n\n")
    header.append("// The logo, on a 32 by 32 grid: the radius of its tile's corners, where its ground starts\n")
    header.append("// below the top, and its bird's outline, which is not convex.\n")
    header.append(f"inline constexpr float LOGO_RADIUS = {logo['radius']}F;\n")
    header.append(f"inline constexpr float LOGO_GROUND_TOP = {logo['ground_top']}F;\n")
    header.append(f"inline constexpr int LOGO_BIRD_POINTS = {len(logo['bird'])};\n")
    header.append("extern const float LOGO_BIRD[LOGO_BIRD_POINTS][2];\n")
    header.append("\n} // namespace kestrel::ui\n")

    source = [
        "// Generated by tools/icons/generate.py from the files in assets/design/icons. Do not edit.",
        '#include "icon_data.hpp"',
        "",
        "namespace kestrel::ui {",
        "",
        "const IconShape ICONS[ICON_COUNT] = {",
        *icon_rows,
        "};",
        "",
        "const char* const ICON_NAMES[ICON_COUNT] = {",
        *(f'    "{name.rstrip("_").replace("_", "-")}",' for name, _ in icons),
        "};",
        "",
        "const IconLine ICON_LINES[] = {",
        *line_rows,
        "};",
        "",
        "const float ICON_POINTS[][2] = {",
        *(f"    {{{round(x, 4)}F, {round(y, 4)}F}}," for x, y in points),
        "};",
        "",
        "const float LOGO_BIRD[LOGO_BIRD_POINTS][2] = {",
        *(f"    {{{round(x, 4)}F, {round(y, 4)}F}}," for x, y in logo["bird"]),
        "};",
        "",
        "} // namespace kestrel::ui",
        "",
    ]
    return "".join(header), "\n".join(source)


def icon_files():
    return sorted(ICONS.glob("*.svg"))


def main(arguments):
    if len(arguments) != 1:
        print("icons: give the folder to write into", file=sys.stderr)
        return 2
    icons = []
    for path in icon_files():
        try:
            icons.append((enum_name(path.name), icon_lines(path.read_text(encoding="utf-8"))))
        # ValueError covers a file that is not UTF-8; OverflowError, a number too large to work with.
        except (OSError, ValueError, OverflowError, IconError) as failure:
            print(f"icons: {path.name}: {failure}", file=sys.stderr)
            return 1
    try:
        logo = logo_shapes(LOGO.read_text(encoding="utf-8"))
    except (OSError, ValueError, TypeError, IconError) as failure:
        print(f"icons: {LOGO.name}: {failure}", file=sys.stderr)
        return 1
    header, source = generate(icons, logo)

    folder = Path(arguments[0])
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "icon_data.hpp").write_text(header, encoding="utf-8", newline="\n")
    (folder / "icon_data.cpp").write_text(source, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
