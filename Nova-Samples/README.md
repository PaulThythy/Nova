# Nova-Samples
Standalone demos of the Nova engine. Each sample is its own executable `Nova-Samples-<Name>` linking only `Nova-Core`:

| Target | Shows |
|--------|-------|
| `Nova-Samples-GraphicLayers` | Minimal layers: empty, SDL, raw Vulkan and RHI |
| `Nova-Samples-Particles` | Compute-driven particles |
| `Nova-Samples-GPUInstancing` | GPU instancing (console subsystem) |
| `Nova-Samples-AssimpObjectLoading` | Mesh loading through Assimp |
| `Nova-Samples-BuildTypes` | Per-config log stripping |

Shared assets live in `Resources/Samples` (mounted as `Samples://`); a sample's own `Resources/` folder is exposed as `Sample://`.

Adding a sample: create a folder with its sources and a `CMakeLists.txt` containing `nova_add_sample(<Name>)` (append `CONSOLE` to keep a console window on Windows), then `add_subdirectory` it from `Nova-Samples/CMakeLists.txt`.

Samples are opt-in: configure with `-DNOVA_BUILD_SAMPLES=ON`.

## Build & run

Executables go to `Bin/<Platform>-<Arch>/<Config>/` (e.g. `Bin/Windows-x86_64/Debug/`, `Bin/Linux-x86_64/Release/`).

Prefer a **multi-config** generator so Debug and Release object files coexist in `Build/` — switching config does not recompile everything.

### Recommended (Ninja Multi-Config)

```bash
cmake --preset ninja-multi -DNOVA_BUILD_SAMPLES=ON
cmake --build --preset ninja-multi-debug --target Nova-Samples-GraphicLayers
./Bin/Windows-x86_64/Debug/Nova-Samples-GraphicLayers

cmake --build --preset ninja-multi-release --target Nova-Samples-GraphicLayers
./Bin/Windows-x86_64/Release/Nova-Samples-GraphicLayers
```

Visual Studio equivalent: `cmake --preset vs2022` then build with `--config Debug` / `--config Release`.

### Classic Ninja (separate trees per config)

If you use single-config Ninja, each build type needs its own directory — otherwise changing `CMAKE_BUILD_TYPE` rebuilds the whole tree:

```bash
cmake --preset ninja-debug -DNOVA_BUILD_SAMPLES=ON
cmake --build --preset ninja-debug --target Nova-Samples-BuildTypes
./Bin/Windows-x86_64/Debug/Nova-Samples-BuildTypes

cmake --preset ninja-release -DNOVA_BUILD_SAMPLES=ON
cmake --build --preset ninja-release --target Nova-Samples-BuildTypes
./Bin/Windows-x86_64/Release/Nova-Samples-BuildTypes
```

### BuildTypes — compare configs / log stripping

```bash
cmake --preset ninja-multi -DNOVA_BUILD_SAMPLES=ON
cmake --build --preset ninja-multi-debug --target Nova-Samples-BuildTypes
./Bin/Windows-x86_64/Debug/Nova-Samples-BuildTypes

cmake --build --preset ninja-multi-release --target Nova-Samples-BuildTypes
./Bin/Windows-x86_64/Release/Nova-Samples-BuildTypes
```

Log visibility by build type:
| Level | Debug | RelWithDebInfo | Release | MinSizeRel | Dist |
|-------|-------|----------------|---------|------------|------|
| TRACE / DEBUG | yes | no | no | no | no |
| INFO | yes | yes | no | no | no |
| WARN | yes | yes | yes | no | no |
| ERROR / FATAL | yes | yes | yes | yes | no |
