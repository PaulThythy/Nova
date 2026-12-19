#include <filesystem>
#include <string>
#include <string_view>

#include <SDL3/SDL.h>

#include "Asset/AssetPack.h"
#include "Core/Application.h"
#include "Core/EntryPoint.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Window.h"
#include "Project/Project.h"

#include "GameLayer.h"

namespace {

    using Nova::Core::FileSystem;
    using Nova::Core::Asset::AssetPack;
    using Nova::Core::Project::Project;

    struct LaunchOptions {
        std::filesystem::path m_Pack;
        std::filesystem::path m_Project;
    };

    /** `--pack <file.npack>`, `--project <file.nproj>`, or a bare path recognized by its extension. */
    LaunchOptions ParseArguments(Nova::Core::ApplicationCommandLineArgs args) {
        LaunchOptions options;
        for (int i = 1; i < args.Count; ++i) {
            const std::string_view arg = args[i];
            if (arg == "--pack" && i + 1 < args.Count)
                options.m_Pack = args[++i];
            else if (arg == "--project" && i + 1 < args.Count)
                options.m_Project = args[++i];
            else if (std::filesystem::path(arg).extension() == AssetPack::kFileExtension)
                options.m_Pack = arg;
            else if (std::filesystem::path(arg).extension() == Project::kFileExtension)
                options.m_Project = arg;
        }
        return options;
    }

    /** A shipped game is `<Game>` + `<Game>.npack`; otherwise the only pack next to the executable. */
    std::filesystem::path FindShippedPack(Nova::Core::ApplicationCommandLineArgs args) {
        const std::filesystem::path exeDir = FileSystem::ExecutableDirectory();
        if (args.Count > 0) {
            const auto named = exeDir / (std::filesystem::path(args[0]).stem().string() + AssetPack::kFileExtension);
            if (FileSystem::Exists(named))
                return named;
        }

        std::filesystem::path found;
        std::error_code ec;
        for (const auto& entry : std::filesystem::directory_iterator(exeDir, ec)) {
            if (entry.path().extension() != AssetPack::kFileExtension)
                continue;
            if (!found.empty())
                return {}; // Ambiguous: require --pack.
            found = entry.path();
        }
        return found;
    }

    std::shared_ptr<Project> LoadGame(const LaunchOptions& options, std::string& outError) {
        if (!options.m_Project.empty())
            return Project::Load(options.m_Project);

        if (options.m_Pack.empty()) {
            outError = "No game data found: place the game's .npack next to the executable, "
                       "or start with --pack <file.npack> / --project <file.nproj>.";
            return nullptr;
        }

        auto pack = AssetPack::Open(options.m_Pack, outError);
        if (!pack)
            return nullptr;
        AssetPack::SetActive(pack);
        return Project::LoadFromPack();
    }

} // namespace

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs args) {
    NOVA_LOG_INFO("Starting Nova Runtime");

    LaunchOptions options = ParseArguments(args);
    if (options.m_Pack.empty() && options.m_Project.empty())
        options.m_Pack = FindShippedPack(args);

    std::string error;
    auto project = LoadGame(options, error);
    if (!project) {
        if (error.empty())
            error = "Failed to load the game (see the log for details).";
        NOVA_LOG_ERROR(error.c_str());
        SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Nova Runtime", error.c_str(), nullptr);
        return nullptr;
    }

    Window::WindowDesc windowDesc;
    windowDesc.m_Title = project->GetConfig().m_Name;
    windowDesc.m_Width = 1280;
    windowDesc.m_Height = 720;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Application(windowDesc);
    app->GetWindow().SetGraphicsAPI(GraphicsAPI::Vulkan);
    app->GetLayerStack().PushLayer<Nova::Runtime::GameLayer>(project->GetConfig().m_StartScene);
    return app;
}