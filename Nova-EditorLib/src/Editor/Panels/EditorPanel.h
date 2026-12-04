#ifndef NOVA_EDITOR_PANELS_EDITORPANEL_H
#define NOVA_EDITOR_PANELS_EDITORPANEL_H

#include <string>

namespace Nova::Editor {

    class EditorContext;

    /** Dockable editor window. The name is the ImGui window title (and dock id). */
    class EditorPanel {
    public:
        explicit EditorPanel(std::string name) : m_Name(std::move(name)) {}
        virtual ~EditorPanel() = default;

        EditorPanel(const EditorPanel&) = delete;
        EditorPanel& operator=(const EditorPanel&) = delete;

        const std::string& GetName() const { return m_Name; }

        bool IsOpen() const { return m_Open; }
        void SetOpen(bool open) { m_Open = open; }
        bool* GetOpenFlag() { return &m_Open; }

        virtual void OnImGuiRender(EditorContext& ctx) = 0;

    private:
        std::string m_Name;
        bool m_Open = true;
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_PANELS_EDITORPANEL_H
