#ifndef NOVA_EDITOR_PANELS_VIEWPORTPANEL_H
#define NOVA_EDITOR_PANELS_VIEWPORTPANEL_H

#include <vector>

#include <entt/entt.hpp>
#include <glm/glm.hpp>
#include <glm/gtc/quaternion.hpp>

#include "imgui.h"

#include "Editor/Panels/EditorPanel.h"

namespace Nova::Editor {

    /** Scene view: rendered image, Play/Stop toolbar, render settings overlay, gizmos, picking. */
    class ViewportPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Viewport";

        ViewportPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;

    private:
        struct DragStartPose {
            entt::entity m_Entity{ entt::null };
            glm::vec3 m_Translation{ 0.0f };
            glm::quat m_Rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
            glm::vec3 m_Scale{ 1.0f };
        };

        void DrawToolbar(EditorContext& ctx);
        void DrawSettingsOverlay(EditorContext& ctx);
        void DrawStatsOverlay(EditorContext& ctx);
        bool DrawViewCube(EditorContext& ctx, const ImVec2& viewportMin, const ImVec2& viewportMax);
        bool DrawTransformGizmo(EditorContext& ctx, const ImVec2& viewportMin, const ImVec2& viewportSize);
        void HandleViewportClicks(EditorContext& ctx, float u, float v, bool gizmoActive, bool viewCubeActive);

        bool m_DragActive = false;
        std::vector<DragStartPose> m_DragStarts;
        // Stable matrix during a drag so the gizmo never rebuilds from Euler angles mid-gesture.
        glm::mat4 m_DragMatrix{ 1.0f };
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_PANELS_VIEWPORTPANEL_H
