# Hum

<img src="branding/logos/hum-horizontal-backed.svg" alt="Hum waveform and wordmark" width="270">

Hum is a standalone C++20 audio synthesis and processing library in development. Its [planned DSL](docs/dsl-grammar.md) will describe procedural sounds. Hum is independent of game engines, including Noon Engine.

The `hum::core` target provides a public version API and [time, sample, and generic math utilities](docs/units-and-conversions.md). The `hum::dsp` target provides tempo conversion and [DSP mathematics and unit conversions](docs/dsp-math.md). See the [architecture guide](docs/architecture.md) for module boundaries, public API conventions, and real-time requirements.

[Developer documentation and C++ API reference](https://noon-in-jar.github.io/hum/api/)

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

GitHub Actions is configured to build and test native x86_64 and arm64 targets on all three platforms in Debug and Release. The suite includes a CLI smoke test that checks that `hum --version` exits successfully and prints one version line. The CLI currently accepts only `--version` and exits with status 1 after printing usage to standard error for other arguments.

| Option | Default | Effect |
| --- | --- | --- |
| `BUILD_TESTING` | On for standalone builds, off by default as a subproject | Builds and registers tests with CTest. |
| `HUM_BUILD_TOOLS` | On with project presets, off otherwise | Builds the `hum_cli` target, which produces `hum` and supports `hum --version`. |
| `HUM_BUILD_EXAMPLES` | Off | Builds the standalone synthesis playground. |
| `HUM_BUILD_DOCS` | Off | Enables documentation generation and builds the version example. |
| `HUM_INSTALL` | On for standalone builds, off by default as a subproject | Generates install rules for the library, public headers, CMake package, and enabled tools. |
| `HUM_ENABLE_SANITIZERS` | Off | Instruments Hum targets with AddressSanitizer and UndefinedBehaviorSanitizer on Linux and macOS with GCC or Clang. |

You can also configure, build, and test without presets.

```sh
cmake -S . -B build -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Debug
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

CMake uses an installed GoogleTest 1.17.0 package if available and otherwise fetches its checksum-pinned archive. For offline configuration, point `GTest_DIR` at a local 1.17.0 package configuration or set `FETCHCONTENT_SOURCE_DIR_GOOGLETEST` to an unpacked 1.17.0 source tree. CTest runs the discovered GoogleTest cases and CMake integration tests. The Git-dependent integration tests use temporary repositories and are registered when Git is available.

The Linux x86_64 sanitizer job uses Clang. To run it locally with the same compiler, start with a fresh preset build directory.

```sh
CXX=clang++ cmake --preset linux-sanitizers-x86_64
cmake --build --preset linux-sanitizers-x86_64
ctest --preset linux-sanitizers-x86_64
```

On macOS, enable `HUM_ENABLE_SANITIZERS` in a separate build directory with a compiler that provides both runtimes. Sanitizer findings are fatal. Sanitizer coverage is limited to code exercised by the tests, and Windows is outside the sanitizer configuration. Consumers of an instrumented static library need a compatible compiler and sanitizer runtimes. Use a standard build for distribution.

To configure and build without GoogleTest:

```sh
cmake -S . -B build-no-tests -DBUILD_TESTING=OFF -DCMAKE_BUILD_TYPE=Release
cmake --build build-no-tests --config Release
```

## Launch the CLI in VS Code

With the CMake Tools extension, select a configure preset for your host and run **CMake: Configure**. In the CMake Tools sidebar, select `hum_cli` as the launch target, then run or debug it. Pass `--version` as a launch argument to print the version.

## Install and consume

```sh
cmake --install build-no-tests --config Release --prefix /path/to/hum
```

In the consumer project, point `CMAKE_PREFIX_PATH` at that prefix and link the exported target.

```cmake
find_package(Hum CONFIG REQUIRED)
target_link_libraries(my_app PRIVATE hum::dsp)
```

The export supplies the include path and C++20 requirement. Hum ships static Core, DSP, and I/O libraries with no third-party runtime dependencies. Link `hum::core` directly for Core-only usage. Use a package built for your target architecture and a compatible compiler ABI and runtime. Install to relative `GNUInstallDirs` destinations to keep the prefix relocatable. When using `add_subdirectory()`, the same `hum::core`, `hum::dsp`, and `hum::io` targets are available, and existing source builds can still link `hum_core`.

The CMake package accepts exact numeric version requests based on the configure-time snapshot. Configure again after a release tag changes before packaging. The runtime API reports the full build-time version, including any development suffix.

## Versioning

Tag a clean release commit with a stable SemVer tag such as `git tag -a v0.1.0 -m "Hum 0.1.0"`. A clean checkout at that tag reports `0.1.0`. Lightweight tags work too. CMake selects the reachable valid release tag with the smallest commit distance. If tags tie, it selects the highest version. Invalid tags and prerelease tags are ignored.

Four commits after `v0.1.0`, a build reports a version such as `0.1.0-dev.4+g8f3a12c`. With no visible release tag, it reports `0.0.0-dev+g8f3a12c`. Staged or unstaged changes to tracked files add `.dirty`. A dirty checkout at the tag reports `0.1.0-dev.0+g8f3a12c.dirty`. Untracked files are ignored. Shallow clones can only use the tags and history they contain. The build performs no Git fetches.

Source archives and builds without Git report `0.0.0-unknown` by default. Pass `-DHUM_VERSION_OVERRIDE=0.1.0` to supply a version and bypass Git detection. Packagers can also supply `HUM_VERSION_COMMIT_OVERRIDE` (full lowercase Git hash), `HUM_VERSION_DISTANCE_OVERRIDE` (requires a commit), and `HUM_VERSION_DIRTY_OVERRIDE=ON` (requires a commit and a version with a SemVer suffix). A plain numeric override declares a release. The short hash is derived from the supplied commit.

Version strings and hashes are embedded at build time. Their views have static lifetime.

```cpp
#include <hum/core/Version.hpp>
#include <iostream>

int main()
{
    const auto version = hum::core::version();
    std::cout << "Hum " << version.string << '\n';
}
```

## Synthesis playground

Build the optional programs to render a 440 Hz sine or compare five oscillator shapes as PCM WAV files. [Build and run the synthesis examples](examples/synthesis/README.md)

## Build and preview the documentation

The documentation build uses Python 3.9 or newer, [Mr.Docs release 2026.9.4](https://github.com/cppalliance/mrdocs/releases/tag/2026.9.4) or newer, and the Python tools pinned in `docs/requirements.txt`. Extract the Mr.Docs distribution for your platform and add its `bin` directory to `PATH`. Keep the bundled headers and templates alongside the executable. If needed, pass `-DHUM_MRDOCS_EXECUTABLE=/path/to/bin/mrdocs` to CMake.

Run these commands from the repository root on Linux or macOS with Clang available on `PATH` for header extraction.

```sh
python3 -m venv build/docs-venv
. build/docs-venv/bin/activate
python -m pip install -r docs/requirements.txt
cmake -S . -B build/docs -DHUM_BUILD_DOCS=ON -DBUILD_TESTING=ON -DPython3_EXECUTABLE="$VIRTUAL_ENV/bin/python"
cmake --build build/docs --target hum_docs
ctest --test-dir build/docs -R '^docs[.]version_example$' --output-on-failure
python -m http.server 8000 --directory build/docs/docs/pages
```

Open `http://localhost:8000/api/` for the preview. For a multi-config generator, pass `--config Release` to the build and `-C Release` to CTest. On Windows, activate the virtual environment with `build/docs-venv/Scripts/Activate.ps1` in PowerShell and pass its `python.exe` to CMake. Set `BUILD_TESTING=OFF` for a docs-only build without GoogleTest.

`hum_api_docs` generates the public C++ reference alone in `build/docs/docs/reference/`. `hum_docs` also compiles the example, builds MkDocs in strict mode, and checks links and anchors in the rendered site. Mr.Docs extracts declarations from `include/hum/`. A MkDocs build hook renders those generated pages in the shared documentation theme, builds the reference navigation, and adds generated symbols to the guide search index. MathJax and Mermaid load pinned browser scripts from jsDelivr.

The GitHub Actions workflow validates pull requests and publishes from the default branch. Set **Settings → Pages → Build and deployment → Source** to **GitHub Actions** and allow the default branch to deploy to the `github-pages` environment. GitHub Pages supplies the `/hum/` project prefix, and the workflow uploads the site inside `api/`.
