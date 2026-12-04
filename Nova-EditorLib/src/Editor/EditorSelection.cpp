#include "Editor/EditorSelection.h"

#include <algorithm>

#include "Scene/SceneQueries.h"

namespace Nova::Editor {

    void EditorSelection::SetSelected(entt::entity entity) {
        m_Entities.clear();
        if (entity != entt::null)
            m_Entities.push_back(entity);
    }

    void EditorSelection::AddSelected(entt::entity entity) {
        if (entity == entt::null || IsSelected(entity))
            return;
        m_Entities.push_back(entity);
    }

    void EditorSelection::Clear() {
        m_Entities.clear();
        ClearFocus();
    }

    bool EditorSelection::IsSelected(entt::entity entity) const {
        return std::find(m_Entities.begin(), m_Entities.end(), entity) != m_Entities.end();
    }

    void EditorSelection::RemoveInvalid(const Core::Scene::Scene& scene) {
        const auto& registry = scene.GetRegistry();
        std::erase_if(m_Entities, [&](entt::entity entity) { return !registry.valid(entity); });
        if (HasFocus() && !registry.valid(m_FocusInfo.m_Entity))
            ClearFocus();
    }

    void EditorSelection::ClearFocus() {
        m_FocusInfo = {};
    }

    void EditorSelection::SetFocused(const FocusInfo& info) {
        m_FocusInfo = info;
        SetSelected(info.m_Entity);
    }

    void EditorSelection::PickAtViewportUV(const Core::Scene::Scene& scene, const Core::Math::Camera& camera, float u, float v, bool addToSelection) {
        ClearFocus();

        const entt::entity hit = Core::Scene::PickEntity(scene, camera, u, v);
        if (hit == entt::null) {
            if (!addToSelection)
                Clear();
            return;
        }

        if (addToSelection)
            AddSelected(hit);
        else
            SetSelected(hit);
    }

} // namespace Nova::Editor
