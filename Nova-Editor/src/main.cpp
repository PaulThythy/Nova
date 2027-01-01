#include <filesystem>
#include <string_view>

#include "Core/Application.h"
#include "Core/EntryPoint.h"
#include "Core/FileSystem.h"
#include "Core/Log.h"
#include "Core/Window.h"
#include "Project/Project.h"

#include "Editor/EditorLayer.h"

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs args) {
    NOVA_LOG_INFO("Starting Nova Editor");

    FileSystem::Mount("Editor", NOVA_EDITOR_RESOURCES_DIR);
    FileSystem::Mount("Samples", NOVA_SAMPLES_RESOURCES_DIR);

    // `Nova-Editor [--project] <file.nproj>` opens that project at startup.
    Nova::Editor::EditorLayerDesc editorDesc;
    for (int i = 1; i < args.Count; ++i) {
        const std::string_view arg = args[i];
        if (arg == "--project" && i + 1 < args.Count)
            editorDesc.m_ProjectFile = args[++i];
        else if (std::filesystem::path(arg).extension() == Project::Project::kFileExtension)
            editorDesc.m_ProjectFile = arg;
    }

    Window::WindowDesc windowDesc;
    windowDesc.m_Title = "Nova Editor";
    windowDesc.m_Width = 1500;
    windowDesc.m_Height = 900;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Application(windowDesc);
    app->GetWindow().SetGraphicsAPI(GraphicsAPI::Vulkan);
    app->GetLayerStack().PushLayer<Nova::Editor::EditorLayer>(std::move(editorDesc));
    return app;
}