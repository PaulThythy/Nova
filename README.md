# Nova

C++ game engine (Vulkan / SDL3).

## Repository layout

| Module | Kind | Role |
|--------|------|------|
| **Nova-Core** | library (submodule) | The engine: platform, RHI/Vulkan, render graph, assets, scene, `SceneRenderer`. No editor code. |
| **Nova-EditorLib** | static library | Editor: `EditorLayer`, `EditorContext`, panels, selection, gizmos, editor camera, editor render passes (grid, outline). |
| **Nova-Editor** | executable | Thin `main.cpp` + `Resources/Editor` (mounted as `Editor://`). |
| **Nova-Runtime** | executable | Thin `main.cpp` + `GameLayer`: renders a scene without any editor code. |
| **Nova-Samples** | executables (opt-in) | Standalone demos (`Nova-Samples-<Name>`), see [Nova-Samples/README.md](Nova-Samples/README.md). |
| **Nova-Tests** | executable (opt-in) | Engine/EditorLib integration tests (doctest), run with `ctest`. |
| **Nova-Core-Tests** | executable (opt-in) | Nova-Core unit tests under `Nova-Core/tests/` (`-DNOVA_CORE_BUILD_TESTS=ON`). |

Dependencies only point downwards: `Nova-Editor → Nova-EditorLib → Nova-Core`, `Nova-Runtime → Nova-Core`, `Nova-Samples → Nova-Core`.

Resources are addressed through virtual mounts (`Engine://`, `Editor://`, `Samples://`, `Sample://`) registered by each executable via `Nova::Core::FileSystem`.

## Prerequisites

| Tool | Requirement |
|------|-------------|
| **CMake** | ≥ 3.22 (presets version 6; currently developed with **3.28**) |
| **C++** | **C++23** |
| **Compiler** | **GCC ≥ 13**, **Clang ≥ 16**, or **MSVC** via **Visual Studio 2022** |
| **Ninja** *or* **Visual Studio 2022** | Ninja is recommended (Multi-Config). Without Ninja, use the **vs2022** preset (Windows) |
| **Vulkan SDK** | Required — set `VULKAN_SDK` (currently developed with **1.3.296**) |
| **Git** | Submodules for `Nova-Core` and its vendors |

