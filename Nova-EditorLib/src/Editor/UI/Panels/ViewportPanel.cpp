#include "Editor/UI/Panels/ViewportPanel.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#define GLM_ENABLE_EXPERIMENTAL
#include <glm/gtx/quaternion.hpp>

#include "imgui_internal.h"
#include "ImGuizmo.h"

#include "Editor/EditorContext.h"
#include "Math/ShadowMapDesc.h"
#include "Math/Transform.h"
#include "Scene/Components/TransformComponent.h"

namespace Nova::Editor::UI::Panels {

    using Core::Renderer::RenderDebugMode;
    using Core::Scene::Components::TransformComponent;

    namespace {

        ImGuizmo::OPERATION ToImGuizmoOperation(GizmoOperation operation) {
            switch (operation) {
                case GizmoOperation::Rotate:    return ImGuizmo::ROTATE;
                case GizmoOperation::Scale:     return ImGuizmo::SCALE;
                case GizmoOperation::Universal: return ImGuizmo::UNIVERSAL;
                case GizmoOperation::Translate:
                default:                        return ImGuizmo::TRANSLATE;
            }
        }

        ImGuizmo::MODE ToImGuizmoMode(const EditorGizmoState& gizmo) {
            // ImGuizmo scale is local-only; keep the world toggle but force LOCAL for scale.
            if (gizmo.m_Operation == GizmoOperation::Scale)
                return ImGuizmo::LOCAL;
            return gizmo.m_Space == GizmoSpace::World ? ImGuizmo::WORLD : ImGuizmo::LOCAL;
        }

        template<typename T>
        void DrawToggleButton(const char* label, T& current, T value) {
            const bool selected = current == value;
            if (selected)
                ImGui::PushStyleColor(ImGuiCol_Button, ImGui::GetStyleColorVec4(ImGuiCol_ButtonActive));
            if (ImGui::Button(label))
                current = value;
            if (selected)
                ImGui::PopStyleColor();
        }

        void TextRightAligned(const char* text, float y, float contentMaxX, float pad) {
            ImGui::SetCursorPos(ImVec2(contentMaxX - ImGui::CalcTextSize(text).x - pad, y));
            ImGui::TextUnformatted(text);
        }

    } // namespace

