# Hum architecture

Hum is a standalone C++20 library for procedural audio synthesis and processing. The future Hum DSL will compile sound descriptions into audio graphs or processing plans. Hum has no game-engine dependency. Hosts own audio devices and other platform integration. Core synthesis and processing code should be portable across Windows, Linux, and macOS.

## Repository layout

- `include/hum/<module>/` contains self-contained public headers.
- `src/<module>/` mirrors the public module layout and contains implementation files and private headers.
- `tools/cli/` houses the standalone CLI, which uses only public Hum APIs.
- `tests/<module>/` contains module tests. Cross-module behavior belongs in `tests/integration/`. Test dependencies and registration live in `tests/CMakeLists.txt`.
- `examples/` demonstrates public APIs. `docs/` contains architecture and technical documentation.

Use `PascalCase.hpp` and `PascalCase.cpp` for class-oriented files. Add module directories and targets as their first implementations arrive. Core exposes build version metadata, generic math, time and sample conversions, and [audio buffers and processing context](audio-core.md). The optional CLI reports the version. DSP exposes [DSP mathematics](dsp-math.md) and [constant-tempo conversions](units-and-conversions.md). DSP also exposes an in-place processor interface. Graph and Compiler are planned.

## Module ownership and dependencies

The table lists permitted direct dependencies.

| Module | CMake target | Direct Hum dependencies | Responsibility |
| --- | --- | --- | --- |
| `hum::core` | `hum_core` | None | Samples, formats, owning buffers and views, processing configuration and context, time and sample units, shared types, and error conventions |
| `hum::dsp` | `hum_dsp` | Core | Oscillators, noise, filters, envelopes, modulation, mixing, effects, and other signal processing primitives |
| `hum::io` | `hum_io` | Core | Control-path audio file export |
| `hum::graph` | `hum_graph` | Core, DSP | Nodes, connections, signal and parameter routing, validation, execution planning, and graph processing |
| `hum::compiler` | `hum_compiler` | Core, Graph | Lexing, parsing, syntax trees, semantic analysis, intermediate representation, diagnostics, and translation to graph descriptions or processing plans |
| CLI | `hum_cli` | Public Hum modules | Version reporting, with compilation, offline rendering, inspection, validation, and diagnostics planned |

Declare dependencies per target. Keep the module graph acyclic and library targets independent of the CLI. DSP can be used without Graph or Compiler, and Graph can execute without Compiler. Keep private headers on private include paths and out of public header includes. Keep audio-device APIs outside synthesis modules and avoid surfacing third-party types through public signatures. Use target-scoped include paths, compile options, and dependency declarations. Specify `cxx_std_20` on Hum library targets when they are introduced.

```mermaid
flowchart LR
    CLI --> Core
    Consumer["C++ consumer"] --> Core["hum::core"]
    Consumer --> DSP["hum::dsp"]
    Consumer --> IO["hum::io"]
    IO --> Core
    DSP --> Core
```

## Public API and ownership

Public library APIs belong in `hum` and the appropriate module namespace. Each public header must compile as the first and only include in a translation unit. Use RAII and explicit ownership. For every borrowed view or handle, document which object owns the storage, how long the borrow is valid, and which actions invalidate it. Document thread-safety, mutation, and synchronization expectations for each API.

Avoid mutable global state, singletons, inheritance, and virtual dispatch unless the API requires them. Prefer deterministic processing for identical inputs, configuration, and seeds within documented numerical guarantees.

## Build version metadata

`cmake/Version.cmake` computes version metadata at configure time and checks it before each Core build. It selects the reachable stable `vMAJOR.MINOR.PATCH` tag with the fewest commits in `tag..HEAD`, breaking ties by highest version. An exact clean tag is a release. Development builds include a Git hash abbreviated to at least seven characters, with commit distance when a release tag is visible. Tracked changes mark the build dirty. Untracked files have no effect. Git worktrees and detached commits are supported. Shallow clones expose only their available history and tags.

