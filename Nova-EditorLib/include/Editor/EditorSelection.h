#ifndef NOVA_EDITOR_EDITORSELECTION_H
#define NOVA_EDITOR_EDITORSELECTION_H

#include <cstdint>
#include <string>
#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>

#include "Math/Camera.h"
#include "Scene/Scene.h"

namespace Nova::Editor {

    struct FocusInfo {
        entt::entity m_Entity{ entt::null };
        std::string m_Name;
        glm::vec3 m_AabbCenter{ 0.0f };
        glm::vec3 m_AabbExtents{ 0.0f };
        uint32_t m_TriangleCount = 0;
    };

    /** Ordered set of selected entities (first = primary) plus the optional focused entity. */
    class EditorSelection {
    public:
        void SetSelected(entt::entity entity);
        void AddSelected(entt::entity entity);
        void Clear();
        bool IsSelected(entt::entity entity) const;

        entt::entity GetSelected() const { return m_Entities.empty() ? entt::null : m_Entities.front(); }
        const std::vector<entt::entity>& GetEntities() const { return m_Entities; }
        bool Empty() const { return m_Entities.empty(); }

        /** Drop entities that no longer exist in `scene`. */
        void RemoveInvalid(const Core::Scene::Scene& scene);

        entt::entity GetFocused() const { return m_FocusInfo.m_Entity; }
        bool HasFocus() const { return m_FocusInfo.m_Entity != entt::null; }
        const FocusInfo& GetFocusInfo() const { return m_FocusInfo; }

        void ClearFocus();
        /** Focus `info.m_Entity` and make it the only selected entity. */
        void SetFocused(const FocusInfo& info);

        /** Viewport picking: UV in [0,1], (0,0) = top-left of the rendered image. A miss clears unless adding. */
        void PickAtViewportUV(const Core::Scene::Scene& scene, const Core::Math::Camera& camera, float u, float v, bool addToSelection = false);

    private:
        std::vector<entt::entity> m_Entities;
        FocusInfo m_FocusInfo;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORSELECTION_H
