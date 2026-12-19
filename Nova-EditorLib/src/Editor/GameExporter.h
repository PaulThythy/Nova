#ifndef GAMEEXPORTER_H
#define GAMEEXPORTER_H
#include <filesystem>
#include <string>

#include "Asset/AssetPackBuilder.h"
#include "Project/Project.h"

namespace Nova::Editor {

    struct GameExportResult {
        bool m_Success = false;
        std::string m_Message;
        std::filesystem::path m_Executable;
        Core::Asset::AssetPackBuildReport m_PackReport;
    };

    /**
     * Ships a project as a standalone game in `<project>/Build/<Name>/`:
     * `<Name>.npack` (every resource, obfuscated) + `<Name>[.exe]`, a copy of Nova-Runtime, which
     * loads the pack sitting next to it. No editor code nor project file is needed to run it.
     */
    GameExportResult ExportGame(const Core::Project::Project& project);

    /** Starts the exported game as a separate process. */
    bool LaunchGame(const std::filesystem::path& executable, std::string& outError);

} // namespace Nova::Editor

#endif // GAMEEXPORTER_H