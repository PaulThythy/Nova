#include <filesystem>

#include "Core/VirtualFileSystem.h"
#include "TestHelpers.h"

using Nova::Core::VirtualFileSystem;

TEST_SUITE("VirtualFileSystem") {

    TEST_CASE("Engine is mounted by default") {
        CHECK(VirtualFileSystem::IsMounted("Engine"));
        CHECK(std::filesystem::exists(VirtualFileSystem::Resolve("Engine://Shaders")));
    }

    TEST_CASE("Virtual path detection") {
        CHECK(VirtualFileSystem::IsVirtualPath("Engine://Shaders/Scene.vert.slang"));
        CHECK(VirtualFileSystem::IsVirtualPath("My_Mount-2:/a/b"));
        CHECK_FALSE(VirtualFileSystem::IsVirtualPath("C:/Windows/System32"));
        CHECK_FALSE(VirtualFileSystem::IsVirtualPath("relative/path.txt"));
        CHECK_FALSE(VirtualFileSystem::IsVirtualPath("/absolute/path.txt"));
        CHECK_FALSE(VirtualFileSystem::IsVirtualPath("bad name://x"));
    }

    // libstdc++ generic_string() collapses "//", so compare the stored form.
    TEST_CASE("Normalize produces the canonical Name://relative form") {
        CHECK(VirtualFileSystem::Normalize("Assets:/Meshes/a.obj").string() == "Assets://Meshes/a.obj");
        CHECK(VirtualFileSystem::Normalize("Assets:///Meshes/a.obj").string() == "Assets://Meshes/a.obj");
        CHECK(VirtualFileSystem::Normalize("not/virtual").string() == "not/virtual");
    }

    TEST_CASE("Mount, Resolve and Unmount") {
        const std::filesystem::path root = std::filesystem::temp_directory_path() / "NovaVfsTest";
        VirtualFileSystem::Mount("NovaVfsTest", root);
        REQUIRE(VirtualFileSystem::IsMounted("NovaVfsTest"));

        const std::filesystem::path resolved = VirtualFileSystem::Resolve("NovaVfsTest://Textures/../Meshes/a.obj");
        CHECK(resolved == (std::filesystem::absolute(root) / "Meshes" / "a.obj").lexically_normal());

        bool listed = false;
        for (const auto& [name, mountRoot] : VirtualFileSystem::GetMounts())
            listed |= name == "NovaVfsTest";
        CHECK(listed);

        VirtualFileSystem::Unmount("NovaVfsTest");
        CHECK_FALSE(VirtualFileSystem::IsMounted("NovaVfsTest"));
        // Unknown mounts resolve to the input unchanged.
        CHECK(VirtualFileSystem::Resolve("NovaVfsTest://a.obj").string() == "NovaVfsTest://a.obj");
    }
}
