#include "Editor/Panels/AssetBrowserPanel.h"

#include "imgui.h"

#include "Core/VirtualFileSystem.h"

namespace Nova::Editor {

    void AssetBrowserPanel::OnImGuiRender(EditorContext& /*ctx*/) {
        if (!IsOpen())
            return;

        if (ImGui::Begin(GetName().c_str(), GetOpenFlag())) {
            ImGui::TextDisabled("TODO: files / assets.");
            ImGui::Separator();

            ImGui::TextUnformatted("Mounts:");
            for (const auto& [name, root] : Core::VirtualFileSystem::GetMounts())
                ImGui::BulletText("%s:// -> %s", name.c_str(), root.generic_string().c_str());
        }
        ImGui::End();
    }

} // namespace Nova::Editor
