#ifndef MAINMENUBAR_H
#define MAINMENUBAR_H
#include <memory>
#include <span>

#include "Editor/UI/Panels/EditorPanel.h"

namespace Nova::Editor {
    class EditorContext;
}

namespace Nova::Editor::UI::Panels {

    class MainMenuBar {
    public:
        /** `panels` feeds the Window menu (open/close toggles). */
        void OnImGuiRender(EditorContext& ctx, std::span<const std::unique_ptr<EditorPanel>> panels);
    };

} // namespace Nova::Editor::UI::Panels

#endif // MAINMENUBAR_H
