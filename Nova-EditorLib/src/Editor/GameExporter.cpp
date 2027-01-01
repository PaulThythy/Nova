#include "Editor/GameExporter.h"

#include <algorithm>
#include <cctype>
#include <sstream>
#include <string_view>
#include <vector>

#include <SDL3/SDL.h>

#include "Asset/AssetPack.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Platform.h"

#ifndef NOVA_ENGINE_ROOT
#define NOVA_ENGINE_ROOT ""
#endif

namespace Nova::Editor {

    using Core::FileSystem;

    namespace {

        std::string SanitizeFileName(const std::string& name) {
            std::string out;
            for (char c : name)
                out += (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 32) ? '_' : c;
            while (!out.empty() && (out.back() == '.' || out.back() == ' '))
                out.pop_back();
            return out.empty() ? "Game" : out;
        }

        bool LooksLikeEngineRoot(const std::filesystem::path& dir) {
            return FileSystem::Exists(dir / "CMakeLists.txt")
                && FileSystem::Exists(dir / "Nova-Runtime")
                && FileSystem::Exists(dir / "Nova-Editor");
        }

        /** Nova sources: compile-time root, then walk up from the running editor. */
        std::filesystem::path FindEngineRoot() {
            const std::filesystem::path compiled(NOVA_ENGINE_ROOT);
            if (!compiled.empty() && LooksLikeEngineRoot(compiled))
                return compiled;

            std::filesystem::path dir = FileSystem::ExecutableDirectory();
            for (int i = 0; i < 6 && !dir.empty(); ++i) {
                if (LooksLikeEngineRoot(dir))
                    return dir;
                const auto parent = dir.parent_path();
                if (parent == dir)
                    break;
                dir = parent;
            }
            return {};
        }

        std::filesystem::path HostRuntimePath(const std::filesystem::path& engineRoot, const GameBuildSettings& settings) {
            const std::string fileName = settings.RuntimeFileName();
            if (!engineRoot.empty())
                return engineRoot / "Bin" / settings.TargetId() / settings.ConfigurationName() / fileName;

            // Editor and runtime of the same configuration still sit next to each other.
            if (settings.ConfigurationName() == std::string_view(NOVA_BUILD_TYPE_NAME)
                && settings.TargetId() == GameBuildSettings::HostTargetId())
                return FileSystem::ExecutableDirectory() / fileName;
            return {};
        }

        std::filesystem::path PrebuiltRuntimePath(const std::filesystem::path& engineRoot, const GameBuildSettings& settings) {
            if (engineRoot.empty())
                return {};
            return engineRoot / "Runtimes" / settings.TargetId() / settings.ConfigurationName() / settings.RuntimeFileName();
        }

        std::string Trim(std::string_view text) {
            size_t begin = 0;
            size_t end = text.size();
            while (begin < end && std::isspace(static_cast<unsigned char>(text[begin])))
                ++begin;
            while (end > begin && std::isspace(static_cast<unsigned char>(text[end - 1])))
                --end;
            return std::string(text.substr(begin, end - begin));
        }

        std::string CacheValue(const std::string& cache, std::string_view key) {
            std::istringstream in(cache);
            std::string line;
            const std::string prefix = std::string(key) + ":";
            while (std::getline(in, line)) {
                if (!line.starts_with(prefix))
                    continue;
                const auto eq = line.find('=');
                if (eq == std::string::npos)
                    continue;
                return Trim(line.substr(eq + 1));
            }
            return {};
        }

        bool CacheSupportsConfiguration(const std::string& cache, const char* configuration) {
            const std::string types = CacheValue(cache, "CMAKE_CONFIGURATION_TYPES");
            if (!types.empty()) {
                std::istringstream in(types);
                std::string item;
                while (std::getline(in, item, ';')) {
                    if (Trim(item) == configuration)
                        return true;
                }
                return false;
            }
            const std::string buildType = CacheValue(cache, "CMAKE_BUILD_TYPE");
            return buildType.empty() || buildType == configuration;
        }

        void CollectCMakeBuildDirs(const std::filesystem::path& engineRoot, const GameBuildSettings& settings,
            std::vector<std::filesystem::path>& outDirs) {
            const auto addIfConfigured = [&](const std::filesystem::path& dir) {
                if (FileSystem::Exists(dir / "CMakeCache.txt"))
                    outDirs.push_back(dir);
            };

            // Native tree, then triplet trees prepared for cross-compilation.
            addIfConfigured(engineRoot / "Build");
            addIfConfigured(engineRoot / "Build" / settings.TargetId());
            addIfConfigured(engineRoot / "Build" / settings.ConfigurationName());
            addIfConfigured(engineRoot / "Build" / settings.TargetId() / settings.ConfigurationName());

            const std::filesystem::path buildRoot = engineRoot / "Build";
            if (!FileSystem::Exists(buildRoot))
                return;

            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(buildRoot, ec)) {
                if (!entry.is_directory())
                    continue;
                addIfConfigured(entry.path());
                std::error_code nestedEc;
                for (const auto& nested : std::filesystem::directory_iterator(entry.path(), nestedEc)) {
                    if (nested.is_directory())
                        addIfConfigured(nested.path());
                }
            }
        }

