#ifndef NOVA_EDITOR_PANELS_INSPECTORPANEL_H
#define NOVA_EDITOR_PANELS_INSPECTORPANEL_H

#include "Editor/Panels/EditorPanel.h"

namespace Nova::Editor {

    /** Component editors for the primary selected entity. */
    class InspectorPanel final : public EditorPanel {
    public:
        static constexpr const char* kName = "Inspector";

        InspectorPanel() : EditorPanel(kName) {}

        void OnImGuiRender(EditorContext& ctx) override;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_PANELS_INSPECTORPANEL_H
