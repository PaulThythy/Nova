#ifndef ASSETBROWSERPANEL_H
#define ASSETBROWSERPANEL_H
#include "Editor/UI/Panels/EditorPanel.h"

namespace Nova::Editor::UI::Panels {

    class AssetBrowserPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Asset Browser";

        AssetBrowserPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;
    };

} // namespace Nova::Editor::UI::Panels

#endif // ASSETBROWSERPANEL_H