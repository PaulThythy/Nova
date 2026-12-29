#include "Editor/UI/ComponentUI/ComponentUI.h"

#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"

#include "Math/Light.h"
#include "Scene/Components/LightComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/Components/MeshRendererComponent.h"

namespace Nova::Editor::UI::ComponentUI {

    using Core::Math::Light;
    using Core::Math::LightType;
    using Core::Scene::Components::LightComponent;
    using Core::Scene::Components::TransformComponent;

    namespace {

        constexpr float kAxisBarWidth = 3.0f;
        constexpr float kTransformLabelWidth = 90.0f;
        constexpr float kLightLabelWidth = 120.0f;
        constexpr float kMaterialLabelWidth = 120.0f;

        bool DrawAxisDragFloat(const char* id, float* value, const ImVec4& color, float width, float speed, const char* format) {
            ImGui::PushID(id);

            const ImVec2 pos = ImGui::GetCursorScreenPos();
            const float height = ImGui::GetFrameHeight();
            ImGui::GetWindowDrawList()->AddRectFilled(
                pos, ImVec2(pos.x + kAxisBarWidth, pos.y + height), ImGui::ColorConvertFloat4ToU32(color));

            ImGui::Dummy(ImVec2(kAxisBarWidth, height));
            ImGui::SameLine(0.0f, 0.0f);

            ImGui::PushItemWidth(width - kAxisBarWidth);
            const bool changed = ImGui::DragFloat("##v", value, speed, 0.0f, 0.0f, format);
            ImGui::PopItemWidth();

            ImGui::PopID();
            return changed;
        }

        bool DrawVec3Row(const char* label, const char* id, glm::vec3& values, float speed, const char* format) {
            ImGui::PushID(id);

            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine(kTransformLabelWidth);

            const float avail = ImGui::GetContentRegionAvail().x;
            const float spacing = ImGui::GetStyle().ItemSpacing.x;
            const float inputW = (avail - 2.0f * spacing) / 3.0f;

            bool changed = false;
            changed |= DrawAxisDragFloat("x", &values.x, ImVec4(0.75f, 0.15f, 0.15f, 1.0f), inputW, speed, format);
            ImGui::SameLine();
            changed |= DrawAxisDragFloat("y", &values.y, ImVec4(0.20f, 0.60f, 0.20f, 1.0f), inputW, speed, format);
            ImGui::SameLine();
            changed |= DrawAxisDragFloat("z", &values.z, ImVec4(0.20f, 0.35f, 0.85f, 1.0f), inputW, speed, format);

            ImGui::PopID();
            return changed;
        }

        void BeginLightRow(const char* label) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine(kLightLabelWidth);
            ImGui::SetNextItemWidth(-1.0f);
        }

        void DrawLightDragFloat(const char* label, const char* id, float* value, float speed, float minV, float maxV, const char* format) {
            BeginLightRow(label);
            ImGui::DragFloat(id, value, speed, minV, maxV, format);
        }

        void BeginMaterialRow(const char* label) {
            ImGui::AlignTextToFramePadding();
            ImGui::TextUnformatted(label);
            ImGui::SameLine(kMaterialLabelWidth);
            ImGui::SetNextItemWidth(-1.0f);
        }

        void DrawMaterialDragFloat(const char* label, float& value) {
            ImGui::PushID(label);
            BeginMaterialRow(label);
            ImGui::DragFloat("##value", &value, 0.01f, 0.0f, 0.0f, "%.3f");
            ImGui::PopID();
        }

        void DrawMaterialDragFloat3(const char* label, glm::vec3& value) {
            ImGui::PushID(label);
            BeginMaterialRow(label);
            ImGui::DragFloat3("##value", glm::value_ptr(value), 0.01f, 0.0f, 0.0f, "%.3f");
            ImGui::PopID();
        }

