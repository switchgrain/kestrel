"""Tests of generate.py. Run with: python -m unittest discover -s tools/shaders -p "*_test.py"

These test what the script decides from Slang's reflection and what it writes. Running the
compiler itself is tested by the build, which compiles Kestrel's shaders with it.
"""

import contextlib
import io
import sys
import unittest

import generate


def entry(stage, *resources, parameters=()):
    """Slang's reflection of an entry point: each resource is a (name, kind, space, index, used)."""
    return {
        "name": "shade",
        "stage": stage,
        "parameters": list(parameters),
        "bindings": [{"name": name, "binding": {"kind": kind, "space": space, "index": index, "used": used}}
                     for name, kind, space, index, used in resources],
    }


def reflection(*resources):
    """Slang's reflection of a file with these resources, each a (name, kind, space, index)."""
    return {"parameters": [{"name": name, "binding": {"kind": kind, "space": space, "index": index},
                            "type": {"kind": "constantBuffer"}}
                           for name, kind, space, index in resources]}


CAMERA = ("camera", "constantBuffer", 1, 0)
LOOK = ("look", "constantBuffer", 3, 0)
LIGHT = ("light", "constantBuffer", 3, 1)


class UniformBuffers(unittest.TestCase):
    def test_each_stage_counts_the_buffers_in_its_own_space(self):
        vertex = entry("vertex", (*CAMERA, 1), (*LOOK, 0), (*LIGHT, 0))
        fragment = entry("fragment", (*CAMERA, 0), (*LOOK, 1), (*LIGHT, 1))
        self.assertEqual(generate.uniform_buffers(reflection(), vertex), 1)
        self.assertEqual(generate.uniform_buffers(reflection(), fragment), 2)

    def test_a_buffer_in_its_space_is_counted_even_when_unused(self):
        # SDL numbers the buffers from 0, so one that only light uses still needs look's place.
        self.assertEqual(generate.uniform_buffers(reflection(), entry("fragment", (*LOOK, 0), (*LIGHT, 1))), 2)

    def test_a_shader_with_no_resources_has_none(self):
        self.assertEqual(generate.uniform_buffers(reflection(), entry("vertex")), 0)

    def test_using_a_buffer_from_the_other_stages_space_is_refused(self):
        with self.assertRaisesRegex(generate.ShaderError, "'look' in space 3.*space 1"):
            generate.uniform_buffers(reflection(), entry("vertex", (*LOOK, 1)))

    def test_using_a_buffer_in_a_space_sdl_does_not_read_is_refused(self):
        with self.assertRaisesRegex(generate.ShaderError, "'look' in space 2"):
            generate.uniform_buffers(reflection(), entry("fragment", ("look", "constantBuffer", 2, 0, 1)))

    def test_buffers_must_be_numbered_from_0_without_gaps(self):
        with self.assertRaisesRegex(generate.ShaderError, r"at \[1\]"):
            generate.uniform_buffers(reflection(), entry("fragment", (*LIGHT, 1)))
        with self.assertRaisesRegex(generate.ShaderError, r"at \[0, 0\]"):
            generate.uniform_buffers(reflection(), entry("fragment", (*LOOK, 1), ("again", "constantBuffer", 3, 0, 1)))
        with self.assertRaisesRegex(generate.ShaderError, r"at \[0, 2\]"):
            generate.uniform_buffers(reflection(), entry("fragment", (*LOOK, 1), ("far", "constantBuffer", 3, 2, 1)))
        # A gap in the other stage's space is that stage's to report.
        self.assertEqual(generate.uniform_buffers(reflection(), entry("vertex", (*LIGHT, 0))), 0)

    def test_sdl_holds_four_buffers_for_a_stage(self):
        buffers = [(f"b{index}", "constantBuffer", 3, index, 1) for index in range(5)]
        self.assertEqual(generate.uniform_buffers(reflection(), entry("fragment", *buffers[:4])), 4)
        with self.assertRaisesRegex(generate.ShaderError, "5 uniform buffers"):
            generate.uniform_buffers(reflection(), entry("fragment", *buffers))

    def test_using_a_resource_that_is_not_a_uniform_buffer_is_refused(self):
        points = ("points", "shaderResource", 0, 0)
        with self.assertRaisesRegex(generate.ShaderError, "'points', a shaderResource"):
            generate.uniform_buffers(reflection(), entry("vertex", (*points, 1)))
        # One that only another entry point uses is that entry point's to report.
        self.assertEqual(generate.uniform_buffers(reflection(), entry("vertex", (*points, 0))), 0)

    def test_using_an_array_of_buffers_is_refused(self):
        file = reflection(LOOK)
        file["parameters"][0]["type"] = {"kind": "array"}
        with self.assertRaisesRegex(generate.ShaderError, "'look', an array"):
            generate.uniform_buffers(file, entry("fragment", (*LOOK, 1)))

    def test_a_uniform_parameter_of_the_entry_point_is_refused(self):
        tint = {"name": "tint", "binding": {"kind": "uniform", "offset": 0, "size": 16}}
        position = {"name": "position", "semanticName": "SV_POSITION"}
        with self.assertRaisesRegex(generate.ShaderError, "'tint' as a uniform parameter"):
            generate.uniform_buffers(reflection(), entry("fragment", parameters=[position, tint]))
        self.assertEqual(generate.uniform_buffers(reflection(), entry("fragment", parameters=[position])), 0)

    def test_a_stage_other_than_vertex_and_fragment_is_refused(self):
        with self.assertRaisesRegex(generate.ShaderError, "compute"):
            generate.uniform_buffers(reflection(), entry("compute"))


