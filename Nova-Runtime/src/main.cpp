#include "Core/Application.h"
#include "Core/EntryPoint.h"
#include "Core/Log.h"
#include "Core/Window.h"

#include "GameLayer.h"

Nova::Core::Application* Nova::Core::CreateApplication(ApplicationCommandLineArgs /*args*/) {
    NOVA_LOG_INFO("Starting Nova Runtime");

    Window::WindowDesc windowDesc;
    windowDesc.m_Title = "Nova Runtime";
    windowDesc.m_Width = 1280;
    windowDesc.m_Height = 720;
    windowDesc.m_Resizable = true;
    windowDesc.m_VSync = true;

    auto* app = new Application(windowDesc);
    app->GetWindow().SetGraphicsAPI(GraphicsAPI::Vulkan);
    app->GetLayerStack().PushLayer<Nova::Runtime::GameLayer>();
    return app;
}