        bool RunProcess(const std::vector<std::string>& args, const std::filesystem::path& workingDirectory,
            std::string& outOutput, int& outExitCode, std::string& outError) {
            std::vector<const char*> argv;
            argv.reserve(args.size() + 1);
            for (const auto& arg : args)
                argv.push_back(arg.c_str());
            argv.push_back(nullptr);

            SDL_PropertiesID props = SDL_CreateProperties();
            SDL_SetPointerProperty(props, SDL_PROP_PROCESS_CREATE_ARGS_POINTER, argv.data());
            SDL_SetNumberProperty(props, SDL_PROP_PROCESS_CREATE_STDOUT_NUMBER, SDL_PROCESS_STDIO_APP);
            SDL_SetBooleanProperty(props, SDL_PROP_PROCESS_CREATE_STDERR_TO_STDOUT_BOOLEAN, true);
            if (!workingDirectory.empty())
                SDL_SetStringProperty(props, SDL_PROP_PROCESS_CREATE_WORKING_DIRECTORY_STRING, workingDirectory.string().c_str());

            SDL_Process* process = SDL_CreateProcessWithProperties(props);
            SDL_DestroyProperties(props);
            if (!process) {
                outError = SDL_GetError();
                return false;
            }

            size_t size = 0;
            void* data = SDL_ReadProcess(process, &size, &outExitCode);
            if (data) {
                outOutput.assign(static_cast<const char*>(data), size);
                SDL_free(data);
            }
            SDL_DestroyProcess(process);
            return true;
        }

        std::string Tail(const std::string& text, size_t maxChars) {
            if (text.size() <= maxChars)
                return text;
            return text.substr(text.size() - maxChars);
        }

        /**
         * Builds Nova-Runtime for `settings.m_Configuration` from the engine CMake tree.
         * Independent of the configuration the editor itself was built with.
         */
        bool CompileHostRuntime(const std::filesystem::path& engineRoot, const GameBuildSettings& settings, std::string& outError) {
            if (engineRoot.empty()) {
                outError = "Nova engine root not found: cannot compile Nova-Runtime for "
                    + std::string(settings.ConfigurationName()) + ".";
                return false;
            }

            std::vector<std::filesystem::path> buildDirs;
            CollectCMakeBuildDirs(engineRoot, settings, buildDirs);
            std::sort(buildDirs.begin(), buildDirs.end());
            buildDirs.erase(std::unique(buildDirs.begin(), buildDirs.end()), buildDirs.end());
            if (buildDirs.empty()) {
                outError = "No CMake build tree found under " + (engineRoot / "Build").string()
                    + ". Configure Nova first (for example: cmake --preset ninja-multi).";
                return false;
            }

            std::string lastError;
            for (const auto& buildDir : buildDirs) {
                std::string cache;
                std::string readError;
                if (!FileSystem::ReadTextFile(buildDir / "CMakeCache.txt", cache, readError))
                    continue;
                if (!CacheSupportsConfiguration(cache, settings.ConfigurationName()))
                    continue;

                NOVA_LOG_INFO(("[Editor] Building Nova-Runtime (" + std::string(settings.ConfigurationName())
                    + ") in " + buildDir.string()).c_str());

                std::vector<std::string> args = {
                    "cmake", "--build", buildDir.string(),
                    "--config", settings.ConfigurationName(),
                    "--target", "Nova-Runtime",
                    "--parallel"
                };
                std::string output;
                int exitCode = -1;
                std::string runError;
                if (!RunProcess(args, engineRoot, output, exitCode, runError)) {
                    lastError = "Failed to start cmake: " + runError;
                    continue;
                }
                if (exitCode != 0) {
                    lastError = "cmake --build failed for Nova-Runtime (" + std::string(settings.ConfigurationName())
                        + "), exit code " + std::to_string(exitCode) + ".\n" + Tail(output, 1500);
                    continue;
                }
                return true;
            }

            if (lastError.empty()) {
                outError = "No CMake tree under " + (engineRoot / "Build").string()
                    + " can build configuration " + settings.ConfigurationName()
                    + ". Use a multi-config preset (ninja-multi / vs2022), or configure that build type.";
            } else {
                outError = lastError;
            }
            return false;
        }

