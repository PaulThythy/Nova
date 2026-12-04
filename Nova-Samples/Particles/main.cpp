#include "Core/Application.h"
#include "Core/VirtualFileSystem.h"
#include "Core/Window.h"
#include "Core/EntryPoint.h"

#include "SDLLayer.h"

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs /*args*/)
{
    Nova::Core::VirtualFileSystem::Mount("Sample", NOVA_SAMPLE_RESOURCES_DIR);

    Nova::Core::Window::WindowDesc windowDesc;
    windowDesc.m_Title = "Nova Particles Test";
    windowDesc.m_Width = 1500;
    windowDesc.m_Height = 900;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Nova::Core::Application(windowDesc);
    app->GetLayerStack().PushLayer<SDLLayer>();
    return app;
}