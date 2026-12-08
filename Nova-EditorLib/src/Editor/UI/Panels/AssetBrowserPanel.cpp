#include "Editor/UI/Panels/AssetBrowserPanel.h"

#include "Core/FileSystem.h"

#include "imgui.h"

namespace Nova::Editor::UI::Panels {

    void AssetBrowserPanel::OnImGuiRender(EditorContext& /*ctx*/) {
        if (!IsOpen())
            return;

        if (ImGui::Begin(GetName().c_str(), GetOpenFlag())) {
            ImGui::TextDisabled("TODO: files / assets.");
            ImGui::Separator();

            ImGui::TextUnformatted("Mounts:");
            for (const auto& [name, root] : Core::FileSystem::GetMounts())
                ImGui::BulletText("%s:// -> %s", name.c_str(), root.generic_string().c_str());
        }
        ImGui::End();
    }

} // namespace Nova::Editor::UI::Panels