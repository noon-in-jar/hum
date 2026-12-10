# Hum

Hum is a standalone C++20 audio synthesis and processing library in development. Its planned DSL will describe procedural sounds. Hum is independent of game engines, including Noon Engine.

The `hum_core` target provides a public version API. See the [architecture guide](docs/architecture.md) for module boundaries, public API conventions, and real-time requirements.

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

CMake uses an installed GoogleTest package if available and otherwise fetches the pinned v1.17.0 release. For offline configuration, point `GTest_DIR` at a local package configuration or set `FETCHCONTENT_SOURCE_DIR_GOOGLETEST` to an unpacked GoogleTest source tree. CTest runs the discovered GoogleTest cases and CMake integration tests. The Git-dependent integration tests use temporary repositories and are registered when Git is available.

To configure and build without GoogleTest:

```sh
cmake -S . -B build-no-tests -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-no-tests --config Release
```

## Versioning

Tag a clean release commit with a stable SemVer tag such as `git tag -a v0.1.0 -m "Hum 0.1.0"`. A clean checkout at that tag reports `0.1.0`. Lightweight tags work too. CMake selects the reachable valid release tag with the smallest commit distance. If tags tie, it selects the highest version. Invalid tags and prerelease tags are ignored.

Four commits after `v0.1.0`, a build reports a version such as `0.1.0-dev.4+g8f3a12c`. With no visible release tag, it reports `0.0.0-dev+g8f3a12c`. Staged or unstaged changes to tracked files add `.dirty`. A dirty checkout at the tag reports `0.1.0-dev.0+g8f3a12c.dirty`. Untracked files are ignored. Shallow clones can only use the tags and history they contain. The build performs no Git fetches.

Source archives and builds without Git report `0.0.0-unknown` by default. Pass `-DHUM_VERSION_OVERRIDE=0.1.0` to supply a version and bypass Git detection. Packagers can also supply `HUM_VERSION_COMMIT_OVERRIDE` (full lowercase Git hash), `HUM_VERSION_DISTANCE_OVERRIDE` (requires a commit), and `HUM_VERSION_DIRTY_OVERRIDE=ON` (requires a commit and a version with a SemVer suffix). A plain numeric override declares a release. The short hash is derived from the supplied commit.

Link `hum_core` to use the API. Version strings and hashes are embedded at build time. Their views have static lifetime.

```cpp
#include <hum/core/Version.hpp>
#include <iostream>

int main()
{
    const auto version = hum::core::version();
    std::cout << "Hum " << version.string << '\n';
}
```
