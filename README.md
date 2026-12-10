# Hum

Hum is a standalone C++20 audio synthesis and processing library in development. Its planned DSL will describe procedural sounds. Hum is independent of game engines, including Noon Engine.

See the [architecture guide](docs/architecture.md) for module boundaries, public API conventions, and real-time requirements. This milestone provides the build and testing foundation. The checkout has no library sources or test cases yet.

## Configure, build, and test

Use CMake 3.24 or newer and a C++20 compiler.

Presets use the format `<windows|macos|linux>-<debug|release>-<arm64|x86_64>`.
Use `cmake --list-presets` to see the configure presets for your host.

```sh
cmake --preset linux-debug-x86_64
cmake --build --preset linux-debug-x86_64
ctest --preset linux-debug-x86_64
```

Windows presets use Visual Studio 2022 with the C++ tools for the selected target. macOS and Linux presets use Ninja. Linux presets use a native compiler by default. To cross-compile on Linux, pass `-DCMAKE_TOOLCHAIN_FILE=/path/to/toolchain.cmake` and have the toolchain set `CMAKE_SYSTEM_PROCESSOR` to the target architecture. Run test presets on a host that can execute the target binaries.

Add `-DBUILD_TESTING=OFF` when configuring a preset to disable tests.

You can also configure, build, and test without presets.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

CMake uses an installed GoogleTest package if available and otherwise fetches the pinned v1.17.0 release. For offline configuration, point `GTest_DIR` at a local package configuration or set `FETCHCONTENT_SOURCE_DIR_GOOGLETEST` to an unpacked GoogleTest source tree. CTest currently discovers zero cases because there is no production code to exercise.

To configure and build without GoogleTest:

```sh
cmake -S . -B build-no-tests -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-no-tests --config Release
```
