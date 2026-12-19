#ifndef EDITORSCENES_H
#define EDITORSCENES_H
#include <memory>
#include <string>

#include "Scene/Scene.h"

namespace Nova::Editor {

    /** Minimal playable scene for new scenes / projects: camera, sun, ground and a cube. */
    std::unique_ptr<Core::Scene::Scene> CreateStarterScene(const std::string& name);

    /** Demo scene: engine primitives, two `Samples://` meshes, a directional and a spot light. */
    std::unique_ptr<Core::Scene::Scene> CreateDefaultScene();

    /** `objectCount` random primitives on a large ground plane. */
    std::unique_ptr<Core::Scene::Scene> CreateStressTestScene(int objectCount = 300);

} // namespace Nova::Editor

#endif // EDITORSCENES_H