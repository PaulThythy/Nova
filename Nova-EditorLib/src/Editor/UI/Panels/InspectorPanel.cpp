#include "Editor/UI/Panels/InspectorPanel.h"

#include "imgui.h"

#include "Editor/EditorContext.h"
#include "Editor/UI/ComponentUI/ComponentUI.h"
#include "Scene/Components/NameComponent.h"

namespace Nova::Editor::UI::Panels {

    using Core::Scene::Components::NameComponent;

    void InspectorPanel::OnImGuiRender(EditorContext& ctx) {
        if (!IsOpen())
            return;

        if (!ImGui::Begin(GetName().c_str(), GetOpenFlag(), ImGuiWindowFlags_NoScrollbar)) {
            ImGui::End();
            return;
        }

        auto& registry = ctx.GetScene().GetRegistry();
        const EditorSelection& selection = ctx.GetSelection();

        // Multi-selection: inspect / edit only the first selected entity for now.
        const entt::entity entity = selection.GetSelected();
        if (entity == entt::null || !registry.valid(entity)) {
            ImGui::TextDisabled("No entity selected.");
            ImGui::End();
            return;
        }

        if (const auto* name = registry.try_get<NameComponent>(entity))
            ImGui::TextUnformatted(name->m_Name.c_str());
        else
            ImGui::TextUnformatted("Unnamed");

        if (selection.GetEntities().size() > 1)
            ImGui::TextDisabled("%zu entities selected (editing first)", selection.GetEntities().size());

        ImGui::Separator();

        ComponentUI::DrawTransformComponent(registry, entity);
        ComponentUI::DrawLightComponent(registry, entity, ctx.GetScene().GetShadowMaps());
        ComponentUI::DrawMeshRendererComponent(registry, entity);

        ImGui::End();
    }

} // namespace Nova::Editor::UI::Panels