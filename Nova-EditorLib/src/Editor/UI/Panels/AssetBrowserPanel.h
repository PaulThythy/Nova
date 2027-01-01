#ifndef ASSETBROWSERPANEL_H
#define ASSETBROWSERPANEL_H
#include <filesystem>

#include "Editor/UI/Panels/EditorPanel.h"

namespace Nova::Editor::UI::Panels {

    /**
     * Browses the project asset directory (`Project://`). Double-click: folders open, scenes load,
     * meshes are added to the scene.
     */
    class AssetBrowserPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Asset Browser";

        AssetBrowserPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;

    private:
        void DrawNoProject(EditorContext& ctx);
        void DrawDirectory(EditorContext& ctx, const std::filesystem::path& assetRoot);

        std::filesystem::path m_AssetRoot;
        std::filesystem::path m_CurrentDirectory;
    };

} // namespace Nova::Editor::UI::Panels

#endif // ASSETBROWSERPANEL_H