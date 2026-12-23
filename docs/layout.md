# Layout

Where things are in Muse Framework.

- `framework/` - one directory per module; the list with a line on each is the
  [module table in README.md](../README.md#modules). Many modules have a
  `README.md`; read it before changing the module. The table takes the first
  sentence of that file, so keep it a one-line summary of the module.
  - Most modules put interfaces in `i*.h` headers in the module root,
    implementations in `internal/`, and unit tests in `tests/` (with `mocks/`).
  - `framework/global/modularity/` - the IoC/module system the other modules use.
  - `framework/stubs/` - stub implementations used when a real module is disabled.
  - `framework/testing/` - unit test infrastructure (Google Test).
  - `framework/cmake/` - CMake helpers; module options are declared in
    `framework/cmake/MuseDeclareOptions.cmake`.
- `buildscripts/` - CMake modules, CI scripts (`buildscripts/ci/`), packaging.
  `buildscripts/muse_deps.ref` pins the `musescore/muse_deps` revision
  (prebuilt third-party dependencies and tools).
- `tools/codestyle/` - code formatting scripts (uncrustify).
- `tools/docs/` - generated parts of the docs (the module table).
- `docs/` - short docs for people and agents, indexed in [AGENTS.md](../AGENTS.md).

Cross-platform helper scripts (`tools/codestyle/`, several in `buildscripts/ci/`)
are `cmake -P` scripts; platform-specific CI steps are shell scripts.