        std::filesystem::path ResolveRuntime(const GameBuildSettings& settings, std::string& outError) {
            const std::filesystem::path engineRoot = FindEngineRoot();

            if (!settings.CanBuildOnHost()) {
                const std::filesystem::path prebuilt = PrebuiltRuntimePath(engineRoot, settings);
                if (!prebuilt.empty() && FileSystem::Exists(prebuilt))
                    return prebuilt;

                outError = std::string("Cannot ship a ") + settings.PlatformName() + " " + settings.ArchitectureName()
                    + " game from this editor (" + NOVA_PLATFORM_NAME + " / "
                    + GameBuildSettings::HostDefaults().ArchitectureName() + ").\n"
                    + "Cross-compilation is not available yet. Place a matching runtime at:\n"
                    + (prebuilt.empty() ? std::string("<engine>/Runtimes/<Platform>-<Arch>/<Config>/Nova-Runtime")
                                        : prebuilt.string());
                return {};
            }

            std::string compileError;
            const bool compiled = CompileHostRuntime(engineRoot, settings, compileError);

            std::filesystem::path runtime = HostRuntimePath(engineRoot, settings);
            if (compiled && !runtime.empty() && FileSystem::Exists(runtime))
                return runtime;

            // Compile can fail when the editor is launched without CMake on PATH:
            // still ship a runtime that was already built for the requested configuration.
            if (!compiled && !runtime.empty() && FileSystem::Exists(runtime)) {
                NOVA_LOG_WARN(("[Editor] Using existing Nova-Runtime at " + runtime.string()
                    + " (could not rebuild: " + compileError + ")").c_str());
                return runtime;
            }

            if (!compiled) {
                outError = compileError;
                if (!runtime.empty())
                    outError += "\nExpected runtime: " + runtime.string();
                return {};
            }

            outError = "Nova-Runtime was built but the executable was not found";
            if (!runtime.empty())
                outError += " at " + runtime.string();
            outError += ".";
            return {};
        }

    } // namespace

    GameExportResult ExportGame(const Core::Project::Project& project, const GameBuildSettings& settings) {
        GameExportResult result;

        std::string runtimeError;
        const std::filesystem::path runtime = ResolveRuntime(settings, runtimeError);
        if (runtime.empty()) {
            result.m_Message = runtimeError.empty() ? "Nova-Runtime not found." : runtimeError;
            return result;
        }

        const std::string gameName = SanitizeFileName(project.GetConfig().m_Name);
        const std::filesystem::path outputDir = project.GetProjectDirectory() / "Build" / settings.OutputFolderName(gameName);
        const std::filesystem::path packFile = outputDir / (gameName + Core::Asset::AssetPack::kFileExtension);
        result.m_Executable = outputDir / settings.ExecutableFileName(gameName);

        if (!FileSystem::CreateDirectories(outputDir)) {
            result.m_Message = "Failed to create " + outputDir.string();
            return result;
        }

        result.m_PackReport = Core::Asset::AssetPackBuilder::BuildProject(project, packFile);
        if (!result.m_PackReport.m_Success) {
            result.m_Message = "Asset pack build failed: " + result.m_PackReport.m_Error;
            return result;
        }

        std::error_code ec;
        std::filesystem::copy_file(runtime, result.m_Executable, std::filesystem::copy_options::overwrite_existing, ec);
        if (ec) {
            result.m_Message = "Failed to copy the runtime to " + result.m_Executable.string() + ": " + ec.message();
            return result;
        }
        std::filesystem::permissions(result.m_Executable,
            std::filesystem::perms::owner_exec | std::filesystem::perms::group_exec | std::filesystem::perms::others_exec,
            std::filesystem::perm_options::add, ec);

        const auto& report = result.m_PackReport;
        result.m_Success = true;
        result.m_Message = "Game exported to " + outputDir.string() + "\n\n"
            + std::string(settings.PlatformName()) + " / " + settings.ArchitectureName()
            + " / " + settings.ConfigurationName() + "\n"
            + std::to_string(report.m_SceneCount) + " scene(s), " +
            std::to_string(report.m_MeshCount) + " mesh(es), " +
            std::to_string(report.m_TextureCount) + " texture(s), " +
            std::to_string(report.m_ShaderCount) + " shader(s), " +
            std::to_string(report.m_RawCount) + " other file(s)\n" +
            "Pack size: " + std::to_string(report.m_PackSize / 1024) + " KiB";
        for (const auto& warning : report.m_Warnings)
            result.m_Message += "\nWarning: " + warning;

        NOVA_LOG_INFO(("[Editor] " + result.m_Message).c_str());
        return result;
    }

    bool LaunchGame(const std::filesystem::path& executable, std::string& outError) {
        const std::string exe = executable.string();
        const char* args[] = { exe.c_str(), nullptr };
        SDL_Process* process = SDL_CreateProcess(args, false);
        if (!process) {
            outError = std::string("Failed to start ") + exe + ": " + SDL_GetError();
            return false;
        }
        SDL_DestroyProcess(process); // Releases the handle only; the game keeps running.
        return true;
    }

} // namespace Nova::Editor