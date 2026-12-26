#include "Editor/UI/Panels/MainMenuBar.h"

#include "imgui.h"

#include "Editor/EditorContext.h"
#include "Editor/GameBuildSettings.h"
#include "Project/Project.h"

namespace Nova::Editor::UI::Panels {

    void MainMenuBar::OnImGuiRender(EditorContext& ctx, std::span<const std::unique_ptr<EditorPanel>> panels) {
        ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(0, 0, 0, 0));

        if (ImGui::BeginMainMenuBar()) {
            const bool hasProject = ctx.HasProject();

            if (ImGui::BeginMenu("File")) {
                if (ImGui::MenuItem("New Project...", "Ctrl+Shift+N"))
                    ctx.PromptNewProject();
                if (ImGui::MenuItem("Open Project...", "Ctrl+Shift+O"))
                    ctx.PromptOpenProject();

                ImGui::Separator();

                if (ImGui::MenuItem("New Scene", "Ctrl+N"))
                    ctx.NewScene();
                if (ImGui::MenuItem("Open Scene...", "Ctrl+O"))
                    ctx.PromptOpenScene();
                if (ImGui::MenuItem("Save Scene", "Ctrl+S"))
                    ctx.SaveScene();
                if (ImGui::MenuItem("Save Scene As...", "Ctrl+Shift+S"))
                    ctx.PromptSaveSceneAs();

                ImGui::Separator();

                if (ImGui::MenuItem("Import Asset...", nullptr, false, hasProject))
                    ctx.PromptImportAsset(Core::Project::Project::GetActive()->GetAssetDirectory());
                if (ImGui::BeginMenu("Export")) {
                    ImGui::MenuItem("Selected as GLTF");
                    if (ImGui::MenuItem("Package", nullptr, false, hasProject))
                        ctx.PromptBuildProject();
                    ImGui::EndMenu();
                }

                ImGui::Separator();
                ImGui::MenuItem("Project Settings");
                ImGui::MenuItem("Preferences");

                ImGui::Separator();
                ImGui::MenuItem("Exit", "Alt+F4");

                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Edit")) {
                ImGui::MenuItem("Undo", "Ctrl+Z");
                ImGui::MenuItem("Redo", "Ctrl+Y");

                ImGui::Separator();
                ImGui::MenuItem("Cut", "Ctrl+X");
                ImGui::MenuItem("Copy", "Ctrl+C");
                ImGui::MenuItem("Paste", "Ctrl+V");
                ImGui::MenuItem("Duplicate", "Ctrl+D");
                ImGui::MenuItem("Delete", "Del");

                ImGui::Separator();
                if (ImGui::BeginMenu("Snapping")) {
                    static bool snapT = true;
                    ImGui::MenuItem("Translate", nullptr, &snapT);
                    ImGui::EndMenu();
                }

                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Create")) {
                ImGui::MenuItem("Empty Entity");
                if (ImGui::BeginMenu("3D Object")) {
                    ImGui::MenuItem("Plane");
                    ImGui::MenuItem("Sphere");
                    ImGui::EndMenu();
                }
                ImGui::MenuItem("Camera");
                if (ImGui::BeginMenu("Light")) {
                    ImGui::MenuItem("Directional");
                    ImGui::MenuItem("Point");
                    ImGui::MenuItem("Spot");
                    ImGui::EndMenu();
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Scene")) {
                const bool playing = ctx.IsPlaying();
                if (ImGui::MenuItem("Play", nullptr, false, !playing))
                    ctx.RequestPlay();
                if (ImGui::MenuItem("Stop", nullptr, false, playing))
                    ctx.RequestStop();
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Window")) {
                for (const auto& panel : panels) {
                    bool open = panel->IsOpen();
                    if (ImGui::MenuItem(panel->GetName().c_str(), nullptr, &open))
                        panel->SetOpen(open);
                }
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Build")) {
                if (ImGui::MenuItem("Build Project", "Ctrl+B", false, hasProject))
                    ctx.PromptBuildProject();
                if (!hasProject)
                    ImGui::TextDisabled("Create or open a project to build a game.");
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Tools")) {
                ImGui::MenuItem("Profiler");
                ImGui::EndMenu();
            }

            if (ImGui::BeginMenu("Help")) {
                ImGui::MenuItem("Documentation");
                ImGui::MenuItem("About Nova");
                ImGui::MenuItem("Check for Updates");
                ImGui::MenuItem("Report Issues");
                ImGui::EndMenu();
            }

            ImGui::EndMainMenuBar();
        }

        ImGui::PopStyleColor();

        DrawBuildDialog(ctx);
        DrawMessagePopup(ctx);
    }

