#include "Editor/UI/Panels/AssetBrowserPanel.h"

#include <algorithm>
#include <vector>

#include "imgui.h"

#include "Asset/Assets/MeshAsset.h"
#include "Asset/Assets/TextureAsset.h"
#include "Core/FileSystem.h"
#include "Editor/EditorContext.h"
#include "Project/Project.h"
#include "Scene/SceneSerializer.h"

namespace Nova::Editor::UI::Panels {

    using Core::Asset::Assets::MeshAsset;
    using Core::Asset::Assets::TextureAsset;
    using Core::Project::Project;
    using Core::Scene::SceneSerializer;

    namespace {

        enum class EntryKind { Directory, Scene, Mesh, Texture, Other };

        struct Entry {
            std::filesystem::path m_Path;
            EntryKind m_Kind = EntryKind::Other;
        };

        EntryKind Classify(const std::filesystem::directory_entry& entry) {
            const auto& path = entry.path();
            if (entry.is_directory())
                return EntryKind::Directory;
            if (path.extension() == SceneSerializer::kFileExtension)
                return EntryKind::Scene;
            if (MeshAsset::IsSupportedFileExtension(path))
                return EntryKind::Mesh;
            if (TextureAsset::IsSupportedFileExtension(path))
                return EntryKind::Texture;
            return EntryKind::Other;
        }

        const char* KindTag(EntryKind kind) {
            switch (kind) {
            case EntryKind::Directory: return "[Dir]  ";
            case EntryKind::Scene:     return "[Scene]";
            case EntryKind::Mesh:      return "[Mesh] ";
            case EntryKind::Texture:   return "[Tex]  ";
            case EntryKind::Other:     return "[File] ";
            }
            return "";
        }

        std::vector<Entry> ListDirectory(const std::filesystem::path& directory) {
            std::vector<Entry> entries;
            std::error_code ec;
            for (const auto& entry : std::filesystem::directory_iterator(directory, ec)) {
                if (entry.path().filename().string().starts_with('.'))
                    continue;
                entries.push_back({ entry.path(), Classify(entry) });
            }
            std::sort(entries.begin(), entries.end(), [](const Entry& a, const Entry& b) {
                const bool aDir = a.m_Kind == EntryKind::Directory;
                const bool bDir = b.m_Kind == EntryKind::Directory;
                return aDir != bDir ? aDir : a.m_Path.filename() < b.m_Path.filename();
            });
            return entries;
        }

    } // namespace

    void AssetBrowserPanel::OnImGuiRender(EditorContext& ctx) {
        if (!IsOpen())
            return;

        if (ImGui::Begin(GetName().c_str(), GetOpenFlag())) {
            auto project = Project::GetActive();
            if (!project || project->IsPacked()) {
                DrawNoProject(ctx);
            } else {
                const std::filesystem::path root = project->GetAssetDirectory();
                if (root != m_AssetRoot || !Core::FileSystem::Exists(m_CurrentDirectory)) {
                    m_AssetRoot = root;
                    m_CurrentDirectory = root;
                }
                DrawDirectory(ctx, root);
            }
        }
        ImGui::End();
    }

    void AssetBrowserPanel::DrawNoProject(EditorContext& ctx) {
        ImGui::TextDisabled("No project open: scenes and assets live in a project.");
        if (ImGui::Button("New Project..."))
            ctx.PromptNewProject();
        ImGui::SameLine();
        if (ImGui::Button("Open Project..."))
            ctx.PromptOpenProject();

        ImGui::Separator();
        ImGui::TextUnformatted("Mounts:");
        for (const auto& [name, root] : Core::FileSystem::GetMounts())
            ImGui::BulletText("%s:// -> %s", name.c_str(), root.generic_string().c_str());
    }

    void AssetBrowserPanel::DrawDirectory(EditorContext& ctx, const std::filesystem::path& assetRoot) {
        const std::filesystem::path relative = m_CurrentDirectory.lexically_relative(assetRoot);
        const bool atRoot = relative.empty() || relative == ".";

        ImGui::BeginDisabled(atRoot);
        if (ImGui::Button("<"))
            m_CurrentDirectory = m_CurrentDirectory.parent_path();
        ImGui::EndDisabled();
        ImGui::SameLine();
        ImGui::Text("Project://%s", atRoot ? "" : relative.generic_string().c_str());
        ImGui::SameLine(ImGui::GetContentRegionAvail().x + ImGui::GetCursorPosX() - 80.0f);
        if (ImGui::Button("Import...", ImVec2(80.0f, 0.0f)))
            ctx.PromptImportAsset(m_CurrentDirectory);
        ImGui::Separator();

        std::filesystem::path navigateTo;
        if (ImGui::BeginChild("##AssetEntries")) {
            for (const Entry& entry : ListDirectory(m_CurrentDirectory)) {
                const std::string label = std::string(KindTag(entry.m_Kind)) + " " + entry.m_Path.filename().string();
                ImGui::Selectable(label.c_str(), false, ImGuiSelectableFlags_AllowDoubleClick);

                if (ImGui::IsItemHovered()) {
                    if (entry.m_Kind == EntryKind::Scene)
                        ImGui::SetTooltip("Double-click to open the scene");
                    else if (entry.m_Kind == EntryKind::Mesh)
                        ImGui::SetTooltip("Double-click to add it to the scene");
                }

                if (!ImGui::IsItemHovered() || !ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left))
                    continue;

                switch (entry.m_Kind) {
                case EntryKind::Directory: navigateTo = entry.m_Path; break;
                case EntryKind::Scene:     ctx.OpenScene(entry.m_Path); break;
                case EntryKind::Mesh:      ctx.AddMeshEntity(entry.m_Path); break;
                default: break;
                }
            }
        }
        ImGui::EndChild();

        if (!navigateTo.empty())
            m_CurrentDirectory = navigateTo;
    }

} // namespace Nova::Editor::UI::Panels