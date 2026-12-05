#ifndef ASSETBROWSERPANEL_H
#define ASSETBROWSERPANEL_H
#include "Editor/Panels/EditorPanel.h"

namespace Nova::Editor {

    class AssetBrowserPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Asset Browser";

        AssetBrowserPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;
    };

} // namespace Nova::Editor

#endif // ASSETBROWSERPANEL_H