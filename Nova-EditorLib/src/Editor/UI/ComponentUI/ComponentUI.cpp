#include "Editor/UI/ComponentUI/ComponentUI.h"

#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/type_ptr.hpp>

#include "imgui.h"
#include "imgui_internal.h"

#include "Math/Light.h"
#include "Scene/Components/LightComponent.h"
#include "Scene/Components/TransformComponent.h"
#include "Scene/Components/MeshRendererComponent.h"

namespace Nova::Editor::UI::ComponentUI {

    using Core::Math::Light;
    using Core::Math::LightType;
    using Core::Math::ShadowFilter;
    using Core::Math::ShadowRendererDesc;
    using Core::Math::ShadowStorage;
    using Core::Math::ShadowTechnique;
    using Core::Scene::Components::LightComponent;
    using Core::Scene::Components::TransformComponent;

    namespace {

        constexpr float kAxisBarWidth = 3.0f;
        constexpr float kTransformLabelWidth = 90.0f;
        constexpr float kLightLabelWidth = 140.0f;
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

        void DrawLightSliderFloat(const char* label, const char* id, float* value, float minV, float maxV, const char* format) {
            BeginLightRow(label);
            ImGui::SliderFloat(id, value, minV, maxV, format);
        }

        void DrawLightSliderInt(const char* label, const char* id, int* value, int minV, int maxV) {
            BeginLightRow(label);
            ImGui::SliderInt(id, value, minV, maxV);
        }

        void DrawLightCheckbox(const char* label, const char* id, bool* value) {
            BeginLightRow(label);
            ImGui::Checkbox(id, value);
        }

