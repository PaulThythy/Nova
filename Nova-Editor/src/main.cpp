#include "Core/Application.h"
#include "Core/EntryPoint.h"
#include "Core/Log.h"
#include "Core/VirtualFileSystem.h"
#include "Core/Window.h"

#include "Editor/EditorLayer.h"

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs /*args*/) {
    NV_LOG_INFO("Starting Nova Editor");

    VirtualFileSystem::Mount("Editor", NOVA_EDITOR_RESOURCES_DIR);
    VirtualFileSystem::Mount("Samples", NOVA_SAMPLES_RESOURCES_DIR);

    Window::WindowDesc windowDesc;
    windowDesc.m_Title = "Nova Editor";
    windowDesc.m_Width = 1500;
    windowDesc.m_Height = 900;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Application(windowDesc);
    app->GetWindow().SetGraphicsAPI(GraphicsAPI::Vulkan);
    app->GetLayerStack().PushLayer<Nova::Editor::EditorLayer>();
    return app;
}
