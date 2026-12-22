# raylib source provenance

- Upstream: https://github.com/raysan5/raylib
- Tag: `6.2`, commit `02566453880e06bec97f5b8160fa6fe1e98397ca`.
- License: zlib, preserved verbatim in `LICENSE`. The libraries raylib bundles in `src/external` (GLFW, miniaudio,
  stb, cgltf and others) keep their own notices in their files.
- Checked in: the tag's complete `src/` tree, and the build files raylib's CMake reads: `CMakeLists.txt`,
  `CMakeOptions.txt`, `cmake/`, `raylib.pc.in`, and `README.md` and `LICENSE`, which its packaging setup names. 181
  files, 15 MB, each the tag's own Git object with its mode.
- Left out: `examples/`, `projects/`, `tools/`, `logo/`, `build.zig`, `build.zig.zon`, `.github/` and the other
  documents (84 MB).
- This is a source dependency, with no Git submodule, download or published raylib binary. The engine's build
  (`../../CMakeLists.txt`, through `../../cmake/raylib.cmake`) adds it as a subdirectory, on the platform each build
  folder names (DD-ENG-46).

## Checks

`UPSTREAM.sha256` records every file here as the tag has it: its SHA-256 and path, one line each, sorted by path.
Configuring the engine checks every file against it, and the `src/` folder against the digest pinned in
`../../cmake/raylib.cmake`, the digest of the tag's own `src/` when it was pinned. An edited, missing or added file
stops the configure step before any of raylib's CMake runs; `.DS_Store` files, which Finder writes, are passed over.
By hand, from this folder:

```sh
shasum -a 256 -c UPSTREAM.sha256     # macOS; sha256sum -c UPSTREAM.sha256 on Linux
```

`../../.gitattributes` keeps Git from converting the line endings here (two files use CRLF, and the record covers
every byte) or checking their whitespace.

## WhaleKart changes to this source distribution

None. A change would be listed here with its reason, and recorded in `UPSTREAM.sha256` and the pin together.

## Updating

1. Clone the new tag alone, for example `git clone --depth 1 --branch <tag> https://github.com/raysan5/raylib.git
   /tmp/raylib-<tag>`.
2. From `Apps/Stadium/Engine`, vendor it:

   ```sh
   cmake -DRAYLIB_SOURCE_DIR=/tmp/raylib-<tag> -DVENDOR=ON -P cmake/raylib.cmake
   ```

   This folder's files become the clone's (the same set, `stadium_raylib_kept` in `cmake/raylib.cmake`), with their
   record in `UPSTREAM.sha256`, and the command prints the new `src/` digest. If the new raylib's build reads a file
   outside that set, add it there and vendor again.
3. In `cmake/raylib.cmake`, pin the tag, its commit and that digest. Update this file.
4. Read raylib's changes, then build and test every configuration, the golden frames included.

Do not replace this tree with an unrecorded download during the build.
