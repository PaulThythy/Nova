#ifndef FILEDIALOGS_H
#define FILEDIALOGS_H
#include <filesystem>
#include <functional>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

struct SDL_Window;

namespace Nova::Editor {

    struct FileDialogFilter {
        std::string m_Name;     // e.g. "Nova project"
        std::string m_Pattern;  // semicolon-separated extensions without dots, e.g. "nproj" or "png;jpg"
    };

    /**
     * Native file / folder pickers (SDL3). Dialogs are asynchronous: callbacks run on the main
     * thread from OnImGuiRender, only when the user picked something.
     *
     * When the platform has no native dialog (e.g. Linux without xdg-desktop-portal nor zenity),
     * an ImGui popup asks for the path instead.
     */
    class FileDialogs {
    public:
        enum class Kind { OpenFile, SaveFile, OpenFolder };
        using Callback = std::function<void(const std::filesystem::path&)>;

        FileDialogs();
        ~FileDialogs();

        void SetWindow(SDL_Window* window) { m_Window = window; }

        void OpenFile(std::string title, std::vector<FileDialogFilter> filters,
                      const std::filesystem::path& defaultLocation, Callback callback);
        void SaveFile(std::string title, std::vector<FileDialogFilter> filters,
                      const std::filesystem::path& defaultLocation, Callback callback);
        void OpenFolder(std::string title, const std::filesystem::path& defaultLocation, Callback callback);

        /** Runs the callbacks of closed dialogs and draws the fallback popup. */
        void OnImGuiRender();

    private:
        struct Request;

        void Show(Kind kind, std::string title, std::vector<FileDialogFilter> filters,
                  const std::filesystem::path& defaultLocation, Callback callback);
        static void OnNativeDialogClosed(void* userdata, const char* const* fileList, int filter);

        /** Shared with in-flight native dialogs, which may outlive this object. */
        struct Queue {
            std::mutex m_Mutex;
            std::vector<std::pair<std::unique_ptr<Request>, std::filesystem::path>> m_Completed;
            std::vector<std::unique_ptr<Request>> m_Failed;
        };

        SDL_Window* m_Window = nullptr;
        std::shared_ptr<Queue> m_Queue;

        std::unique_ptr<Request> m_Fallback;
        char m_FallbackInput[1024] = {};
        bool m_OpenFallbackPopup = false;
    };

} // namespace Nova::Editor

#endif // FILEDIALOGS_H