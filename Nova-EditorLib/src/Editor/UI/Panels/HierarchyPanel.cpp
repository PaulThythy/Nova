#include "Editor/UI/Panels/HierarchyPanel.h"

#include <algorithm>
#include <cstdint>

#include "imgui.h"

#include "Editor/EditorContext.h"
#include "Scene/Components/NameComponent.h"
#include "Scene/Scene.h"

namespace Nova::Editor::UI::Panels {

    using Core::Scene::Components::NameComponent;

    namespace {

        constexpr const char* kHierarchyPayload = "HIERARCHY_ENTITIES";

        const char* GetEntityLabel(const Core::Scene::Scene& scene, entt::entity entity) {
            if (const auto* name = scene.GetRegistry().try_get<NameComponent>(entity))
                return name->m_Name.c_str();
            return "Unnamed";
        }

        bool Contains(std::span<const entt::entity> entities, entt::entity entity) {
            return std::find(entities.begin(), entities.end(), entity) != entities.end();
        }

    } // namespace

    bool HierarchyPanel::IsDraggable(const Core::Scene::Scene& scene, entt::entity entity) {
        return entity != entt::null
            && entity != scene.GetRootEntity()
            && entity != scene.GetMainCamera();
    }

    std::vector<entt::entity> HierarchyPanel::CollectDragEntities(const Core::Scene::Scene& scene, entt::entity entity, const EditorSelection& selection) {
        std::vector<entt::entity> entities;
        if (selection.IsSelected(entity) && selection.GetEntities().size() > 1) {
            for (entt::entity selected : selection.GetEntities()) {
                if (IsDraggable(scene, selected))
                    entities.push_back(selected);
            }
        } else if (IsDraggable(scene, entity)) {
            entities.push_back(entity);
        }
        return entities;
    }

    void HierarchyPanel::ParentDraggedEntities(Core::Scene::Scene& scene, entt::entity newParent, std::span<const entt::entity> dragged) {
        if (newParent == entt::null)
            return;

        // Copy: reparenting must not depend on the ImGui payload buffer.
        const std::vector<entt::entity> entities(dragged.begin(), dragged.end());
        for (entt::entity child : entities) {
            if (child == newParent || !IsDraggable(scene, child))
                continue;

            // Keep nested selection groups intact: only reparent selection roots.
            if (Contains(entities, scene.GetParent(child)))
                continue;

            scene.ParentEntity(child, newParent);
        }
    }

    void HierarchyPanel::DrawEntityNode(EditorContext& ctx, entt::entity entity) {
        auto& scene = ctx.GetScene();
        if (entity == scene.GetMainCamera())
            return;

        EditorSelection& selection = ctx.GetSelection();

        const auto& children = scene.GetChildren(entity);
        const bool hasVisibleChildren = std::any_of(children.begin(), children.end(),
            [&](entt::entity child) { return child != scene.GetMainCamera(); });

        const bool isRoot = entity == scene.GetRootEntity();
        const bool isSelected = selection.IsSelected(entity);

        ImGuiTreeNodeFlags flags = ImGuiTreeNodeFlags_OpenOnArrow | ImGuiTreeNodeFlags_SpanAvailWidth;
        if (isSelected)
            flags |= ImGuiTreeNodeFlags_Selected;
        if (isRoot)
            flags |= ImGuiTreeNodeFlags_DefaultOpen;
        if (!hasVisibleChildren)
            flags |= ImGuiTreeNodeFlags_Leaf | ImGuiTreeNodeFlags_NoTreePushOnOpen;

        const void* nodeId = reinterpret_cast<void*>(static_cast<uintptr_t>(entt::to_integral(entity)));
        const bool opened = ImGui::TreeNodeEx(nodeId, flags, "%s", GetEntityLabel(scene, entity));

        if (ImGui::IsItemHovered() && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) {
            ctx.FocusEntity(entity);
        } else if (ImGui::IsItemClicked() && !ImGui::IsItemToggledOpen()) {
            if (ImGui::GetIO().KeyShift)
                selection.AddSelected(entity);
            else if (!isSelected)
                // Keep multi-selection when re-clicking a selected entity so drag & drop moves the group.
                selection.SetSelected(entity);
        }

        // Click (no drag) on one item of a multi-selection: select only that item.
        if (isSelected
            && !ImGui::GetIO().KeyShift
            && selection.GetEntities().size() > 1
            && ImGui::IsItemHovered()
            && ImGui::IsMouseReleased(ImGuiMouseButton_Left)
            && !m_DragActive) {
            selection.SetSelected(entity);
        }

        if (IsDraggable(scene, entity) && ImGui::BeginDragDropSource()) {
            m_DragActive = true;
            const std::vector<entt::entity> dragEntities = CollectDragEntities(scene, entity, selection);
            if (!dragEntities.empty()) {
                ImGui::SetDragDropPayload(kHierarchyPayload, dragEntities.data(), dragEntities.size() * sizeof(entt::entity));
                if (dragEntities.size() == 1)
                    ImGui::TextUnformatted(GetEntityLabel(scene, dragEntities.front()));
                else
                    ImGui::Text("%zu entities", dragEntities.size());
            }
            ImGui::EndDragDropSource();
        }

        if (ImGui::BeginDragDropTarget()) {
            if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload(kHierarchyPayload)) {
                const auto* entities = static_cast<const entt::entity*>(payload->Data);
                const std::size_t count = static_cast<std::size_t>(payload->DataSize) / sizeof(entt::entity);
                ParentDraggedEntities(scene, entity, std::span<const entt::entity>(entities, count));
            }
            ImGui::EndDragDropTarget();
        }

        if (opened && hasVisibleChildren) {
            // Copy: drag & drop above may reparent entities while iterating.
            const std::vector<entt::entity> childrenCopy = children;
            for (entt::entity child : childrenCopy)
                DrawEntityNode(ctx, child);
            ImGui::TreePop();
        }
    }

    void HierarchyPanel::OnImGuiRender(EditorContext& ctx) {
        if (!IsOpen())
            return;

        if (ImGui::Begin(GetName().c_str(), GetOpenFlag())) {
            const entt::entity root = ctx.GetScene().GetRootEntity();
            if (root != entt::null)
                DrawEntityNode(ctx, root);

            if (ImGui::IsWindowHovered()
                && ImGui::IsMouseClicked(ImGuiMouseButton_Left)
                && !ImGui::IsAnyItemHovered()) {
                ctx.GetSelection().Clear();
            }
        }

        if (!ImGui::IsMouseDown(ImGuiMouseButton_Left))
            m_DragActive = false;

        ImGui::End();
    }

} // namespace Nova::Editor::UI::Panels