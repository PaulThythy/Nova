#ifndef MAINMENUBAR_H
#define MAINMENUBAR_H
#include <memory>
#include <span>
#include <string>

#include "Editor/UI/Panels/EditorPanel.h"

namespace Nova::Editor {
    class EditorContext;
}

namespace Nova::Editor::UI::Panels {

    class MainMenuBar {
    public:
        /** `panels` feeds the Window menu (open/close toggles). */
        void OnImGuiRender(EditorContext& ctx, std::span<const std::unique_ptr<EditorPanel>> panels);

    private:
        void DrawMessagePopup(EditorContext& ctx);
        void DrawBuildDialog(EditorContext& ctx);

        std::string m_MessageTitle;
        std::string m_MessageText;
    };

} // namespace Nova::Editor::UI::Panels

#endif // MAINMENUBAR_H