        void DrawLightCombo(const char* label, const char* id, int* index, const char* const* items, int count) {
            BeginLightRow(label);
            ImGui::Combo(id, index, items, count);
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

        // Same separator-with-line look as ImGui::SeparatorText, with a disclosure triangle.
        bool BeginInspectorSection(const char* label) {
            ImGuiWindow* window = ImGui::GetCurrentWindow();
            if (window->SkipItems)
                return false;

            ImGui::PushID(label);

            ImGuiContext& g = *GImGui;
            const ImGuiStyle& style = g.Style;
            ImGuiStorage* storage = window->DC.StateStorage;
            const ImGuiID openId = window->GetID("##open");
            bool open = storage->GetBool(openId, true);

            const ImVec2 labelSize = ImGui::CalcTextSize(label, nullptr, true);
            const float arrowSize = g.FontSize;
            const ImVec2 padding = style.SeparatorTextPadding;
            const float thickness = style.SeparatorTextBorderSize;
            const ImVec2 pos = window->DC.CursorPos;
            const float rowHeight = ImMax(labelSize.y + padding.y * 2.0f, thickness);
            const ImRect bb(pos, ImVec2(window->WorkRect.Max.x, pos.y + rowHeight));
            const float textBaselineY = ImTrunc((bb.GetHeight() - labelSize.y) * style.SeparatorTextAlign.y + 0.99999f);

            ImGui::ItemSize(ImVec2(arrowSize + labelSize.x + padding.x, rowHeight), textBaselineY);

            const ImGuiID id = window->GetID("##header");
            if (!ImGui::ItemAdd(bb, id)) {
                ImGui::PopID();
                return open;
            }

            bool hovered = false;
            bool held = false;
            if (ImGui::ButtonBehavior(bb, id, &hovered, &held)) {
                open = !open;
                storage->SetBool(openId, open);
            }

            const ImU32 textCol = ImGui::GetColorU32(ImGuiCol_Text);
            const float textY = pos.y + textBaselineY;
            ImGui::RenderArrow(
                window->DrawList,
                ImVec2(pos.x, textY + g.FontSize * 0.15f),
                textCol,
                open ? ImGuiDir_Down : ImGuiDir_Right,
                0.70f);

            const float labelX = pos.x + ImMax(arrowSize, padding.x);
            window->DrawList->AddText(ImVec2(labelX, textY), textCol, label);

            const float sepsY = ImTrunc((bb.Min.y + bb.Max.y) * 0.5f + 0.99999f);
            const float sepX1 = labelX + labelSize.x + style.ItemSpacing.x;
            if (bb.Max.x > sepX1 && thickness > 0.0f) {
                window->DrawList->AddLine(
                    ImVec2(sepX1, sepsY),
                    ImVec2(bb.Max.x, sepsY),
                    ImGui::GetColorU32(ImGuiCol_Separator),
                    thickness);
            }

            ImGui::PopID();
            return open;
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

    void DrawLightComponent(entt::registry& registry, entt::entity entity, ShadowRendererDesc& shadows) {
        auto* lc = registry.try_get<LightComponent>(entity);
        if (!lc || !lc->m_Light)
            return;

        if (!ImGui::CollapsingHeader("Light", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        Light& light = *lc->m_Light;

        static const char* kTypeNames[] = { "Directional", "Point", "Spot" };
        int typeIndex = std::clamp(static_cast<int>(light.m_Type), 0, 2);
        DrawLightCombo("Type", "##LightType", &typeIndex, kTypeNames, IM_ARRAYSIZE(kTypeNames));
        light.m_Type = static_cast<LightType>(typeIndex);

        BeginLightRow("Color");
        ImGui::ColorEdit3("##LightColor", glm::value_ptr(light.m_Color), ImGuiColorEditFlags_NoLabel);

        DrawLightDragFloat("Intensity", "##LightIntensity", &light.m_Intensity, 0.05f, 0.0f, 0.0f, "%.2f");
        light.m_Intensity = std::max(light.m_Intensity, 0.0f);
        if (light.m_Type == LightType::Directional)
            ImGui::SetItemTooltip("Irradiance scale of the directional light.");
        else
            ImGui::SetItemTooltip("Intensity at 1 unit, then inverse-square falloff windowed by Range.");

        if (light.m_Type == LightType::Point || light.m_Type == LightType::Spot) {
            DrawLightDragFloat("Range", "##LightRange", &light.m_Range, 0.1f, 0.01f, 0.0f, "%.2f");
            light.m_Range = std::max(light.m_Range, 0.01f);
            ImGui::SetItemTooltip("Distance at which the light fades to black.");
        }

        if (light.m_Type == LightType::Spot) {
            DrawLightDragFloat("Inner Cone", "##LightInnerCone", &light.m_InnerCone, 0.25f, 0.0f, 85.0f, "%.1f°");
            DrawLightDragFloat("Outer Cone", "##LightOuterCone", &light.m_OuterCone, 0.25f, 0.0f, 85.0f, "%.1f°");
            light.m_InnerCone = std::clamp(light.m_InnerCone, 0.0f, 85.0f);
            light.m_OuterCone = std::clamp(light.m_OuterCone, light.m_InnerCone, 85.0f);
        }

        if (BeginInspectorSection("Shadows")) {
            static const char* kTechniqueNames[] = { "Raster", "Ray Traced" };
            int techniqueIndex = std::clamp(static_cast<int>(shadows.m_Technique), 0, 1);
            DrawLightCombo("Technique", "##ShadowTechnique", &techniqueIndex, kTechniqueNames, IM_ARRAYSIZE(kTechniqueNames));
            shadows.m_Technique = static_cast<ShadowTechnique>(techniqueIndex);
            ImGui::SetItemTooltip("Raster uses depth maps. Ray traced shadows ignore atlas, filter and raster bias.");

            if (shadows.UsesRasterMaps()) {
                static const char* kStorageNames[] = { "Atlas", "Array" };
                int storageIndex = std::clamp(static_cast<int>(shadows.m_Storage), 0, 1);
                DrawLightCombo("Storage", "##ShadowStorage", &storageIndex, kStorageNames, IM_ARRAYSIZE(kStorageNames));
                shadows.m_Storage = static_cast<ShadowStorage>(storageIndex);
                ImGui::SetItemTooltip("Atlas packs every map into one texture. Array stores one layer per shadow view.");
            } else {
                ImGui::TextDisabled("Ray tracing backend is not available yet; raster maps are used.");
            }

            DrawLightCheckbox("Cast Shadows", "##LightShadow", &light.m_LightShadow);

            if (light.m_LightShadow && shadows.UsesRasterMaps()) {
                static const uint32_t kResolutions[] = { 256, 512, 1024, 2048, 4096 };
                int resolutionIndex = 3;
                for (int i = 0; i < IM_ARRAYSIZE(kResolutions); ++i) {
                    if (kResolutions[i] == light.m_ShadowResolution)
                        resolutionIndex = i;
                }
                static const char* kResolutionNames[] = { "256", "512", "1024", "2048", "4096" };
                const char* resolutionLabel = light.m_Type == LightType::Directional
                    ? (light.m_CascadedShadows ? "Resolution / cascade" : "Resolution")
                    : light.m_Type == LightType::Point ? "Resolution / face"
                                                       : "Resolution";
                DrawLightCombo(resolutionLabel, "##ShadowResolution", &resolutionIndex, kResolutionNames, IM_ARRAYSIZE(kResolutionNames));
                light.m_ShadowResolution = kResolutions[std::clamp(resolutionIndex, 0, IM_ARRAYSIZE(kResolutions) - 1)];
            }

            if (light.m_LightShadow) {
                DrawLightSliderFloat("Strength", "##ShadowStrength", &light.m_ShadowStrength, 0.0f, 1.0f, "%.2f");
                ImGui::SetItemTooltip("0 = no darkening, 1 = fully dark shadows.");
            }
        }

        if (!light.m_LightShadow)
            return;

        if (shadows.UsesRayTracing()) {
            if (BeginInspectorSection("Ray Tracing")) {
                DrawLightSliderInt("Samples", "##RayTracedSamples", &light.m_RayTracedSamples, 1, Core::Math::ShadowMapDesc::kMaxRaySamples);
                DrawLightDragFloat("Surface Offset", "##RayTracedOffset", &light.m_RayTracedOffset, 0.0001f, 0.0f, 0.0f, "%.4f");
                light.m_RayTracedOffset = std::max(light.m_RayTracedOffset, 0.0f);
                ImGui::SetItemTooltip("World-space offset along the receiver normal. Replaces raster depth bias.");
                DrawLightDragFloat("Max Distance", "##RayTracedMaxDistance", &light.m_RayTracedMaxDistance, 0.1f, 0.0f, 0.0f, "%.1f");
                light.m_RayTracedMaxDistance = std::max(light.m_RayTracedMaxDistance, 0.0f);
                ImGui::SetItemTooltip("0 = use Range or the directional shadow distance.");
            }
            return;
        }

        if (light.m_Type == LightType::Directional && BeginInspectorSection("Cascades")) {
            DrawLightCheckbox("Cascaded", "##CascadedShadows", &light.m_CascadedShadows);
            ImGui::SetItemTooltip("Off = one shadow map covering Max Distance. On = split the camera frustum into cascades.");

            DrawLightDragFloat("Max Distance", "##ShadowDistance", &light.m_ShadowDistance, 1.0f, 1.0f, 0.0f, "%.1f");
            light.m_ShadowDistance = std::max(light.m_ShadowDistance, 1.0f);
            ImGui::SetItemTooltip("Shadows follow the camera up to this distance (clamped to the camera far plane).");

            if (light.m_CascadedShadows) {
                DrawLightSliderInt("Cascades", "##CascadeCount", &light.m_CascadeCount, 1, Light::kMaxShadowCascades);
                ImGui::SetItemTooltip("Number of shadow maps along the camera frustum. More maps = sharper shadows near the camera.");

                DrawLightSliderFloat("Split Distribution", "##CascadeSplit", &light.m_CascadeSplitLambda, 0.0f, 1.0f, "%.2f");
                ImGui::SetItemTooltip("0 = even splits, 1 = more resolution close to the camera.");

                DrawLightSliderFloat("Cascade Blend", "##CascadeBlend", &light.m_CascadeBlend, 0.0f, 0.5f, "%.2f");
                ImGui::SetItemTooltip("Fraction of each cascade cross-faded into the next one.");

                DrawLightCheckbox("Show Cascades", "##ShowCascades", &light.m_ShowCascades);
            }
        }

        if (BeginInspectorSection("Filter")) {
            static const char* kFilterNames[] = { "Hard", "PCF", "PCSS" };
            int filterIndex = std::clamp(static_cast<int>(light.m_ShadowFilter), 0, 2);
            DrawLightCombo("Filter", "##ShadowFilter", &filterIndex, kFilterNames, IM_ARRAYSIZE(kFilterNames));
            light.m_ShadowFilter = static_cast<ShadowFilter>(filterIndex);
            ImGui::SetItemTooltip("Hard = one comparison. PCF = soft edge of fixed width. PCSS = penumbra that grows with the distance to the occluder.");

            if (light.m_ShadowFilter == ShadowFilter::PCF) {
                DrawLightDragFloat("Radius", "##ShadowFilterRadius", &light.m_ShadowFilterRadius, 0.05f, 0.0f, 8.0f, "%.2f");
                light.m_ShadowFilterRadius = std::max(light.m_ShadowFilterRadius, 0.0f);
                ImGui::SetItemTooltip("Width of the light/shadow transition, in shadow-map texels.");
            } else if (light.m_ShadowFilter == ShadowFilter::PCSS) {
                if (light.m_Type == LightType::Directional) {
                    DrawLightDragFloat("Sun Angle", "##ShadowSourceAngle", &light.m_ShadowSourceAngle, 0.05f, 0.0f, 10.0f, "%.2f°");
                    light.m_ShadowSourceAngle = std::max(light.m_ShadowSourceAngle, 0.0f);
                    ImGui::SetItemTooltip("Angular diameter of the light disk. The sun is about 0.53°.");
                } else {
                    DrawLightDragFloat("Source Radius", "##ShadowSourceRadius", &light.m_ShadowSourceRadius, 0.005f, 0.0f, 0.0f, "%.3f");
                    light.m_ShadowSourceRadius = std::max(light.m_ShadowSourceRadius, 0.0f);
                    ImGui::SetItemTooltip("Radius of the emitting sphere, in world units.");
                }
                DrawLightDragFloat("Max Radius", "##ShadowMaxPenumbra", &light.m_ShadowMaxPenumbra, 0.1f, 0.5f, 32.0f, "%.1f");
                light.m_ShadowMaxPenumbra = std::max(light.m_ShadowMaxPenumbra, 0.5f);
                ImGui::SetItemTooltip("Upper bound of the penumbra radius, in shadow-map texels.");
            }

            if (light.m_ShadowFilter != ShadowFilter::Hard) {
                DrawLightSliderInt("Samples", "##ShadowSamples", &light.m_ShadowSamples, 1, Light::kMaxShadowSamples);
                ImGui::SetItemTooltip("Depth comparisons per pixel. More samples = smoother edges, more expensive.");
            }
        }

        if (BeginInspectorSection("Bias")) {
            DrawLightDragFloat("Depth", "##ShadowBiasConstant", &light.m_ShadowBiasConstant, 0.05f, 0.0f, 0.0f, "%.2f");
            ImGui::SetItemTooltip("Constant depth offset of the shadow pass (depth units). Raise it if the surface self-shadows.");
            DrawLightDragFloat("Slope", "##ShadowBiasSlope", &light.m_ShadowBiasSlope, 0.05f, 0.0f, 0.0f, "%.2f");
            ImGui::SetItemTooltip("Extra depth offset on surfaces that face away from the light.");
            DrawLightDragFloat("Normal", "##ShadowNormalBias", &light.m_ShadowNormalBias, 0.05f, 0.0f, 0.0f, "%.2f");
            light.m_ShadowNormalBias = std::max(light.m_ShadowNormalBias, 0.0f);
            ImGui::SetItemTooltip("Receiver offset along its normal, in shadow-map texels. Scales with each cascade / the distance to a local light.");
        }

        const float megabytes = static_cast<float>(light.EstimateShadowMemoryBytes()) / (1024.0f * 1024.0f);
        if (shadows.UsesArray()) {
            ImGui::TextDisabled("Shadow layers: %u × %u  (~%.1f MB)",
                light.GetShadowViewCount(),
                light.GetClampedShadowResolution(),
                megabytes);
            ImGui::SetItemTooltip("One texture-array layer per shadow view.");
        } else {
            ImGui::TextDisabled("Shadow maps: %u × %u  (~%.1f MB)",
                light.GetShadowViewCount(),
                light.GetClampedShadowResolution(),
                megabytes);
            ImGui::SetItemTooltip("Tiles of this light in the shared atlas. The atlas is resized to fit every light.");
        }
    }

    void DrawMeshRendererComponent(entt::registry& registry, entt::entity entity) {
        auto* mrc = registry.try_get<Core::Scene::Components::MeshRendererComponent>(entity);
        if (!mrc)
            return;

        if (!ImGui::CollapsingHeader("Mesh Renderer", ImGuiTreeNodeFlags_DefaultOpen))
            return;

        auto& material = mrc->m_Material;

        if (BeginInspectorSection("Surface")) {
            DrawMaterialDragFloat("Base", material.m_Base);
            DrawMaterialColor("Base Color", material.m_BaseColor);
            DrawMaterialDragFloat("Diffuse Roughness", material.m_DiffuseRoughness);
            DrawMaterialDragFloat("Metalness", material.m_Metalness);
            DrawMaterialColor("Metal Color", material.m_MetalColor);
        }

        if (BeginInspectorSection("Specular")) {
            DrawMaterialDragFloat("Spec. Amount", material.m_Specular);
            DrawMaterialColor("Spec. Color", material.m_SpecularColor);
            DrawMaterialDragFloat("Spec. Roughness", material.m_SpecularRoughness);
            DrawMaterialDragFloat("Spec. IOR", material.m_SpecularIOR);
            DrawMaterialDragFloat("Spec. Anisotropy", material.m_SpecularAnisotropy);
            DrawMaterialDragFloat("Spec. Rotation", material.m_SpecularRotation);
        }

        if (BeginInspectorSection("Transmission")) {
            DrawMaterialDragFloat("Trans. Amount", material.m_Transmission);
            DrawMaterialColor("Trans. Color", material.m_TransmissionColor);
        }

        if (BeginInspectorSection("Subsurface")) {
            DrawMaterialDragFloat("Sub. Amount", material.m_Subsurface);
            DrawMaterialColor("Sub. Color", material.m_SubsurfaceColor);
            DrawMaterialDragFloat3("Sub. Radius", material.m_SubsurfaceRadius);
            DrawMaterialDragFloat("Sub. Scale", material.m_SubsurfaceScale);
            DrawMaterialDragFloat("Sub. Anisotropy", material.m_SubsurfaceAnisotropy);
        }

        if (BeginInspectorSection("Sheen")) {
            DrawMaterialDragFloat("Sheen. Amount", material.m_Sheen);
            DrawMaterialColor("Sheen. Color", material.m_SheenColor);
            DrawMaterialDragFloat("Sheen. Roughness", material.m_SheenRoughness);
        }

        if (BeginInspectorSection("Coat")) {
            DrawMaterialDragFloat("Coat. Amount", material.m_Coat);
            DrawMaterialColor("Coat. Color", material.m_CoatColor);
            DrawMaterialDragFloat("Coat. Roughness", material.m_CoatRoughness);
            DrawMaterialDragFloat("Coat. Anisotropy", material.m_CoatAnisotropy);
            DrawMaterialDragFloat("Coat. Rotation", material.m_CoatRotation);
            DrawMaterialDragFloat("Coat. IOR", material.m_CoatIOR);
            DrawMaterialDragFloat("Coat. Affect Color", material.m_CoatAffectColor);
            DrawMaterialDragFloat("Coat. Affect Roughness", material.m_CoatAffectRoughness);
        }

        if (BeginInspectorSection("Emission")) {
            DrawMaterialDragFloat("Emission. Amount", material.m_Emission);
            DrawMaterialColor("Emission. Color", material.m_EmissionColor);
        }

        if (BeginInspectorSection("Opacity")) {
            DrawMaterialDragFloat3("Opacity. Radius", material.m_Opacity);
            DrawMaterialCheckbox("Opacity. Thin Walled", material.m_ThinWalled);
            DrawMaterialCheckbox("Opacity. Opaque", material.m_IsOpaque);
        }
    }

} // namespace Nova::Editor::UI::ComponentUI