    void MainMenuBar::DrawMessagePopup(EditorContext& ctx) {
        constexpr const char* kPopupId = "##EditorMessage";
        if (ctx.ConsumeMessage(m_MessageTitle, m_MessageText))
            ImGui::OpenPopup(kPopupId);

        ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Appearing);
        if (ImGui::BeginPopupModal(kPopupId, nullptr, ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoTitleBar)) {
            ImGui::TextUnformatted(m_MessageTitle.c_str());
            ImGui::Separator();
            ImGui::PushTextWrapPos(0.0f);
            ImGui::TextUnformatted(m_MessageText.c_str());
            ImGui::PopTextWrapPos();
            ImGui::Spacing();
            if (ImGui::Button("OK", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Enter))
                ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
        }
    }
    
    //TODO put this in a new file
    void MainMenuBar::DrawBuildDialog(EditorContext& ctx) {
        constexpr const char* kPopupId = "Build Game";
        if (ctx.ConsumeBuildDialogRequest())
            ImGui::OpenPopup(kPopupId);

        ImGui::SetNextWindowSize(ImVec2(520.0f, 0.0f), ImGuiCond_Appearing);
        if (!ImGui::BeginPopupModal(kPopupId, nullptr, ImGuiWindowFlags_NoSavedSettings))
            return;

        GameBuildSettings& settings = ctx.GetBuildSettings();

        constexpr const char* kPlatforms[] = { "Windows", "Linux" };
        constexpr const char* kArchitectures[] = { "x86_64", "x86", "ARM64" };
        constexpr const char* kConfigurations[] = { "Debug", "Release", "RelWithDebInfo", "MinSizeRel", "Dist" };

        int platform = static_cast<int>(settings.m_Platform);
        int architecture = static_cast<int>(settings.m_Architecture);
        int configuration = static_cast<int>(settings.m_Configuration);

        ImGui::TextUnformatted("Choose the target before building the game.");
        ImGui::Spacing();

        if (ImGui::Combo("Platform", &platform, kPlatforms, IM_ARRAYSIZE(kPlatforms)))
            settings.m_Platform = static_cast<GameBuildPlatform>(platform);
        if (ImGui::Combo("Architecture", &architecture, kArchitectures, IM_ARRAYSIZE(kArchitectures)))
            settings.m_Architecture = static_cast<GameBuildArchitecture>(architecture);
        if (ImGui::Combo("Configuration", &configuration, kConfigurations, IM_ARRAYSIZE(kConfigurations)))
            settings.m_Configuration = static_cast<GameBuildConfiguration>(configuration);

        ImGui::Spacing();
        if (auto project = Core::Project::Project::GetActive()) {
            const std::string gameName = project->GetConfig().m_Name.empty() ? "Game" : project->GetConfig().m_Name;
            const auto outputDir = project->GetProjectDirectory() / "Build" / settings.OutputFolderName(gameName);
            ImGui::TextWrapped("Output: %s", outputDir.string().c_str());
        }

        if (!settings.CanBuildOnHost()) {
            ImGui::Spacing();
            ImGui::TextWrapped("This editor can only produce a runtime for %s / %s. Other targets need a prebuilt runtime under Runtimes/.",
                GameBuildSettings::HostDefaults().PlatformName(),
                GameBuildSettings::HostDefaults().ArchitectureName());
        }

        ImGui::Spacing();
        ImGui::Separator();
        ImGui::Spacing();

        const bool canBuild = ctx.HasProject();
        if (!canBuild)
            ImGui::BeginDisabled();
        if (ImGui::Button("Build", ImVec2(120.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
            ctx.BuildProject(false);
        }
        if (!canBuild)
            ImGui::EndDisabled();

        ImGui::SameLine();
        const bool canRun = canBuild && settings.CanRunOnHost();
        if (!canRun)
            ImGui::BeginDisabled();
        if (ImGui::Button("Build and Run", ImVec2(140.0f, 0.0f))) {
            ImGui::CloseCurrentPopup();
            ctx.BuildProject(true);
        }
        const bool runHovered = ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled);
        if (!canRun)
            ImGui::EndDisabled();
        if (!settings.CanRunOnHost() && runHovered)
            ImGui::SetTooltip("Available when the target matches this machine.");

        ImGui::SameLine();
        if (ImGui::Button("Cancel", ImVec2(120.0f, 0.0f)) || ImGui::IsKeyPressed(ImGuiKey_Escape))
            ImGui::CloseCurrentPopup();

        ImGui::EndPopup();
    }

} // namespace Nova::Editor::UI::Panels