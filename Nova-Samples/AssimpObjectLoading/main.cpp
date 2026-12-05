#include "Core/Application.h"
#include "Core/EntryPoint.h"
#include "Core/FileSystem.h"
#include "Core/Window.h"

#include "AssimpLayer.h"

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs /*args*/)
{
    Nova::Core::FileSystem::Mount("Samples", NOVA_SAMPLES_RESOURCES_DIR);
    Nova::Core::FileSystem::Mount("Sample", NOVA_SAMPLE_RESOURCES_DIR);

    Nova::Core::Window::WindowDesc windowDesc;
    windowDesc.m_Title = "Nova Assimp Object Loading Test";
    windowDesc.m_Width = 1500;
    windowDesc.m_Height = 900;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Nova::Core::Application(windowDesc);
    app->GetLayerStack().PushLayer<AssimpLayer>();
    return app;
}
