"""Tests of tools/fonts/generate.py."""

import struct
import unittest

import generate


def font(units_per_em=1000, ascender=1000, descender=-300, tables=(b"head", b"hhea")):
    """The smallest file generate.py will read: a table directory, a head table and an hhea table."""
    directory_size = 12 + 16 * len(tables)
    data = bytearray(struct.pack(">IHHHH", 0x00010000, len(tables), 0, 0, 0))
    bodies = bytearray()
    for tag in tables:
        data += struct.pack(">4sIII", tag, 0, directory_size + len(bodies), 36)
        body = bytearray(36)
        if tag == b"head":
            struct.pack_into(">H", body, 18, units_per_em)
        if tag == b"hhea":
            struct.pack_into(">hh", body, 4, ascender, descender)
        bodies += body
    return bytes(data + bodies)


class LinePerEm(unittest.TestCase):
    def test_it_is_ascender_minus_descender_over_the_em(self):
        self.assertAlmostEqual(generate.line_per_em(font(1000, 1000, -300)), 1.3)
        self.assertAlmostEqual(generate.line_per_em(font(2048, 1900, -500)), 2400 / 2048)

    def test_the_tables_may_come_in_either_order(self):
        self.assertAlmostEqual(generate.line_per_em(font(tables=(b"hhea", b"head"))), 1.3)

    def test_geist_is_1_3(self):
        regular = (generate.FONTS / "Geist-Regular.ttf").read_bytes()
        self.assertAlmostEqual(generate.line_per_em(regular), 1.3)

    def refused(self, data, words):
        with self.assertRaises(generate.FontError) as raised:
            generate.line_per_em(data)
        self.assertIn(words, str(raised.exception))

    def test_a_file_that_is_too_short(self):
        self.refused(b"not a font", "too short")

    def test_a_file_without_a_table(self):
        self.refused(font(tables=(b"head",)), "no 'head' or no 'hhea' table")

    def test_a_directory_that_runs_past_the_end(self):
        self.refused(font()[:20], "runs past the end")

    def test_a_table_past_the_end(self):
        self.refused(font()[:60], "past the end of the file")
        # Every number that is read is still there, but the table says it is longer than the file.
        self.refused(font()[:-1], "'hhea' table lies past the end of the file")

    def test_a_table_that_says_it_is_too_short(self):
        short_head = bytearray(font())
        struct.pack_into(">I", short_head, 12 + 12, 18)  # the length in the first directory entry
        self.refused(bytes(short_head), "its 'head' table is too short")

    def test_an_em_of_zero(self):
        self.refused(font(units_per_em=0), "not above zero")

    def test_a_line_height_of_zero(self):
        self.refused(font(ascender=0, descender=0), "not above zero")


class WhatIsWritten(unittest.TestCase):
    def test_a_font_becomes_its_bytes_its_size_and_its_ratio(self):
        data = font(1000, 1000, -300)
        header, source = generate.generate([("TINY", data, generate.line_per_em(data))])
        self.assertIn("extern const FontFile TINY;", header)
        self.assertIn(f"const unsigned char TINY_DATA[{len(data)}] = {{", source)
        self.assertIn(f"const FontFile TINY = {{TINY_DATA, {len(data)}, 1.3F}};", source)
        written = source.split("= {\n")[1].split("};")[0].replace("\n", "")
        self.assertEqual(bytes(int(number) for number in written.rstrip(",").split(",")), data)

    def test_the_list_is_exactly_the_fonts_in_the_folder(self):
        listed = sorted(file_name for _, file_name in generate.FILES)
        present = sorted(path.name for path in generate.FONTS.glob("*.ttf"))
        self.assertEqual(listed, present)


if __name__ == "__main__":
    unittest.main()
