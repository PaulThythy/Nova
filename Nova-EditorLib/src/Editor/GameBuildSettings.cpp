#include "Editor/GameBuildSettings.h"

#include "Core/Platform.h"

namespace Nova::Editor {

    GameBuildPlatform GameBuildSettings::HostPlatform() {
#if defined(NOVA_WINDOWS)
        return GameBuildPlatform::Windows;
#else
        return GameBuildPlatform::Linux;
#endif
    }

    GameBuildArchitecture GameBuildSettings::HostArchitecture() {
#if defined(_M_ARM64) || defined(__aarch64__)
        return GameBuildArchitecture::ARM64;
#elif defined(_M_IX86) || defined(__i386__)
        return GameBuildArchitecture::X86;
#else
        return GameBuildArchitecture::X86_64;
#endif
    }

    GameBuildSettings GameBuildSettings::HostDefaults() {
        GameBuildSettings settings;
        settings.m_Platform = HostPlatform();
        settings.m_Architecture = HostArchitecture();
        settings.m_Configuration = GameBuildConfiguration::Dist;
        return settings;
    }

    const char* GameBuildSettings::PlatformName() const {
        switch (m_Platform) {
        case GameBuildPlatform::Windows: return "Windows";
        case GameBuildPlatform::Linux:   return "Linux";
        }
        return "Unknown";
    }

    const char* GameBuildSettings::ArchitectureName() const {
        switch (m_Architecture) {
        case GameBuildArchitecture::X86_64: return "x86_64";
        case GameBuildArchitecture::X86:    return "x86";
        case GameBuildArchitecture::ARM64:  return "ARM64";
        }
        return "Unknown";
    }

    const char* GameBuildSettings::ConfigurationName() const {
        switch (m_Configuration) {
        case GameBuildConfiguration::Debug:          return "Debug";
        case GameBuildConfiguration::Release:        return "Release";
        case GameBuildConfiguration::RelWithDebInfo: return "RelWithDebInfo";
        case GameBuildConfiguration::MinSizeRel:     return "MinSizeRel";
        case GameBuildConfiguration::Dist:           return "Dist";
        }
        return "Unknown";
    }

    std::string GameBuildSettings::TargetId() const {
        return std::string(PlatformName()) + "-" + ArchitectureName();
    }

    std::string GameBuildSettings::HostTargetId() {
        return HostDefaults().TargetId();
    }

    const char* GameBuildSettings::ExecutableSuffix() const {
        return m_Platform == GameBuildPlatform::Windows ? ".exe" : "";
    }

    std::string GameBuildSettings::RuntimeFileName() const {
        return std::string("Nova-Runtime") + ExecutableSuffix();
    }

    std::string GameBuildSettings::OutputFolderName(std::string_view gameName) const {
        std::string folder(gameName);
        folder += '-';
        folder += PlatformName();
        folder += '-';
        folder += ArchitectureName();
        folder += '-';
        folder += ConfigurationName();
        return folder;
    }

    std::string GameBuildSettings::ExecutableFileName(std::string_view gameName) const {
        return std::string(gameName) + ExecutableSuffix();
    }

    bool GameBuildSettings::CanRunOnHost() const {
        return m_Platform == HostPlatform() && m_Architecture == HostArchitecture();
    }

    bool GameBuildSettings::CanBuildOnHost() const {
        return CanRunOnHost();
    }

} // namespace Nova::Editor