On Linux, after installing the [LunarG Vulkan SDK](https://vulkan.lunarg.com/), source the setup script (or export `VULKAN_SDK`) so CMake can find the headers and loader.

### Clone

```bash
git clone --recurse-submodules <repo-url> Nova
cd Nova
# If you already cloned without submodules:
git submodule update --init --recursive
```

## Build configurations

| Config | Purpose |
|--------|---------|
| **Debug** | Full debug symbols, asserts, all log levels |
| **RelWithDebInfo** | Optimized with debug info; TRACE/DEBUG logs stripped |
| **Release** | Optimized; TRACE/DEBUG/INFO logs stripped |
| **MinSizeRel** | Size-oriented opts; only ERROR/FATAL logs |
| **Dist** | Shipping build (Release-level opts); all logs stripped; no Tracy; WinMain subsystem on Windows |

Log visibility by build type:

| Level | Debug | RelWithDebInfo | Release | MinSizeRel | Dist |
|-------|-------|----------------|---------|------------|------|
| TRACE / DEBUG | yes | no | no | no | no |
| INFO | yes | yes | no | no | no |
| WARN | yes | yes | yes | no | no |
| ERROR / FATAL | yes | yes | yes | yes | no |

## Build & run

Executables go to `Bin/<Platform>-<Arch>/<Config>/` (e.g. `Bin/Windows-x86_64/Debug/`, `Bin/Linux-x86_64/Dist/`).

Prefer a **multi-config** generator so configs share one `Build/` tree — switching config does not recompile everything.

### Recommended (Ninja Multi-Config)

```bash
cmake --preset ninja-multi
cmake --build --preset ninja-multi-debug --target Nova-Editor
./Bin/Windows-x86_64/Debug/Nova-Editor

cmake --build --preset ninja-multi-release --target Nova-Editor
./Bin/Windows-x86_64/Release/Nova-Editor

cmake --build --preset ninja-multi-relwithdebinfo --target Nova-Editor
./Bin/Windows-x86_64/RelWithDebInfo/Nova-Editor

cmake --build --preset ninja-multi-minsizerel --target Nova-Editor
./Bin/Windows-x86_64/MinSizeRel/Nova-Editor

cmake --build --preset ninja-multi-dist --target Nova-Editor
./Bin/Windows-x86_64/Dist/Nova-Editor
```

### Visual Studio 2022

Use this if Ninja is not available (Windows):

```bash
cmake --preset vs2022
cmake --build --preset vs2022-debug --target Nova-Editor
Bin\Windows-x86_64\Debug\Nova-Editor.exe

cmake --build --preset vs2022-release --target Nova-Editor
Bin\Windows-x86_64\Release\Nova-Editor.exe

cmake --build --preset vs2022-relwithdebinfo --target Nova-Editor
Bin\Windows-x86_64\RelWithDebInfo\Nova-Editor.exe

cmake --build --preset vs2022-minsizerel --target Nova-Editor
Bin\Windows-x86_64\MinSizeRel\Nova-Editor.exe

cmake --build --preset vs2022-dist --target Nova-Editor
Bin\Windows-x86_64\Dist\Nova-Editor.exe
```

You can also open the generated solution under `Build/` in the Visual Studio IDE and select the configuration there.

### Classic Ninja (separate trees per config)

If you use single-config Ninja, each build type needs its own directory — otherwise changing `CMAKE_BUILD_TYPE` rebuilds the whole tree:

```bash
cmake --preset ninja-debug
cmake --build --preset ninja-debug --target Nova-Editor
./Bin/Windows-x86_64/Debug/Nova-Editor

cmake --preset ninja-release
cmake --build --preset ninja-release --target Nova-Editor
./Bin/Windows-x86_64/Release/Nova-Editor

cmake --preset ninja-relwithdebinfo
cmake --build --preset ninja-relwithdebinfo --target Nova-Editor
./Bin/Windows-x86_64/RelWithDebInfo/Nova-Editor

cmake --preset ninja-minsizerel
cmake --build --preset ninja-minsizerel --target Nova-Editor
./Bin/Windows-x86_64/MinSizeRel/Nova-Editor

cmake --preset ninja-dist
cmake --build --preset ninja-dist --target Nova-Editor
./Bin/Windows-x86_64/Dist/Nova-Editor
```

The runtime builds the same way with `--target Nova-Runtime`.

### Samples

```bash
cmake --preset ninja-multi -DNOVA_BUILD_SAMPLES=ON
cmake --build --preset ninja-multi-debug --target Nova-Samples-GraphicLayers
./Bin/Windows-x86_64/Debug/Nova-Samples-GraphicLayers
```

See [Nova-Samples/README.md](Nova-Samples/README.md) for more targets and details.

### Unit tests

doctest lives in `Nova-Core/vendors/doctest` (submodule). Core unit tests and engine tests are separate opt-in targets:

```bash
# Core unit tests (Math, FileSystem, Scene, RenderGraph, …)
cmake --preset ninja-multi -DNOVA_CORE_BUILD_TESTS=ON
cmake --build --preset ninja-multi-debug --target Nova-Core-Tests

# Engine / EditorLib integration tests
cmake --preset ninja-multi -DNOVA_BUILD_TESTS=ON
cmake --build --preset ninja-multi-debug --target Nova-Tests

ctest --preset ninja-multi-debug
```

Both flags can be enabled together. `./Bin/Windows-x86_64/Debug/Nova-Core-Tests` and `./Bin/Windows-x86_64/Debug/Nova-Tests` also run the suites directly and accept doctest options (e.g. `-ts=Scene`).

### Tracy profiler

Optional frame profiling (all configs except Dist). See [Nova-Core/README.md](Nova-Core/README.md).