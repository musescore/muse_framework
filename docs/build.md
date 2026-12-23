# Build and test

Muse Framework builds on its own (top-level `CMakeLists.txt`, C++20, Qt 6).
Compiler minimums are checked in `CMakeLists.txt`, which points to the MuseScore
[developer environment](https://github.com/musescore/MuseScore/wiki/Set-up-developer-environment)
page for setup.

Unit tests (what CI runs, see `.github/workflows/check_unit_tests.yml`), on
Linux/macOS with `QT_DIR` pointing at the Qt install:

```sh
bash ./ninja_build_utests.sh          # configures and builds build/debug with MUSE_ENABLE_UNIT_TESTS=ON
cd build/debug && QT_QPA_PLATFORM=minimal:enable_fonts ctest -V
```

Per-module tests can be toggled with `MUSE_MODULE_<NAME>_TESTS`.
