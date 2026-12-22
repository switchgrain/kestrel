"""Compiles a Slang shader for Vulkan and Direct3D 12 and writes it as C++ data.

    python tools/shaders/generate.py <slangc> <folder with dxcompiler.dll> <folder to write into> <file.slang>

It writes shader_data.hpp and shader_data.cpp. Each entry point of the file, a function marked
[shader("vertex")] or [shader("fragment")], becomes a ShaderCode: its SPIR-V, its DXIL, and the
counts SDL asks for when it makes a shader of it. The build runs this script; its output is not
committed.

SDL's GPU layer fixes where a shader's resources are. A vertex shader's uniform buffers are in
space 1 and a fragment shader's in space 3, numbered from b0 without gaps. This script counts
them from what Slang reports and stops the build on an entry point that uses anything else: a
buffer in another space, an array of buffers, a uniform parameter, a texture, a sampler or a
storage buffer. It will need to learn to count those when a shader needs them.

Only the Python standard library is used.
"""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

# The flags of every compile. The shift of 0 makes Slang use a uniform buffer's register number and
# space as the Vulkan binding and descriptor set, so that one declaration places it for both targets.
COMMON_FLAGS = [
    "-fvk-b-shift", "0", "all",
    "-fvk-use-dx-layout",
    "-fvk-use-entrypoint-name",
    "-warnings-as-errors", "all",
]

# The space SDL reads each stage's uniform buffers from, and the most it holds for a stage. SDL
# checks that number in a debug build only.
UNIFORM_SPACE = {"vertex": 1, "fragment": 3}
MOST_UNIFORM_BUFFERS = 4

BYTES_PER_LINE = 32


class ShaderError(Exception):
    """A shader this script cannot compile or cannot describe to SDL."""


def bindings(reflection):
    """Each resource Slang reports: its name, kind, space and index, in the file's order."""
    found = []
    for parameter in reflection.get("parameters", []):
        binding = parameter.get("binding", {})
        found.append((parameter.get("name"), binding.get("kind"), binding.get("space", 0), binding.get("index")))
    return found


def uniform_buffers(reflection, entry):
    """How many uniform buffers the entry point `entry` has, checked against where SDL expects them.

    Slang lists, for each entry point, every resource declared in the file and whether that entry
    point uses it. One that it uses must be a uniform buffer in its own stage's space. The count
    is of every buffer in that space, used or not, because SDL numbers them from 0.
    """
    name, stage = entry["name"], entry["stage"]
    if stage not in UNIFORM_SPACE:
        raise ShaderError(f"{name} is a {stage} shader; this script knows vertex and fragment shaders")
    for parameter in entry.get("parameters", []):
        if parameter.get("binding", {}).get("kind") == "uniform":
            raise ShaderError(f"{name} takes '{parameter['name']}' as a uniform parameter; "
                              "put it in a ConstantBuffer, which this script can count")
    arrays = [parameter["name"] for parameter in reflection.get("parameters", [])
              if parameter.get("type", {}).get("kind") == "array"]

    own_space = UNIFORM_SPACE[stage]
    indices = []
    for resource in entry.get("bindings", []):
        binding = resource["binding"]
        kind, space = binding.get("kind"), binding.get("space", 0)
        if binding.get("used"):
            if kind != "constantBuffer":
                raise ShaderError(f"{name} uses '{resource['name']}', a {kind}; "
                                  "this script counts uniform buffers only")
            if resource["name"] in arrays:
                raise ShaderError(f"{name} uses '{resource['name']}', an array of buffers; "
                                  "this script counts single uniform buffers only")
            if space != own_space:
                raise ShaderError(f"{name} uses '{resource['name']}' in space {space}; "
                                  f"SDL reads a {stage} shader's uniform buffers from space {own_space}")
        if kind == "constantBuffer" and space == own_space:
            indices.append(binding.get("index"))
    if sorted(indices) != list(range(len(indices))):
        raise ShaderError(f"the uniform buffers in space {own_space}, which {name} reads, are at "
                          f"{sorted(indices)}; SDL needs them numbered from 0 without gaps")
    if len(indices) > MOST_UNIFORM_BUFFERS:
        raise ShaderError(f"{len(indices)} uniform buffers are in space {own_space}, which {name} reads; "
                          f"SDL holds {MOST_UNIFORM_BUFFERS} for a stage")
    return len(indices)


def run_slangc(slangc, source, flags):
    """Runs the compiler on `source` and stops with what it printed if it fails."""
    try:
        result = subprocess.run([str(slangc), str(source), *COMMON_FLAGS, *flags], capture_output=True, text=True)
    except OSError as error:
        raise ShaderError(f"{slangc} could not be run: {error}") from error
    if result.returncode != 0:
        raise ShaderError(f"slangc failed on {source}:\n{result.stdout}{result.stderr}")


