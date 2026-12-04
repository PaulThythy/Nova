#ifndef NOVA_EDITOR_PANELS_HIERARCHYPANEL_H
#define NOVA_EDITOR_PANELS_HIERARCHYPANEL_H

#include <span>
#include <vector>

#include <entt/entt.hpp>

#include "Editor/Panels/EditorPanel.h"

namespace Nova::Core::Scene {
    class Scene;
}

namespace Nova::Editor {

    class EditorSelection;

    /** Scene tree with selection, double-click focus and drag & drop reparenting. */
    class HierarchyPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Hierarchy";

        HierarchyPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;

    private:
        void DrawEntityNode(EditorContext& ctx, entt::entity entity);

        static bool IsDraggable(const Core::Scene::Scene& scene, entt::entity entity);
        static std::vector<entt::entity> CollectDragEntities(const Core::Scene::Scene& scene, entt::entity entity, const EditorSelection& selection);
        static void ParentDraggedEntities(Core::Scene::Scene& scene, entt::entity newParent, std::span<const entt::entity> dragged);

        // True once a drag has started; reset when the mouse button is released.
        bool m_DragActive = false;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_PANELS_HIERARCHYPANEL_H
