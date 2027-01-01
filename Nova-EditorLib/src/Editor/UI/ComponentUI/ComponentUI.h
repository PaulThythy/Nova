#ifndef COMPONENTUI_H
#define COMPONENTUI_H
#include <entt/entt.hpp>

#include "Math/ShadowMapDesc.h"

namespace Nova::Editor::UI::ComponentUI {

    /** Each draws a collapsible inspector section; no-op when the entity lacks the component. */
    void DrawTransformComponent(entt::registry& registry, entt::entity entity);
    
    void DrawLightComponent(entt::registry& registry, entt::entity entity, Core::Math::ShadowRendererDesc& shadows);

    void DrawMeshRendererComponent(entt::registry& registry, entt::entity entity);

} // namespace Nova::Editor::UI::ComponentUI

#endif // COMPONENTUI_H