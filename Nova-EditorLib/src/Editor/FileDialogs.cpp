#include "Editor/FileDialogs.h"

#include <cstring>
#include <SDL3/SDL.h>

#include "imgui.h"

#include "Core/Log.h"

namespace Nova::Editor {

    namespace {
        constexpr const char* kFallbackPopup = "Select path##FileDialogFallback";

        std::filesystem::path FromUtf8(const char* s) {
            return std::filesystem::path(reinterpret_cast<const char8_t*>(s));
        }

        std::string ToUtf8(const std::filesystem::path& p) {
            const std::u8string s = p.u8string();
            return { s.begin(), s.end() };
        }
    }

    struct FileDialogs::Request {
        Kind m_Kind = Kind::OpenFile;
        std::string m_Title;
        std::vector<FileDialogFilter> m_Filters;
        std::vector<SDL_DialogFileFilter> m_SdlFilters; // points into m_Filters
        std::string m_DefaultLocation;
        Callback m_Callback;
        std::shared_ptr<Queue> m_Queue;
        std::string m_Error;

        /** Save dialogs: add the first filter's extension when the user typed none. */
        std::filesystem::path Finalize(std::filesystem::path path) const {
            if (m_Kind == Kind::SaveFile && !path.has_extension() && !m_Filters.empty()) {
                const std::string& pattern = m_Filters.front().m_Pattern;
                path += "." + pattern.substr(0, pattern.find(';'));
            }
            return path;
        }
    };

    FileDialogs::FileDialogs() : m_Queue(std::make_shared<Queue>()) {}

    FileDialogs::~FileDialogs() = default;

    void FileDialogs::OpenFile(std::string title, std::vector<FileDialogFilter> filters,
                               const std::filesystem::path& defaultLocation, Callback callback) {
        Show(Kind::OpenFile, std::move(title), std::move(filters), defaultLocation, std::move(callback));
    }

    void FileDialogs::SaveFile(std::string title, std::vector<FileDialogFilter> filters,
                               const std::filesystem::path& defaultLocation, Callback callback) {
        Show(Kind::SaveFile, std::move(title), std::move(filters), defaultLocation, std::move(callback));
    }

    void FileDialogs::OpenFolder(std::string title, const std::filesystem::path& defaultLocation, Callback callback) {
        Show(Kind::OpenFolder, std::move(title), {}, defaultLocation, std::move(callback));
    }

    void FileDialogs::Show(Kind kind, std::string title, std::vector<FileDialogFilter> filters,
                           const std::filesystem::path& defaultLocation, Callback callback) {
        auto request = std::make_unique<Request>();
        request->m_Kind = kind;
        request->m_Title = std::move(title);
        request->m_Filters = std::move(filters);
        request->m_DefaultLocation = ToUtf8(defaultLocation);
        request->m_Callback = std::move(callback);
        request->m_Queue = m_Queue;
        for (const auto& filter : request->m_Filters)
            request->m_SdlFilters.push_back({ filter.m_Name.c_str(), filter.m_Pattern.c_str() });

        const SDL_DialogFileFilter* sdlFilters = request->m_SdlFilters.empty() ? nullptr : request->m_SdlFilters.data();
        const int filterCount = static_cast<int>(request->m_SdlFilters.size());
        const char* location = request->m_DefaultLocation.empty() ? nullptr : request->m_DefaultLocation.c_str();

        // Ownership goes to the SDL callback, which always runs exactly once.
        Request* raw = request.release();
        switch (kind) {
        case Kind::OpenFile:
            SDL_ShowOpenFileDialog(&OnNativeDialogClosed, raw, m_Window, sdlFilters, filterCount, location, false);
            break;
        case Kind::SaveFile:
            SDL_ShowSaveFileDialog(&OnNativeDialogClosed, raw, m_Window, sdlFilters, filterCount, location);
            break;
        case Kind::OpenFolder:
            SDL_ShowOpenFolderDialog(&OnNativeDialogClosed, raw, m_Window, location, false);
            break;
        }
    }

    void FileDialogs::OnNativeDialogClosed(void* userdata, const char* const* fileList, int /*filter*/) {
        std::unique_ptr<Request> request(static_cast<Request*>(userdata));
        const std::shared_ptr<Queue> queue = request->m_Queue;

        std::lock_guard lock(queue->m_Mutex);
        if (!fileList) {
            const char* error = SDL_GetError();
            request->m_Error = error && error[0] ? error : "unknown error";
            queue->m_Failed.push_back(std::move(request));
            return;
        }
        if (!fileList[0])
            return; // Cancelled.

        std::filesystem::path path = request->Finalize(FromUtf8(fileList[0]));
        queue->m_Completed.emplace_back(std::move(request), std::move(path));
    }

    void FileDialogs::OnImGuiRender() {
        decltype(Queue::m_Completed) completed;
        decltype(Queue::m_Failed) failed;
        {
            std::lock_guard lock(m_Queue->m_Mutex);
            completed.swap(m_Queue->m_Completed);
            failed.swap(m_Queue->m_Failed);
        }

        for (auto& [request, path] : completed)
            request->m_Callback(path);

        for (auto& request : failed) {
            NOVA_LOG_WARN(("Native file dialog unavailable (" + request->m_Error + "), asking for the path in the editor.").c_str());
            if (m_Fallback)
                continue;
            m_Fallback = std::move(request);
            std::strncpy(m_FallbackInput, m_Fallback->m_DefaultLocation.c_str(), sizeof(m_FallbackInput) - 1);
            m_FallbackInput[sizeof(m_FallbackInput) - 1] = '\0';
            m_OpenFallbackPopup = true;
        }

        if (m_OpenFallbackPopup) {
            ImGui::OpenPopup(kFallbackPopup);
            m_OpenFallbackPopup = false;
        }

        ImGui::SetNextWindowSize(ImVec2(560.0f, 0.0f), ImGuiCond_Appearing);
        if (!ImGui::BeginPopupModal(kFallbackPopup, nullptr, ImGuiWindowFlags_NoSavedSettings))
            return;

        if (!m_Fallback) {
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            return;
        }

        ImGui::TextUnformatted(m_Fallback->m_Title.c_str());
        ImGui::TextDisabled("No native file dialog on this system: type the %s path.",
            m_Fallback->m_Kind == Kind::OpenFolder ? "folder" : "file");
        if (!m_Fallback->m_Filters.empty())
            ImGui::TextDisabled("Expected: %s (%s)", m_Fallback->m_Filters.front().m_Name.c_str(), m_Fallback->m_Filters.front().m_Pattern.c_str());

        if (ImGui::IsWindowAppearing())
            ImGui::SetKeyboardFocusHere();
        ImGui::SetNextItemWidth(-1.0f);
        const bool submitted = ImGui::InputText("##Path", m_FallbackInput, sizeof(m_FallbackInput), ImGuiInputTextFlags_EnterReturnsTrue);

        const bool ok = ImGui::Button("OK", ImVec2(120.0f, 0.0f)) || submitted;
        ImGui::SameLine();
        const bool cancel = ImGui::Button("Cancel", ImVec2(120.0f, 0.0f));

        if ((ok && m_FallbackInput[0] != '\0') || cancel) {
            std::unique_ptr<Request> request = std::move(m_Fallback);
            ImGui::CloseCurrentPopup();
            ImGui::EndPopup();
            if (ok)
                request->m_Callback(request->Finalize(FromUtf8(m_FallbackInput)));
            return;
        }
        ImGui::EndPopup();
    }

} // namespace Nova::Editor