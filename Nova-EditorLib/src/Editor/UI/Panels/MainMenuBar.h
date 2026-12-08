#ifndef MAINMENUBAR_H
#define MAINMENUBAR_H
#include <memory>
#include <span>

#include "Editor/Panels/EditorPanel.h"

namespace Nova::Editor {

    class MainMenuBar {
    public:
        /** `panels` feeds the Window menu (open/close toggles). */
        void OnImGuiRender(EditorContext& ctx, std::span<const std::unique_ptr<EditorPanel>> panels);
    };

} // namespace Nova::Editor

#endif // MAINMENUBAR_H