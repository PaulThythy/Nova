# Nova

C++ game engine (Vulkan / SDL3).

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

Executables go to `Bin/<Config>/` (e.g. `Bin/Debug/`, `Bin/Release/`, `Bin/Dist/`).

Prefer a **multi-config** generator so configs share one `Build/` tree — switching config does not recompile everything.

### Recommended (Ninja Multi-Config)

```bash
cmake --preset ninja-multi
cmake --build --preset ninja-multi-debug --target Nova-App
./Bin/Debug/Nova-App

cmake --build --preset ninja-multi-release --target Nova-App
./Bin/Release/Nova-App

cmake --build --preset ninja-multi-relwithdebinfo --target Nova-App
./Bin/RelWithDebInfo/Nova-App

cmake --build --preset ninja-multi-minsizerel --target Nova-App
./Bin/MinSizeRel/Nova-App

cmake --build --preset ninja-multi-dist --target Nova-App
./Bin/Dist/Nova-App
```

### Visual Studio 2022

Use this if Ninja is not available (Windows):

```bash
cmake --preset vs2022
cmake --build --preset vs2022-debug --target Nova-App
Bin\Debug\Nova-App.exe

cmake --build --preset vs2022-release --target Nova-App
Bin\Release\Nova-App.exe

cmake --build --preset vs2022-relwithdebinfo --target Nova-App
Bin\RelWithDebInfo\Nova-App.exe

cmake --build --preset vs2022-minsizerel --target Nova-App
Bin\MinSizeRel\Nova-App.exe

cmake --build --preset vs2022-dist --target Nova-App
Bin\Dist\Nova-App.exe
```

You can also open the generated solution under `Build/` in the Visual Studio IDE and select the configuration there.

### Classic Ninja (separate trees per config)

If you use single-config Ninja, each build type needs its own directory — otherwise changing `CMAKE_BUILD_TYPE` rebuilds the whole tree:

```bash
cmake --preset ninja-debug
cmake --build --preset ninja-debug --target Nova-App
./Bin/Debug/Nova-App

cmake --preset ninja-release
cmake --build --preset ninja-release --target Nova-App
./Bin/Release/Nova-App

cmake --preset ninja-relwithdebinfo
cmake --build --preset ninja-relwithdebinfo --target Nova-App
./Bin/RelWithDebInfo/Nova-App

cmake --preset ninja-minsizerel
cmake --build --preset ninja-minsizerel --target Nova-App
./Bin/MinSizeRel/Nova-App

cmake --preset ninja-dist
cmake --build --preset ninja-dist --target Nova-App
./Bin/Dist/Nova-App
```

### Tests

```bash
cmake --preset ninja-multi -DNOVA_BUILD_TESTS=ON
cmake --build --preset ninja-multi-debug --target Nova-Tests-GraphicLayers
./Bin/Debug/Nova-Tests-GraphicLayers
```

See [Nova-Tests/README.md](Nova-Tests/README.md) for more targets and details.

### Tracy profiler

Optional frame profiling (all configs except Dist). See [Nova-Core/README.md](Nova-Core/README.md).