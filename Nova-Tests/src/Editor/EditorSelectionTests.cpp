#include "Asset/AssetManager.h"
#include "Asset/Assets/MeshAsset.h"
#include "Editor/EditorSelection.h"
#include "Math/Camera.h"
#include "Scene/Components/MeshComponent.h"
#include "Scene/Components/MeshRendererComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/Scene.h"
#include "TestHelpers.h"

using namespace Nova::Core::Scene::Components;
using Nova::Core::Asset::AssetManager;
using Nova::Core::Asset::Assets::MeshAsset;
using Nova::Core::Asset::Assets::MeshAssetDesc;
using Nova::Core::Scene::Scene;

namespace {

    entt::entity AddPrimitive(Scene& scene, const char* name, const char* uri, const glm::vec3& position) {
        auto mesh = AssetManager::Get().Acquire<MeshAsset>(uri, MeshAssetDesc{ .m_AABBTreeDepth = 1 });
        REQUIRE(AssetManager::Get().Load(mesh));

        auto& registry = scene.GetRegistry();
        const entt::entity entity = scene.CreateEntity(name);
        registry.emplace<TransformComponent>(entity, position);
        registry.emplace<MeshRendererComponent>(entity, Nova::Core::Renderer::RHI::MaterialGPU{});
        registry.emplace<MeshComponent>(entity, mesh);
        return entity;
    }

    Nova::Core::Math::Camera FrontCamera() {
        return Nova::Core::Math::Camera({ 0.0f, 0.0f, 10.0f }, { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f },
            45.0f, 1.0f, 0.1f, 100.0f);
    }

} // namespace

TEST_SUITE("EditorSelection") {

    TEST_CASE("Select, add, pick and clear") {
        Scene scene("Test");
        const entt::entity cube = AddPrimitive(scene, "Cube", "Engine://Primitives/Cube", { 0.0f, 0.0f, 0.0f });
        const entt::entity other = scene.CreateEntity("Other");

        Nova::Editor::EditorSelection selection;
        selection.SetSelected(other);
        selection.AddSelected(cube);
        selection.AddSelected(cube);
        CHECK(selection.GetEntities().size() == 2);
        CHECK((selection.GetSelected() == other));

        // Shift-pick on empty space keeps the selection; a plain miss clears it.
        selection.PickAtViewportUV(scene, FrontCamera(), 0.0f, 0.0f, true);
        CHECK(selection.GetEntities().size() == 2);
        selection.PickAtViewportUV(scene, FrontCamera(), 0.0f, 0.0f);
        CHECK(selection.Empty());

        selection.PickAtViewportUV(scene, FrontCamera(), 0.5f, 0.5f);
        CHECK((selection.GetSelected() == cube));

        Nova::Editor::FocusInfo focus;
        focus.m_Entity = cube;
        selection.SetFocused(focus);
        CHECK(selection.HasFocus());
        CHECK(selection.GetEntities().size() == 1);

        scene.DestroyEntity(cube);
        selection.RemoveInvalid(scene);
        CHECK(selection.Empty());
        CHECK_FALSE(selection.HasFocus());
    }
}