Without repository metadata Hum uses an explicit version if supplied, or `0.0.0-unknown`. An explicit version takes precedence over Git, and callers can supply commit, distance, and dirty metadata separately. The [README](https://github.com/noon-in-jar/hum#versioning) documents the override variables, release tagging command, and C++ usage.

CMake's numeric project version reflects the configure-time snapshot. The refreshed version used by `hum::core::version()` and `version_string()` lives in a private generated header in the build tree. The refresh target runs before Core compiles and writes the header only when its contents change. Both API functions read immutable static data in constant time without allocating or calling Git. Consumers can keep returned string views for the lifetime of the program and call the API concurrently.

## Control and real-time paths

The control path handles allocation and deallocation, DSL compilation, graph construction and validation, resource preparation, configuration changes, file I/O, and error reporting. Validate configuration and prepare processing resources before entering the real-time path. Keep prepared resources alive for the lifetime of processing, and perform their reclamation on the control path.

The real-time path forbids heap allocation or deallocation, blocking synchronization, file or network I/O, exception propagation, DSL parsing or compilation, and unbounded operations. These constraints apply to all calls made from audio processing. Prepare bounded execution plans and storage on the control path, then execute the prepared plans on the real-time path. DSL diagnostics stay on the control path.

For example, at a sample rate of $f_s$ samples per second, sample index $n$ corresponds to elapsed time

$$
t_n = \frac{n}{f_s}.
$$

The DSP mathematical APIs follow this split. Validate sample rates and tuning on the control path. Processing can use the stateless, non-throwing conversions and wrapping operations with prepared values. Core also owns sample-rate validation, finite checks, range mapping, and checked sample-count rounding. DSP tempo conversions reuse those Core contracts.

## Tests

GoogleTest is available only through the `BUILD_TESTING` branch. CMake prefers a local v1.17.0 package and uses a checksum-verified archive of that release as a fallback. Production targets and public headers must remain independent of GoogleTest.

Name test files `<Component>Test.cpp` or `<Feature>Test.cpp`. Create `hum_core_tests`, `hum_dsp_tests`, `hum_graph_tests`, `hum_compiler_tests`, or `hum_integration_tests` when each has meaningful cases. Link each executable privately to the public modules it exercises and to `GTest::gtest_main`. Register the executable with `gtest_discover_tests()` for CTest.

Use `TEST` for independent cases, `TEST_F` for shared fixture state, and `TEST_P` for parameterized inputs. Test public behavior with deterministic inputs and explicit random seeds. Use `EXPECT_FLOAT_EQ`, `EXPECT_DOUBLE_EQ`, or a justified tolerance with `EXPECT_NEAR`. Test execution must be independent of timing, physical audio devices, and network access. Use GoogleMock only when justified.

Core's GoogleTest suite exercises the public version API with its header as the first include. CTest also runs isolated CMake fixtures for Git tag selection, archive overrides, worktrees, shallow history, and build-time refresh. For native builds with install rules enabled, CTest installs Hum, relocates the prefix, and builds and runs separate consumers linked to `hum::core` and `hum::dsp`, including time and tempo calls. As modules arrive, add public API usage tests and compile each public header in isolation using its target's public usage requirements. Validate dependency direction and public/private separation with compile-only or build-system checks.

## C++ reference authoring

Document public declarations in their headers using the existing Doxygen
comments. Mr.Docs extracts the declaration, owning header, overloads, and
cross-references. Describe semantics and observable behavior in the comment.
For each applicable parameter and return value, give its meaning, units,
valid range, and behavior on invalid input. Record preconditions, errors, and
numerical edge cases where callers need them.

Include formulas, time and space complexity, and threading or real-time
guarantees where the implementation supports those contracts. State version or
stability guarantees when established. Link related symbols and prefer examples
that can be compiled with the existing example or test targets.
