#ifndef NOVA_EDITOR_EDITORCAMERACONTROLLER_H
#define NOVA_EDITOR_EDITORCAMERACONTROLLER_H

#include <glm/glm.hpp>

#include "Events/InputEvents.h"
#include "Math/Camera.h"

namespace Nova::Editor {

    enum class CameraMode {
        Navigation = 0,
        Orbit
    };

    /**
     * Editor viewport camera: free navigation (RMB look, MMB pan, wheel dolly towards the cursor)
     * and an animated orbit mode around a focused AABB.
     */
    class EditorCameraController {
    public:
        bool OnMouseButtonPressed(Core::Events::MouseButtonPressedEvent& e, bool viewportHovered);
        bool OnMouseButtonReleased(Core::Events::MouseButtonReleasedEvent& e);
        bool OnMouseMoved(Core::Events::MouseMovedEvent& e, Core::Math::Camera& camera);
        bool OnMouseScrolled(Core::Events::MouseScrolledEvent& e, bool viewportHovered, Core::Math::Camera& camera, float viewportU, float viewportV);

        void Update(float dt, Core::Math::Camera& camera);

        CameraMode GetMode() const { return m_Mode; }

        /** Capture navigation state from the current camera (default mode on startup). */
        void SetNavigationFromCamera(const Core::Math::Camera& camera);

        /** Sync controller angles/position from the live camera (after ViewManipulate, etc.). */
        void SyncFromCamera(const Core::Math::Camera& camera);

        /** Orbit around AABB center; animates from the current view. */
        void BeginOrbitFocus(const glm::vec3& target, const glm::vec3& extents, Core::Math::Camera& camera);

        /** Leave orbit/focus and restore free navigation from the current camera pose. */
        void ExitOrbitMode(Core::Math::Camera& camera);

        /** Drop in-progress drags (e.g. when the viewport loses input). */
        void CancelInput();

    private:
        struct OrbitState {
            glm::vec3 m_Target{ 0.0f };
            float m_Distance = 18.0f;
            float m_Yaw = 0.0f;
            float m_Pitch = 0.0f;
        };

        struct NavigationState {
            glm::vec3 m_Position{ 0.0f };
            float m_Yaw = 0.0f;
            float m_Pitch = 0.0f;
        };

        void ApplyOrbit(Core::Math::Camera& camera);
        void ApplyNavigation(Core::Math::Camera& camera);
        void SyncOrbitFromCamera(const Core::Math::Camera& camera);
        static glm::vec3 ForwardFromAngles(float yaw, float pitch);
        static void AnglesFromForward(const glm::vec3& forward, float& yaw, float& pitch);
        static float OrbitDistanceForExtents(const glm::vec3& extents, float fovDegrees);

        CameraMode m_Mode = CameraMode::Navigation;

        OrbitState m_Orbit{};
        NavigationState m_Navigation{};

        float m_OrbitRotateSensitivity = 0.025f;
        float m_NavigationRotateSensitivity = 0.0025f;
        float m_OrbitZoomSensitivity = 0.5f;
        float m_NavigationMoveSensitivity = 0.35f;
        float m_NavigationPanSensitivity = 0.01f;

        bool m_IsRotating = false;
        bool m_IsPanning = false;
        bool m_HasLastMousePos = false;
        glm::vec2 m_LastMousePos{ 0.0f, 0.0f };

        bool m_FocusAnimating = false;
        float m_FocusAnimDuration = 0.45f;
        float m_FocusAnimElapsed = 0.0f;
        OrbitState m_FocusAnimStart{};
        OrbitState m_FocusAnimEnd{};
    };

} // namespace Nova::Editor

#endif // NOVA_EDITOR_EDITORCAMERACONTROLLER_H
