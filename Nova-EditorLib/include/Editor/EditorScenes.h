#ifndef NOVA_EDITOR_EDITORSCENES_H
#define NOVA_EDITOR_EDITORSCENES_H

#include <memory>

#include "Scene/Scene.h"

namespace Nova::Editor {

    /** Demo scene: engine primitives, two `Samples://` meshes, a directional and a spot light. */
    std::unique_ptr<Core::Scene::Scene> CreateDefaultScene();

    /** `objectCount` random primitives on a large ground plane. */
    std::unique_ptr<Core::Scene::Scene> CreateStressTestScene(int objectCount = 300);

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORSCENES_H
