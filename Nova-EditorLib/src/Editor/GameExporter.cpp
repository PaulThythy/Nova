#include "Editor/GameExporter.h"

#include <string_view>

#include <SDL3/SDL.h>

#include "Asset/AssetPack.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"

namespace Nova::Editor {

    using Core::FileSystem;

    namespace {

#if defined(_WIN32)
        constexpr const char* kExecutableSuffix = ".exe";
#else
        constexpr const char* kExecutableSuffix = "";
#endif

        /** Built next to the editor (same configuration); Nova-Editor depends on it in CMake. */
        std::filesystem::path FindRuntimeExecutable() {
            return FileSystem::ExecutableDirectory() / (std::string("Nova-Runtime") + kExecutableSuffix);
        }

        std::string SanitizeFileName(const std::string& name) {
            std::string out;
            for (char c : name)
                out += (std::string_view("<>:\"/\\|?*").find(c) != std::string_view::npos || static_cast<unsigned char>(c) < 32) ? '_' : c;
            while (!out.empty() && (out.back() == '.' || out.back() == ' '))
                out.pop_back();
            return out.empty() ? "Game" : out;
        }

    } // namespace

    GameExportResult ExportGame(const Core::Project::Project& project) {
        GameExportResult result;

        const std::filesystem::path runtime = FindRuntimeExecutable();
        if (!FileSystem::Exists(runtime)) {
            result.m_Message = "Nova-Runtime not found at " + runtime.string() + ". Build the Nova-Runtime target first.";
            return result;
        }

        const std::string gameName = SanitizeFileName(project.GetConfig().m_Name);
        const std::filesystem::path outputDir = project.GetProjectDirectory() / "Build";
        const std::filesystem::path packFile = outputDir / (gameName + Core::Asset::AssetPack::kFileExtension);
        result.m_Executable = outputDir / (gameName + kExecutableSuffix);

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
        result.m_Message = "Game exported to " + outputDir.string() + "\n\n" +
            std::to_string(report.m_SceneCount) + " scene(s), " +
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