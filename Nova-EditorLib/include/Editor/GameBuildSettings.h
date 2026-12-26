#ifndef GAMEBUILDSETTINGS_H
#define GAMEBUILDSETTINGS_H
#include <string>
#include <string_view>

namespace Nova::Editor {

    enum class GameBuildPlatform {
        Windows = 0,
        Linux
    };

    enum class GameBuildArchitecture {
        X86_64 = 0,
        X86,
        ARM64
    };

    /** Same configurations as Nova itself (CMake / CMakePresets). */
    enum class GameBuildConfiguration {
        Debug = 0,
        Release,
        RelWithDebInfo,
        MinSizeRel,
        Dist
    };

    /** Target chosen in the Build dialog before shipping a game. */
    struct GameBuildSettings {
        GameBuildPlatform m_Platform = GameBuildPlatform::Windows;
        GameBuildArchitecture m_Architecture = GameBuildArchitecture::X86_64;
        GameBuildConfiguration m_Configuration = GameBuildConfiguration::Dist;

        static GameBuildPlatform HostPlatform();
        static GameBuildArchitecture HostArchitecture();
        /** Host platform and architecture, Dist configuration (shipping default). */
        static GameBuildSettings HostDefaults();

        const char* PlatformName() const;
        const char* ArchitectureName() const;
        const char* ConfigurationName() const;
        /** `<Platform>-<Arch>`, e.g. `Windows-x86_64`. Matches `Bin/<TargetId>/<Config>/`. */
        std::string TargetId() const;
        /** Host `<Platform>-<Arch>` of this editor build. */
        static std::string HostTargetId();

        /** `.exe` on Windows, empty on Linux. */
        const char* ExecutableSuffix() const;
        /** `Nova-Runtime` plus the target executable suffix. */
        std::string RuntimeFileName() const;

        /** `<Game>-<Platform>-<Arch>-<Config>`, used as the folder under `<project>/Build/`. */
        std::string OutputFolderName(std::string_view gameName) const;
        std::string ExecutableFileName(std::string_view gameName) const;

        /** True when the exported game can be launched on this machine. */
        bool CanRunOnHost() const;
        /** True when this editor can produce a runtime for the chosen platform and architecture. */
        bool CanBuildOnHost() const;
    };

} // namespace Nova::Editor

#endif // GAMEBUILDSETTINGS_H