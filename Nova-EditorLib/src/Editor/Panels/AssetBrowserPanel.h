#ifndef NOVA_EDITOR_PANELS_ASSETBROWSERPANEL_H
#define NOVA_EDITOR_PANELS_ASSETBROWSERPANEL_H

#include "Editor/Panels/EditorPanel.h"

namespace Nova::Editor {

    class AssetBrowserPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Asset Browser";

        AssetBrowserPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_PANELS_ASSETBROWSERPANEL_H