def compile_shader(slangc, dxc_folder, source):
    """Every entry point of `source`: its name, stage, SPIR-V, DXIL and number of uniform buffers."""
    shaders = []
    with tempfile.TemporaryDirectory() as folder:
        folder = Path(folder)

        # A compile of the whole file tells which entry points it has. slangc fails on a file
        # that has none.
        run_slangc(slangc, source, ["-target", "spirv", "-o", folder / "all.spv", "-reflection-json", folder / "all.json"])
        entries = json.loads((folder / "all.json").read_text(encoding="utf-8"))["entryPoints"]

        for entry in entries:
            name, stage = entry["name"], entry["stage"]
            which = ["-entry", name, "-stage", stage]
            run_slangc(slangc, source, [*which, "-target", "spirv", "-o", folder / "one.spv",
                                        "-reflection-json", folder / "spirv.json"])
            run_slangc(slangc, source, [*which, "-target", "dxil", "-profile", "sm_6_0", "-dxc-path", dxc_folder,
                                        "-o", folder / "one.dxil", "-reflection-json", folder / "dxil.json"])
            spirv = json.loads((folder / "spirv.json").read_text(encoding="utf-8"))
            dxil = json.loads((folder / "dxil.json").read_text(encoding="utf-8"))
            if bindings(spirv) != bindings(dxil):
                raise ShaderError(f"{name}: Slang placed its resources differently for Vulkan and Direct3D 12:\n"
                                  f"  {bindings(spirv)}\n  {bindings(dxil)}")
            # Both targets are checked: a shader can be written to use different resources on each.
            count = uniform_buffers(spirv, spirv["entryPoints"][0])
            if uniform_buffers(dxil, dxil["entryPoints"][0]) != count:
                raise ShaderError(f"{name} has a different number of uniform buffers for Vulkan and Direct3D 12")
            shaders.append({
                "name": name,
                "stage": stage,
                "spirv": (folder / "one.spv").read_bytes(),
                "dxil": (folder / "one.dxil").read_bytes(),
                "uniform_buffers": count,
            })
    return shaders


def bytes_as_cpp(data):
    """`data` as the lines inside a C++ array's braces."""
    lines = []
    for start in range(0, len(data), BYTES_PER_LINE):
        lines.append("    " + ",".join(str(byte) for byte in data[start : start + BYTES_PER_LINE]) + ",")
    return "\n".join(lines)


HEADER = """\
#pragma once

// Generated by tools/shaders/generate.py when building. Do not edit.

namespace kestrel::app {

// A compiled shader built into the program: one entry point of a .slang file, as SPIR-V for
// Vulkan and as DXIL for Direct3D 12, with what SDL asks for when it makes a shader of it. The
// bytes live as long as the program.
struct ShaderCode {
    const char* entry; // the name of the function
    bool is_fragment;  // a fragment shader; otherwise a vertex shader
    const unsigned char* spirv;
    int spirv_size;
    const unsigned char* dxil;
    int dxil_size;
    int uniform_buffers;
};

"""


def generate(shaders):
    """The text of shader_data.hpp and shader_data.cpp."""
    header = [HEADER]
    source = ['// Generated by tools/shaders/generate.py when building. Do not edit.\n\n#include "shader_data.hpp"\n\n'
              "namespace kestrel::app {\n\nnamespace {\n"]
    constants = []
    for shader in shaders:
        constant = shader["name"].upper()
        header.append(f"extern const ShaderCode {constant};\n")
        source.append(f"\nconst unsigned char {constant}_SPIRV[] = {{\n{bytes_as_cpp(shader['spirv'])}\n}};\n")
        source.append(f"\nconst unsigned char {constant}_DXIL[] = {{\n{bytes_as_cpp(shader['dxil'])}\n}};\n")
        is_fragment = "true" if shader["stage"] == "fragment" else "false"
        constants.append(f'const ShaderCode {constant} = {{"{shader["name"]}", {is_fragment}, '
                         f"{constant}_SPIRV, {len(shader['spirv'])}, {constant}_DXIL, {len(shader['dxil'])}, "
                         f"{shader['uniform_buffers']}}};\n")
    header.append("\n} // namespace kestrel::app\n")
    source.append("\n} // namespace\n\n" + "".join(constants) + "\n} // namespace kestrel::app\n")
    return "".join(header), "".join(source)


def main(arguments):
    if len(arguments) != 4:
        print(__doc__, file=sys.stderr)
        return 2
    slangc, dxc_folder, output, shader = (Path(argument) for argument in arguments)
    try:
        header, source = generate(compile_shader(slangc, dxc_folder, shader))
    except (ShaderError, OSError) as error:
        print(f"generate.py: {error}", file=sys.stderr)
        return 1
    output.mkdir(parents=True, exist_ok=True)
    (output / "shader_data.hpp").write_text(header, encoding="utf-8", newline="\n")
    (output / "shader_data.cpp").write_text(source, encoding="utf-8", newline="\n")
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv[1:]))