        void DrawMaterialColor(const char* label, glm::vec3& value) {
            ImGui::PushID(label);
            BeginMaterialRow(label);
            ImGui::ColorEdit3("##value", glm::value_ptr(value), ImGuiColorEditFlags_NoLabel);
            ImGui::PopID();
        }

        void DrawMaterialCheckbox(const char* label, int& value) {
            ImGui::PushID(label);
            BeginMaterialRow(label);
            bool checked = value != 0;
            if (ImGui::Checkbox("##value", &checked))
                value = checked ? 1 : 0;
            ImGui::PopID();
        }

    } // namespace

    void DrawTransformComponent(entt::registry& registry, entt::entity entity) {
        auto* tc = registry.try_get<TransformComponent>(entity);
        if (!tc)
            return;

        if (!ImGui::CollapsingHeader("Transforms", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        DrawVec3Row("Translation", "translation", tc->m_Translation, 0.01f, "%.2f");

        // Stored in radians on the component; edited as degrees in the UI.
        glm::vec3 rotationDegrees = glm::degrees(tc->m_Rotation);
        if (DrawVec3Row("Rotation", "rotation", rotationDegrees, 1.0f, "%.2f°"))
            tc->m_Rotation = glm::radians(rotationDegrees);

        DrawVec3Row("Scale", "scale", tc->m_Scale, 0.01f, "%.2f");

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Mobility");
        ImGui::SameLine(kTransformLabelWidth);

        const float buttonW = ImGui::GetContentRegionAvail().x / 3.0f;

        // TODO add mobility behaviour
        ImGui::BeginDisabled();
        ImGui::Button("Static", ImVec2(buttonW, 0.0f));
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::Button("Stationary", ImVec2(buttonW, 0.0f));
        ImGui::SameLine(0.0f, 0.0f);
        ImGui::Button("Movable", ImVec2(buttonW, 0.0f));
        ImGui::EndDisabled();
    }

    void DrawLightComponent(entt::registry& registry, entt::entity entity) {
        auto* lc = registry.try_get<LightComponent>(entity);
        if (!lc || !lc->m_Light)
            return;

        if (!ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        Light& light = *lc->m_Light;

        static const char* kTypeNames[] = { "Directional", "Point", "Spot" };
        int typeIndex = std::clamp(static_cast<int>(light.m_Type), 0, 2);
        BeginLightRow("Type");
        if (ImGui::Combo("##LightType", &typeIndex, kTypeNames, IM_ARRAYSIZE(kTypeNames)))
            light.m_Type = static_cast<LightType>(typeIndex);

        BeginLightRow("Color");
        ImGui::ColorEdit3("##LightColor", glm::value_ptr(light.m_Color), ImGuiColorEditFlags_NoLabel);

        DrawLightDragFloat("Intensity", "##LightIntensity", &light.m_Intensity, 0.05f, 0.0f, 0.0f, "%.2f");
        light.m_Intensity = std::max(light.m_Intensity, 0.0f);

        ImGui::AlignTextToFramePadding();
        ImGui::TextUnformatted("Cast Shadows");
        ImGui::SameLine(kLightLabelWidth);
        ImGui::Checkbox("##LightShadow", &light.m_LightShadow);

        if (light.m_Type == LightType::Point || light.m_Type == LightType::Spot) {
            DrawLightDragFloat("Range", "##LightRange", &light.m_Range, 0.1f, 0.01f, 0.0f, "%.2f");
            light.m_Range = std::max(light.m_Range, 0.01f);
        }

        if (light.m_Type == LightType::Spot) {
            DrawLightDragFloat("Inner Cone", "##LightInnerCone", &light.m_InnerCone, 0.25f, 0.0f, 89.0f, "%.1f°");
            DrawLightDragFloat("Outer Cone", "##LightOuterCone", &light.m_OuterCone, 0.25f, 0.0f, 89.0f, "%.1f°");

            light.m_InnerCone = std::clamp(light.m_InnerCone, 0.0f, 89.0f);
            light.m_OuterCone = std::clamp(light.m_OuterCone, light.m_InnerCone, 89.0f);
        }

        if (light.m_LightShadow && (light.m_Type == LightType::Directional || light.m_Type == LightType::Spot)) {
            ImGui::Separator();
            ImGui::TextDisabled("Shadow Bias");
            DrawLightDragFloat("Constant", "##ShadowBiasConstant", &light.m_ShadowBiasConstant, 0.01f, 0.0f, 0.0f, "%.3f");
            DrawLightDragFloat("Slope", "##ShadowBiasSlope", &light.m_ShadowBiasSlope, 0.01f, 0.0f, 0.0f, "%.3f");
            DrawLightDragFloat("Normal", "##ShadowNormalBias", &light.m_ShadowNormalBias, 0.001f, 0.0f, 0.0f, "%.4f");
        }
    }

    void DrawMeshRendererComponent(entt::registry& registry, entt::entity entity) {
        auto* mrc = registry.try_get<Core::Scene::Components::MeshRendererComponent>(entity);
        if (!mrc)
            return;

        if (!ImGui::CollapsingHeader("Mesh Renderer", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        auto& material = mrc->m_Material;

        if (ImGui::TreeNodeEx("Surface", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Base", material.m_Base);
            DrawMaterialColor("Base Color", material.m_BaseColor);
            DrawMaterialDragFloat("Diffuse Roughness", material.m_DiffuseRoughness);
            DrawMaterialDragFloat("Metalness", material.m_Metalness);
            DrawMaterialColor("Metal Color", material.m_MetalColor);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Specular", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Specular);
            DrawMaterialColor("Color", material.m_SpecularColor);
            DrawMaterialDragFloat("Roughness", material.m_SpecularRoughness);
            DrawMaterialDragFloat("IOR", material.m_SpecularIOR);
            DrawMaterialDragFloat("Anisotropy", material.m_SpecularAnisotropy);
            DrawMaterialDragFloat("Rotation", material.m_SpecularRotation);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Transmission", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Transmission);
            DrawMaterialColor("Color", material.m_TransmissionColor);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Subsurface", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Subsurface);
            DrawMaterialColor("Color", material.m_SubsurfaceColor);
            DrawMaterialDragFloat3("Radius", material.m_SubsurfaceRadius);
            DrawMaterialDragFloat("Scale", material.m_SubsurfaceScale);
            DrawMaterialDragFloat("Anisotropy", material.m_SubsurfaceAnisotropy);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Sheen", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Sheen);
            DrawMaterialColor("Color", material.m_SheenColor);
            DrawMaterialDragFloat("Roughness", material.m_SheenRoughness);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Coat", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Coat);
            DrawMaterialColor("Color", material.m_CoatColor);
            DrawMaterialDragFloat("Roughness", material.m_CoatRoughness);
            DrawMaterialDragFloat("Anisotropy", material.m_CoatAnisotropy);
            DrawMaterialDragFloat("Rotation", material.m_CoatRotation);
            DrawMaterialDragFloat("IOR", material.m_CoatIOR);
            DrawMaterialDragFloat("Affect Color", material.m_CoatAffectColor);
            DrawMaterialDragFloat("Affect Roughness", material.m_CoatAffectRoughness);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Emission", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat("Amount", material.m_Emission);
            DrawMaterialColor("Color", material.m_EmissionColor);
            ImGui::TreePop();
        }

        if (ImGui::TreeNodeEx("Opacity", ImGuiTreeNodeFlags_DefaultOpen)) {
            DrawMaterialDragFloat3("Opacity", material.m_Opacity);
            DrawMaterialCheckbox("Thin Walled", material.m_ThinWalled);
            DrawMaterialCheckbox("Opaque", material.m_IsOpaque);
            ImGui::TreePop();
        }
    }

} // namespace Nova::Editor::UI::ComponentUI