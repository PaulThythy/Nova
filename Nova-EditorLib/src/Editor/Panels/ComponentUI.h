#ifndef COMPONENTUI_H
#define COMPONENTUI_H
#include <entt/entt.hpp>

namespace Nova::Editor::ComponentUI {

    /** Each draws a collapsible inspector section; no-op when the entity lacks the component. */
    void DrawTransformComponent(entt::registry& registry, entt::entity entity);
    void DrawLightComponent(entt::registry& registry, entt::entity entity);

} // namespace Nova::Editor::ComponentUI

#endif // COMPONENTUI_H