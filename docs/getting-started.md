# Getting started

## Build and install Hum

Use CMake 3.24 or newer and a C++20 compiler. The commands below build the static Core and DSP libraries and the optional CLI, then install them to a local prefix.

```sh
cmake -S . -B build/quickstart -DBUILD_TESTING=OFF -DHUM_BUILD_TOOLS=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build/quickstart --config Release
cmake --install build/quickstart --config Release --prefix "$PWD/build/quickstart/install"
```

Run `build/quickstart/install/bin/hum --version` from the checkout. On Windows, the executable is `hum.exe`. See the [README](https://github.com/noon-in-jar/hum#configure-build-and-test) for native presets and test setup.

## Link Hum from a CMake project

Add this to a consumer's `CMakeLists.txt` and configure with `-DCMAKE_PREFIX_PATH=/absolute/path/to/build/quickstart/install`.

```cmake
cmake_minimum_required(VERSION 3.24)
project(HumConsumer LANGUAGES CXX)

find_package(Hum CONFIG REQUIRED)
add_executable(hum_consumer Version.cpp)
target_link_libraries(hum_consumer PRIVATE hum::core)
```

Save the following as `Version.cpp`. The documentation build compiles this same source and CTest checks that it reports a version successfully.

```cpp
--8<-- "examples/Version.cpp"
```

[`hum::core`](reference/hum/core.html) exposes the full version as a string and supplies structured fields for the numeric components and available Git metadata. Both functions can be called concurrently. Returned string views borrow immutable storage that lasts for the life of the program and require no cleanup. The functions perform constant-time reads without allocation, locking, or I/O. Run the example's console output on the control path because stream I/O can block.

For DSP math, link `hum::dsp` and use the headers and examples in [DSP mathematics](dsp-math.md).

## Run the example in this repository

Use the [documentation build setup](https://github.com/noon-in-jar/hum#build-and-preview-the-documentation), then run:

```sh
cmake --build build/docs --target hum_version_example
ctest --test-dir build/docs -R '^docs[.]version_example$' --output-on-failure
```
