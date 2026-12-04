#include "Editor/EditorCameraController.h"

#include <algorithm>
#include <cmath>

#include <SDL3/SDL.h>

#include "Scene/SceneQueries.h"

namespace Nova::Editor {

    using Core::Math::Camera;

    glm::vec3 EditorCameraController::ForwardFromAngles(float yaw, float pitch) {
        const float cp = std::cos(pitch);
        return glm::normalize(glm::vec3{
            cp * std::sin(yaw),
            std::sin(pitch),
            cp * std::cos(yaw),
        });
    }

    void EditorCameraController::AnglesFromForward(const glm::vec3& forward, float& yaw, float& pitch) {
        const glm::vec3 dir = glm::normalize(forward);
        pitch = std::asin(std::clamp(dir.y, -1.0f, 1.0f));
        yaw = std::atan2(dir.x, dir.z);
    }

    float EditorCameraController::OrbitDistanceForExtents(const glm::vec3& extents, float fovDegrees) {
        const float radius = glm::length(extents);
        const float fovRad = glm::radians(fovDegrees * 0.5f);
        const float sinFov = std::max(std::sin(fovRad), 1e-3f);
        return std::max(radius / sinFov * 1.35f, 0.5f);
    }

    void EditorCameraController::SetNavigationFromCamera(const Camera& camera) {
        m_Mode = CameraMode::Navigation;
        m_FocusAnimating = false;
        m_IsRotating = false;
        m_IsPanning = false;

        m_Navigation.m_Position = camera.m_LookFrom;
        AnglesFromForward(camera.m_LookAt - camera.m_LookFrom, m_Navigation.m_Yaw, m_Navigation.m_Pitch);
    }

    void EditorCameraController::SyncFromCamera(const Camera& camera) {
        m_FocusAnimating = false;
        m_IsRotating = false;
        m_IsPanning = false;

        if (m_Mode == CameraMode::Orbit) {
            SyncOrbitFromCamera(camera);
            return;
        }

        m_Navigation.m_Position = camera.m_LookFrom;
        AnglesFromForward(camera.m_LookAt - camera.m_LookFrom, m_Navigation.m_Yaw, m_Navigation.m_Pitch);
    }

    void EditorCameraController::SyncOrbitFromCamera(const Camera& camera) {
        const glm::vec3 offset = camera.m_LookFrom - camera.m_LookAt;
        m_Orbit.m_Target = camera.m_LookAt;
        m_Orbit.m_Distance = std::max(glm::length(offset), 0.2f);
        if (m_Orbit.m_Distance > 1e-4f) {
            const glm::vec3 dir = offset / m_Orbit.m_Distance;
            AnglesFromForward(dir, m_Orbit.m_Yaw, m_Orbit.m_Pitch);
        }
    }

    void EditorCameraController::BeginOrbitFocus(const glm::vec3& target, const glm::vec3& extents, Camera& camera) {
        m_Mode = CameraMode::Orbit;
        m_IsRotating = false;
        m_IsPanning = false;

        SyncOrbitFromCamera(camera);
        const OrbitState start = m_Orbit;

        OrbitState end{};
        end.m_Target = target;
        end.m_Distance = OrbitDistanceForExtents(extents, camera.m_FOV);
        end.m_Yaw = start.m_Yaw;
        const float maxPitch = glm::radians(89.0f);
        end.m_Pitch = std::clamp(start.m_Pitch, -maxPitch, maxPitch);

        m_FocusAnimStart = start;
        m_FocusAnimEnd = end;
        m_FocusAnimElapsed = 0.0f;
        m_FocusAnimating = true;

        ApplyOrbit(camera);
    }

    void EditorCameraController::ExitOrbitMode(Camera& camera) {
        m_FocusAnimating = false;
        m_IsRotating = false;
        SetNavigationFromCamera(camera);
    }

    void EditorCameraController::CancelInput() {
        m_IsRotating = false;
        m_IsPanning = false;
        m_HasLastMousePos = false;
    }

    void EditorCameraController::Update(float dt, Camera& camera) {
        if (!m_FocusAnimating)
            return;

        m_FocusAnimElapsed += dt;
        const float t = std::clamp(m_FocusAnimElapsed / m_FocusAnimDuration, 0.0f, 1.0f);
        const float smooth = t * t * (3.0f - 2.0f * t);

        m_Orbit.m_Target = glm::mix(m_FocusAnimStart.m_Target, m_FocusAnimEnd.m_Target, smooth);
        m_Orbit.m_Distance = glm::mix(m_FocusAnimStart.m_Distance, m_FocusAnimEnd.m_Distance, smooth);
        m_Orbit.m_Yaw = glm::mix(m_FocusAnimStart.m_Yaw, m_FocusAnimEnd.m_Yaw, smooth);
        m_Orbit.m_Pitch = glm::mix(m_FocusAnimStart.m_Pitch, m_FocusAnimEnd.m_Pitch, smooth);

        ApplyOrbit(camera);

        if (t >= 1.0f)
            m_FocusAnimating = false;
    }

