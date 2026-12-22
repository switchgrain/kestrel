# third_party

Code Kestrel did not write, copied into the repository as plain files. `cmake/dependencies.cmake` is the
one record of every dependency: its version, where it came from, its checksum, how it is built and any
change Kestrel made to it. That file also covers dependencies that are downloaded instead of vendored.

## Rules

- A library keeps its own licence file beside its code.
- Upstream's files come in one commit, exactly as published, named `build(deps): vendor <name> at
  <version>`. Any change Kestrel makes follows in a commit of its own, is marked `KESTREL:` in the code,
  and is listed in `cmake/dependencies.cmake`.
- Files here are stored byte for byte (`.gitattributes`), are never formatted or analysed, and are compiled
  without Kestrel's warning options.
- Parts Kestrel does not use, such as other platforms' backends and examples, are left out when a
  library is copied in. `cmake/dependencies.cmake` says what was taken.

## What is here

| Folder | Library | Version | Licence |
| --- | --- | --- | --- |
| `imgui/` | Dear ImGui, docking branch | v1.93.0-docking | MIT |