    void ViewportPanel::OnImGuiRender(EditorContext& ctx) {
        if (!IsOpen())
            return;

        const ImGuiWindowFlags flags = ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
        if (!ImGui::Begin(GetName().c_str(), GetOpenFlag(), flags)) {
            ctx.GetViewport().m_Hovered = false;
            ImGui::End();
            return;
        }

        DrawToolbar(ctx);

        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, 0.0f));
        ImGui::BeginChild("##Viewport", ImVec2(0.0f, 0.0f), true, flags);

        // Camera input is restricted to this area.
        ctx.GetViewport().m_Hovered = ImGui::IsWindowHovered();

        const ImVec2 size = ImGui::GetContentRegionAvail();
        if (size.x > 0.0f && size.y > 0.0f)
            ctx.RequestViewportResize(size.x, size.y);

        auto* renderer = ctx.GetRenderer();
        void* textureId = renderer ? renderer->GetTextureImGuiID(ctx.GetSceneRenderer().GetSceneColor()) : nullptr;
        if (textureId) {
            ImGui::Image(textureId, size, ImVec2(0, 0), ImVec2(1, 1));
            const ImVec2 min = ImGui::GetItemRectMin();
            const ImVec2 max = ImGui::GetItemRectMax();
            const ImVec2 viewportSize(max.x - min.x, max.y - min.y);
            const bool imageHovered = ImGui::IsItemHovered();

            const bool editing = !ctx.IsPlaying();
            const bool gizmoActive = editing && DrawTransformGizmo(ctx, min, viewportSize);
            const bool viewCubeActive = editing && DrawViewCube(ctx, min, max);

            // Draw overlay before picking so IsAnyItemHovered/Active covers its controls.
            DrawSettingsOverlay(ctx);
            DrawStatsOverlay(ctx);

            if (imageHovered && viewportSize.x > 1e-3f && viewportSize.y > 1e-3f) {
                const ImVec2 mouse = ImGui::GetMousePos();
                const float u = (mouse.x - min.x) / viewportSize.x;
                const float v = (mouse.y - min.y) / viewportSize.y;
                ctx.GetViewport().m_CursorUV = { u, v };
                if (editing)
                    HandleViewportClicks(ctx, u, v, gizmoActive, viewCubeActive);
            }
        } else {
            ImGui::TextUnformatted("Framebuffer not ready.");
            DrawSettingsOverlay(ctx);
        }

        ImGui::EndChild();
        ImGui::PopStyleVar();
        ImGui::End();
    }

    void ViewportPanel::HandleViewportClicks(EditorContext& ctx, float u, float v, bool gizmoActive, bool viewCubeActive) {
        // Left-click: select. Double-click: focus (orbit camera on the object AABB).
        // Skip picking when overlay widgets (or the gizmo) own the click, otherwise a miss
        // clears the selection. Double-click focus ignores the transform gizmo: IsOver and even a
        // same-frame IsUsing from the second click would otherwise steal it.
        EditorGizmoState& gizmo = ctx.GetGizmo();
        const bool overlayBusy = ImGui::IsAnyItemHovered() || ImGui::IsAnyItemActive();
        const bool blockPick = gizmoActive || viewCubeActive || overlayBusy || gizmo.m_BlockViewportPick;
        const bool blockFocus = viewCubeActive || overlayBusy;

        if (ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left) && !blockFocus) {
            gizmo.m_BlockViewportPick = false;
            ctx.FocusAtViewportUV(u, v);
        } else if (ImGui::IsMouseClicked(ImGuiMouseButton_Left)) {
            if (blockPick)
                gizmo.m_BlockViewportPick = false;
            else if (!ctx.GetSelection().HasFocus())
                ctx.PickAtViewportUV(u, v, ImGui::IsKeyDown(ImGuiKey_LeftShift));
        } else if (gizmo.m_BlockViewportPick && !ImGui::IsMouseDown(ImGuiMouseButton_Left)) {
            gizmo.m_BlockViewportPick = false;
        }
    }

    void ViewportPanel::DrawToolbar(EditorContext& ctx) {
        constexpr float kBarHeight = 34.0f;
        ImGui::BeginChild("##ViewportToolbar", ImVec2(0.0f, kBarHeight), true,
            ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse);

        const ImVec2 iconSize(18.0f, 18.0f);
        ImGui::PushStyleVar(ImGuiStyleVar_FramePadding, ImVec2(6.0f, 4.0f));
        ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.0f, 0.0f, 0.0f, 0.0f));
        ImGui::PushStyleColor(ImGuiCol_ButtonHovered, ImVec4(1.0f, 1.0f, 1.0f, 0.10f));
        ImGui::PushStyleColor(ImGuiCol_ButtonActive, ImVec4(1.0f, 1.0f, 1.0f, 0.20f));

        const bool playing = ctx.IsPlaying();
        void* icon = ctx.GetIconImGuiID(playing ? EditorIcon::Stop : EditorIcon::Play);
        const char* id = playing ? "##Stop" : "##Play";
        const bool clicked = icon
            ? ImGui::ImageButton(id, icon, iconSize)
            : ImGui::Button(playing ? "Stop" : "Play");
        if (clicked) {
            if (playing)
                ctx.RequestStop();
            else
                ctx.RequestPlay();
        }

        ImGui::PopStyleColor(3);
        ImGui::PopStyleVar();
        ImGui::EndChild();
    }

    bool ViewportPanel::DrawViewCube(EditorContext& ctx, const ImVec2& viewportMin, const ImVec2& viewportMax) {
        Core::Math::Camera& camera = ctx.GetEditorCamera();

        constexpr float kCubeSize = 100.0f;
        constexpr float kPad = 10.0f;
        const ImVec2 cubePos(viewportMax.x - kCubeSize - kPad, viewportMin.y + kPad);
        const ImVec2 cubeSize(kCubeSize, kCubeSize);

        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(viewportMin.x, viewportMin.y, viewportMax.x - viewportMin.x, viewportMax.y - viewportMin.y);

        glm::mat4 view = camera.GetViewMatrix();
        const float distance = std::max(glm::length(camera.m_LookFrom - camera.m_LookAt), 0.2f);
        ImGuizmo::ViewManipulate(glm::value_ptr(view), distance, cubePos, cubeSize, 0x10101010);

        if (ImGuizmo::IsUsingViewManipulate()) {
            const glm::mat4 invView = glm::inverse(view);
            const glm::vec3 eye = glm::vec3(invView[3]);
            const glm::vec3 forward = -glm::normalize(glm::vec3(invView[2]));
            camera.m_LookFrom = eye;
            camera.m_LookAt = eye + forward * distance;
            camera.m_Up = glm::normalize(glm::vec3(invView[1]));
            ctx.SyncCameraControllerFromCamera();
        }

        return ImGuizmo::IsUsingViewManipulate() || ImGuizmo::IsViewManipulateHovered();
    }

    bool ViewportPanel::DrawTransformGizmo(EditorContext& ctx, const ImVec2& viewportMin, const ImVec2& viewportSize) {
        const entt::entity selectedEntity = ctx.GetSelection().GetSelected();
        if (selectedEntity == entt::null)
            return false;

        auto& scene = ctx.GetScene();
        auto& registry = scene.GetRegistry();
        if (!registry.valid(selectedEntity) || !registry.all_of<TransformComponent>(selectedEntity))
            return false;

        const Core::Math::Camera& camera = ctx.GetEditorCamera();
        EditorGizmoState& gizmo = ctx.GetGizmo();

        ImGuizmo::SetOrthographic(!camera.m_IsPerspective);
        ImGuizmo::SetDrawlist();
        ImGuizmo::SetRect(viewportMin.x, viewportMin.y, viewportSize.x, viewportSize.y);

        if (!m_DragActive)
            m_DragMatrix = scene.GetWorldTransform(selectedEntity);

        glm::mat4 view = camera.GetViewMatrix();
        glm::mat4 projection = camera.GetProjectionMatrix();
        // ImGuizmo expects OpenGL clip space (+Y up): undo the Vulkan Y-flip of Camera.
        projection[1][1] *= -1.0f;

        // Double-click is reserved for object focus; don't let the handle steal it
        // as a one-frame transform drag.
        const bool doubleClickFocus = ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left);
        if (doubleClickFocus)
            ImGuizmo::Enable(false);

        const bool changed = ImGuizmo::Manipulate(
            glm::value_ptr(view),
            glm::value_ptr(projection),
            ToImGuizmoOperation(gizmo.m_Operation),
            ToImGuizmoMode(gizmo),
            glm::value_ptr(m_DragMatrix));

        if (doubleClickFocus)
            ImGuizmo::Enable(true);

        const bool isUsing = !doubleClickFocus && ImGuizmo::IsUsing();
        ctx.SetGizmoDragging(isUsing);

        if (isUsing && !m_DragActive) {
            m_DragActive = true;
            m_DragStarts.clear();
            for (entt::entity entity : ctx.GetSelection().GetEntities()) {
                if (!registry.valid(entity) || !registry.all_of<TransformComponent>(entity))
                    continue;
                DragStartPose& start = m_DragStarts.emplace_back();
                start.m_Entity = entity;
                Core::Math::DecomposeMatrixToTRS(scene.GetWorldTransform(entity), start.m_Translation, start.m_Rotation, start.m_Scale);
            }
        }

        if (changed) {
            glm::vec3 translation{};
            glm::quat rotation{ 1.0f, 0.0f, 0.0f, 0.0f };
            glm::vec3 scale{ 1.0f };
            Core::Math::DecomposeMatrixToTRS(m_DragMatrix, translation, rotation, scale);
            scene.SetWorldTransform(selectedEntity, m_DragMatrix);

            // Propagate the primary entity's world-space TRS delta to the rest of the selection.
            const auto primary = std::find_if(m_DragStarts.begin(), m_DragStarts.end(),
                [&](const DragStartPose& start) { return start.m_Entity == selectedEntity; });
            if (m_DragActive && m_DragStarts.size() > 1 && primary != m_DragStarts.end()) {
                const glm::vec3 deltaTranslation = translation - primary->m_Translation;
                const glm::quat deltaRotation = rotation * glm::inverse(primary->m_Rotation);
                const glm::vec3 scaleRatio = scale / glm::max(glm::abs(primary->m_Scale), glm::vec3(1e-6f));

                for (const DragStartPose& start : m_DragStarts) {
                    if (start.m_Entity == selectedEntity || !registry.valid(start.m_Entity)
                        || !registry.all_of<TransformComponent>(start.m_Entity))
                        continue;

                    const glm::quat otherRotation = glm::normalize(deltaRotation * start.m_Rotation);
                    const glm::mat4 otherWorld =
                        glm::translate(glm::mat4(1.0f), start.m_Translation + deltaTranslation)
                        * glm::toMat4(otherRotation)
                        * glm::scale(glm::mat4(1.0f), start.m_Scale * scaleRatio);
                    scene.SetWorldTransform(start.m_Entity, otherWorld);
                }
            }
        }

        if (!isUsing) {
            m_DragActive = false;
            m_DragStarts.clear();
        }

        // Block picking while hovering or dragging the gizmo.
        return isUsing || ImGuizmo::IsOver();
    }

    void ViewportPanel::DrawSettingsOverlay(EditorContext& ctx) {
        ImGui::SetCursorPos(ImVec2(8.0f, 8.0f));

        auto& sceneRenderer = ctx.GetSceneRenderer();
        auto& extension = ctx.GetRenderExtension();

        int mode = static_cast<int>(sceneRenderer.GetRenderDebugMode());
        ImGui::SetNextItemWidth(150.0f);
        if (ImGui::BeginCombo("##RenderMode", Core::Renderer::ToString(sceneRenderer.GetRenderDebugMode()))) {
            for (int i = 0; i < static_cast<int>(RenderDebugMode::Count); ++i) {
                const auto candidate = static_cast<RenderDebugMode>(i);
                if (ImGui::Selectable(Core::Renderer::ToString(candidate), i == mode)) {
                    sceneRenderer.SetRenderDebugMode(candidate);
                    if (candidate == RenderDebugMode::Depth)
                        extension.SetShowGrid(false);
                }
            }
            ImGui::EndCombo();
        }

        ImGui::SameLine();
        bool showAABB = sceneRenderer.IsAABBVisible();
        if (ImGui::Checkbox("Show AABB", &showAABB))
            sceneRenderer.SetShowAABB(showAABB);

        auto& shadows = ctx.GetScene().GetShadowMaps();
        ImGui::SameLine();
        ImGui::SetNextItemWidth(110.0f);
        const char* techniqueLabel = shadows.UsesRayTracing() ? "Shadows RT" : "Shadows Raster";
        if (ImGui::BeginCombo("##ShadowTechnique", techniqueLabel)) {
            if (ImGui::Selectable("Raster", shadows.m_Technique == Core::Math::ShadowTechnique::Raster))
                shadows.m_Technique = Core::Math::ShadowTechnique::Raster;
            if (ImGui::Selectable("Ray Traced", shadows.m_Technique == Core::Math::ShadowTechnique::RayTraced))
                shadows.m_Technique = Core::Math::ShadowTechnique::RayTraced;
            ImGui::EndCombo();
        }
        if (shadows.UsesRasterMaps()) {
            ImGui::SameLine();
            ImGui::SetNextItemWidth(90.0f);
            const char* storageLabel = shadows.UsesArray() ? "Array" : "Atlas";
            if (ImGui::BeginCombo("##ShadowStorage", storageLabel)) {
                if (ImGui::Selectable("Atlas", shadows.m_Storage == Core::Math::ShadowStorage::Atlas))
                    shadows.m_Storage = Core::Math::ShadowStorage::Atlas;
                if (ImGui::Selectable("Array", shadows.m_Storage == Core::Math::ShadowStorage::Array))
                    shadows.m_Storage = Core::Math::ShadowStorage::Array;
                ImGui::EndCombo();
            }
        }

        if (ctx.IsPlaying())
            return;

        ImGui::SameLine();
        const bool depthMode = sceneRenderer.GetRenderDebugMode() == RenderDebugMode::Depth;
        bool showGrid = extension.IsGridVisible();
        ImGui::BeginDisabled(depthMode);
        if (ImGui::Checkbox("Show Grid", &showGrid))
            extension.SetShowGrid(showGrid);
        ImGui::EndDisabled();

        EditorGizmoState& gizmo = ctx.GetGizmo();
        ImGui::SameLine();
        DrawToggleButton("T", gizmo.m_Operation, GizmoOperation::Translate);
        ImGui::SameLine();
        DrawToggleButton("R", gizmo.m_Operation, GizmoOperation::Rotate);
        ImGui::SameLine();
        DrawToggleButton("S", gizmo.m_Operation, GizmoOperation::Scale);
        ImGui::SameLine();
        DrawToggleButton("U", gizmo.m_Operation, GizmoOperation::Universal);

        ImGui::SameLine();
        ImGui::BeginDisabled(gizmo.m_Operation == GizmoOperation::Scale);
        DrawToggleButton("Local", gizmo.m_Space, GizmoSpace::Local);
        ImGui::SameLine();
        DrawToggleButton("World", gizmo.m_Space, GizmoSpace::World);
        ImGui::EndDisabled();
    }

    void ViewportPanel::DrawStatsOverlay(EditorContext& ctx) {
        constexpr float kPad = 8.0f;
        const float contentMaxX = ImGui::GetWindowContentRegionMax().x;
        const float lineH = ImGui::GetTextLineHeightWithSpacing();

        const float dt = ctx.GetDeltaTime();
        char fpsText[32];
        char msText[32];
        std::snprintf(fpsText, sizeof(fpsText), "%.1f FPS", dt > 0.0f ? 1.0f / dt : 0.0f);
        std::snprintf(msText, sizeof(msText), "%.2f ms", dt * 1000.0f);

        float y = kPad;
        TextRightAligned(fpsText, y, contentMaxX, kPad);
        y += lineH;
        TextRightAligned(msText, y, contentMaxX, kPad);
        y += lineH;

        const EditorSelection& selection = ctx.GetSelection();
        if (ctx.IsPlaying() || !selection.HasFocus())
            return;

        const FocusInfo& focus = selection.GetFocusInfo();
        char lines[5][128];
        std::snprintf(lines[0], sizeof(lines[0]), "Focus: %s", focus.m_Name.c_str());
        std::snprintf(lines[1], sizeof(lines[1]), "Center: %.2f, %.2f, %.2f",
            focus.m_AabbCenter.x, focus.m_AabbCenter.y, focus.m_AabbCenter.z);
        std::snprintf(lines[2], sizeof(lines[2]), "Size: %.2f, %.2f, %.2f",
            focus.m_AabbExtents.x * 2.0f, focus.m_AabbExtents.y * 2.0f, focus.m_AabbExtents.z * 2.0f);
        std::snprintf(lines[3], sizeof(lines[3]), "Triangles: %u", focus.m_TriangleCount);
        std::snprintf(lines[4], sizeof(lines[4]), "Press ESC to quit focus mode");

        for (const char* line : lines) {
            TextRightAligned(line, y, contentMaxX, kPad);
            y += lineH;
        }
    }

} // namespace Nova::Editor::UI::Panels