    bool EditorCameraController::OnMouseButtonPressed(Core::Events::MouseButtonPressedEvent& e, bool viewportHovered) {
        if (!viewportHovered)
            return false;

        if (e.GetMouseButton() == SDL_BUTTON_RIGHT) {
            m_IsRotating = true;
            m_HasLastMousePos = false;
            return true;
        }

        if (m_Mode == CameraMode::Navigation && e.GetMouseButton() == SDL_BUTTON_MIDDLE) {
            m_IsPanning = true;
            m_HasLastMousePos = false;
            return true;
        }
        return false;
    }

    bool EditorCameraController::OnMouseButtonReleased(Core::Events::MouseButtonReleasedEvent& e) {
        if (e.GetMouseButton() == SDL_BUTTON_RIGHT) {
            m_IsRotating = false;
            return true;
        }
        if (e.GetMouseButton() == SDL_BUTTON_MIDDLE) {
            m_IsPanning = false;
            return true;
        }
        return false;
    }

    bool EditorCameraController::OnMouseMoved(Core::Events::MouseMovedEvent& e, Camera& camera) {
        const glm::vec2 mousePos{ e.GetX(), e.GetY() };

        if (!m_IsRotating && !m_IsPanning) {
            m_LastMousePos = mousePos;
            m_HasLastMousePos = true;
            return false;
        }

        if (!m_HasLastMousePos) {
            m_LastMousePos = mousePos;
            m_HasLastMousePos = true;
            return true;
        }

        const glm::vec2 delta = mousePos - m_LastMousePos;
        m_LastMousePos = mousePos;

        if (m_IsPanning && m_Mode == CameraMode::Navigation) {
            const glm::vec3 forward = ForwardFromAngles(m_Navigation.m_Yaw, m_Navigation.m_Pitch);
            const glm::vec3 worldUp{ 0.0f, 1.0f, 0.0f };
            glm::vec3 right = glm::cross(forward, worldUp);
            if (glm::dot(right, right) < 1e-8f)
                right = glm::vec3(1.0f, 0.0f, 0.0f);
            else
                right = glm::normalize(right);
            const glm::vec3 up = glm::normalize(glm::cross(right, forward));

            m_Navigation.m_Position -= right * (delta.x * m_NavigationPanSensitivity);
            m_Navigation.m_Position += up * (delta.y * m_NavigationPanSensitivity);
            ApplyNavigation(camera);
            return true;
        }

        if (m_IsRotating) {
            if (m_Mode == CameraMode::Orbit) {
                m_Orbit.m_Yaw -= delta.x * m_OrbitRotateSensitivity;
                m_Orbit.m_Pitch += delta.y * m_OrbitRotateSensitivity;
                ApplyOrbit(camera);
            } else {
                m_Navigation.m_Yaw -= delta.x * m_NavigationRotateSensitivity;
                m_Navigation.m_Pitch -= delta.y * m_NavigationRotateSensitivity;
                ApplyNavigation(camera);
            }
        }
        return true;
    }

    bool EditorCameraController::OnMouseScrolled(Core::Events::MouseScrolledEvent& e, bool viewportHovered, Camera& camera, float viewportU, float viewportV) {
        if (!viewportHovered)
            return false;

        if (m_Mode == CameraMode::Orbit) {
            m_Orbit.m_Distance -= static_cast<float>(e.GetYOffset()) * m_OrbitZoomSensitivity;
            ApplyOrbit(camera);
        } else {
            const float u = std::clamp(viewportU, 0.0f, 1.0f);
            const float v = std::clamp(viewportV, 0.0f, 1.0f);
            const Core::Math::Ray ray = Core::Scene::ScreenPointToRay(camera, u, v);
            m_Navigation.m_Position += ray.m_Direction * (static_cast<float>(e.GetYOffset()) * m_NavigationMoveSensitivity);
            ApplyNavigation(camera);
        }
        return true;
    }

    void EditorCameraController::ApplyOrbit(Camera& camera) {
        const float maxPitch = glm::radians(89.0f);
        m_Orbit.m_Pitch = std::clamp(m_Orbit.m_Pitch, -maxPitch, maxPitch);
        m_Orbit.m_Distance = std::max(0.2f, m_Orbit.m_Distance);

        const glm::vec3 offset = ForwardFromAngles(m_Orbit.m_Yaw, m_Orbit.m_Pitch) * m_Orbit.m_Distance;
        camera.m_LookAt = m_Orbit.m_Target;
        camera.m_LookFrom = m_Orbit.m_Target + offset;
        camera.m_Up = { 0.0f, 1.0f, 0.0f };
    }

    void EditorCameraController::ApplyNavigation(Camera& camera) {
        const float maxPitch = glm::radians(89.0f);
        m_Navigation.m_Pitch = std::clamp(m_Navigation.m_Pitch, -maxPitch, maxPitch);

        const glm::vec3 forward = ForwardFromAngles(m_Navigation.m_Yaw, m_Navigation.m_Pitch);
        camera.m_LookFrom = m_Navigation.m_Position;
        camera.m_LookAt = m_Navigation.m_Position + forward;
        camera.m_Up = { 0.0f, 1.0f, 0.0f };
    }

} // namespace Nova::Editor