class Bindings(unittest.TestCase):
    def test_bindings_are_listed_in_order_for_comparing_the_two_targets(self):
        one = reflection(LOOK, CAMERA)
        moved = reflection(LOOK, ("camera", "constantBuffer", 1, 1))
        self.assertEqual(generate.bindings(one), [("look", "constantBuffer", 3, 0), ("camera", "constantBuffer", 1, 0)])
        self.assertNotEqual(generate.bindings(one), generate.bindings(moved))


class WhatIsWritten(unittest.TestCase):
    def test_each_entry_point_becomes_a_constant_with_its_bytes_and_counts(self):
        shaders = [
            {"name": "fixture_vertex", "stage": "vertex", "spirv": bytes([3, 2]), "dxil": bytes([68, 88, 66]),
             "uniform_buffers": 0},
            {"name": "fixture_fragment", "stage": "fragment", "spirv": bytes([7]), "dxil": bytes([9, 8]),
             "uniform_buffers": 1},
        ]
        header, source = generate.generate(shaders)
        self.assertIn("extern const ShaderCode FIXTURE_VERTEX;\nextern const ShaderCode FIXTURE_FRAGMENT;\n", header)
        self.assertIn("const unsigned char FIXTURE_VERTEX_SPIRV[] = {\n    3,2,\n};", source)
        self.assertIn("const unsigned char FIXTURE_VERTEX_DXIL[] = {\n    68,88,66,\n};", source)
        self.assertIn("const unsigned char FIXTURE_FRAGMENT_SPIRV[] = {\n    7,\n};", source)
        self.assertIn("const unsigned char FIXTURE_FRAGMENT_DXIL[] = {\n    9,8,\n};", source)
        self.assertIn('const ShaderCode FIXTURE_VERTEX = {"fixture_vertex", false, FIXTURE_VERTEX_SPIRV, 2, '
                      "FIXTURE_VERTEX_DXIL, 3, 0};", source)
        self.assertIn('const ShaderCode FIXTURE_FRAGMENT = {"fixture_fragment", true, FIXTURE_FRAGMENT_SPIRV, 1, '
                      "FIXTURE_FRAGMENT_DXIL, 2, 1};", source)

    def test_long_data_is_broken_into_lines(self):
        lines = generate.bytes_as_cpp(bytes(range(40))).split("\n")
        self.assertEqual(len(lines), 2)
        self.assertTrue(lines[0].endswith("31,"))
        self.assertEqual(lines[1], "    32,33,34,35,36,37,38,39,")


class Arguments(unittest.TestCase):
    def test_the_wrong_number_of_arguments_is_refused(self):
        self.assertEqual(generate.main([]), 2)

    def test_a_compiler_that_is_not_there_is_reported_and_not_a_crash(self):
        said = io.StringIO()
        with contextlib.redirect_stderr(said):
            self.assertEqual(generate.main(["no-such-slangc.exe", ".", "unused-output", "unused.slang"]), 1)
        self.assertIn("no-such-slangc.exe", said.getvalue())

    def test_a_compiler_that_fails_stops_with_what_it_said(self):
        # Python stands in for slangc: given a file that is not there, it fails and says so.
        with self.assertRaisesRegex(generate.ShaderError, "slangc failed on no-such-file.slang:(.|\n)*no-such-file"):
            generate.run_slangc(sys.executable, "no-such-file.slang", [])


if __name__ == "__main__":
    unittest.main()
