#include "Engine/World/PlaneSimulator.h"
#include "Engine/Math/Mat4.h"
#include "Engine/Renderer/Mesh.h"
#include "Engine/Renderer/Shader.h"
#include "Engine/Window/Window.h"

#include <GLFW/glfw3.h>
#include <algorithm>
#include <cmath>

namespace Engine {

void PlaneSimulator::reset()
{
    m_position = Vec3(0.0f, 35.0f, 0.0f);
    m_yaw = 0.0f;
    m_pitch = 0.0f;
    m_roll = 0.0f;
    m_yawRate = 0.0f;
    m_pitchRate = 0.0f;
    m_speed = 38.0f;
    m_nextGate = 0;
    m_crashed = false;
    m_gates.clear();
    m_obstacles.clear();

    for (int i = 0; i < 14; ++i) {
        const float z = 65.0f + static_cast<float>(i) * 58.0f;
        const float x = std::sin(static_cast<float>(i) * 0.62f) * 18.0f;
        const float y = 34.0f + std::sin(static_cast<float>(i) * 0.91f) * 12.0f;
        m_gates.push_back({x, y, z});
    }

    for (int i = 0; i < static_cast<int>(m_gates.size()); ++i) {
        if (i % 2 != 0) continue;

        const Gate start = i == 0
            ? Gate{0.0f, 35.0f, 0.0f}
            : m_gates[static_cast<std::size_t>(i - 1)];
        const Gate end = m_gates[static_cast<std::size_t>(i)];
        const float side = (i % 2 == 0) ? 1.0f : -1.0f;

        const float t = 0.62f;
        const float centerX = start.x + (end.x - start.x) * t;
        const float centerY = start.y + (end.y - start.y) * t;
        const float centerZ = start.z + (end.z - start.z) * t;
        const float offset = side * 3.7f;
        const float verticalOffset = (i % 3 == 0) ? -1.0f : 1.0f;
        const float size = 1.9f + static_cast<float>(i % 3) * 0.2f;

        m_obstacles.push_back({
            Vec3(centerX + offset, centerY + verticalOffset, centerZ),
            Vec3(size, size, size)
        });
    }
}

void PlaneSimulator::update(float deltaTime, Window& window)
{
    if (deltaTime <= 0.0f) return;

    if (window.WasKeyPressed(GLFW_KEY_R)) reset();
    if (m_crashed) return;

    const Vec3 mouse = window.IsMouseCaptured() ? window.GetMouseDelta() : Vec3();
    constexpr float yawSensitivity = 0.00044f;
    constexpr float pitchSensitivity = 0.00084f;
    constexpr float maxYawRate = 1.18f;
    constexpr float maxPitchRate = 0.95f;
    constexpr float yawAcceleration = 3.0f;
    constexpr float pitchAcceleration = 2.7f;

    const float targetYawRate = std::clamp(mouse.x / deltaTime * yawSensitivity,
                                           -maxYawRate, maxYawRate);
    const float targetPitchRate = std::clamp(-mouse.y / deltaTime * pitchSensitivity,
                                             -maxPitchRate, maxPitchRate);
    m_yawRate += std::clamp(targetYawRate - m_yawRate,
                            -yawAcceleration * deltaTime, yawAcceleration * deltaTime);
    m_pitchRate += std::clamp(targetPitchRate - m_pitchRate,
                              -pitchAcceleration * deltaTime, pitchAcceleration * deltaTime);

    m_yaw += m_yawRate * deltaTime;
    m_pitch = std::clamp(m_pitch + m_pitchRate * deltaTime, -0.72f, 0.72f);
    if ((m_pitch >= 0.72f && m_pitchRate > 0.0f) ||
        (m_pitch <= -0.72f && m_pitchRate < 0.0f)) {
        m_pitchRate = 0.0f;
    }
    m_roll = std::clamp(-m_yawRate * 0.55f, -0.5f, 0.5f);

    if (window.IsKeyPressed(GLFW_KEY_W)) m_speed = std::min(75.0f, m_speed + 16.0f * deltaTime);
    if (window.IsKeyPressed(GLFW_KEY_S)) m_speed = std::max(18.0f, m_speed - 22.0f * deltaTime);

    const float horizontal = std::cos(m_pitch);
    const Vec3 oldPosition = m_position;
    m_position.x += std::sin(m_yaw) * horizontal * m_speed * deltaTime;
    m_position.y += std::sin(m_pitch) * m_speed * deltaTime;
    m_position.z += std::cos(m_yaw) * horizontal * m_speed * deltaTime;

    if (std::abs(m_position.x) > 75.0f || m_position.y < 8.0f || m_position.y > 90.0f) {
        m_crashed = true;
    }

    if (m_nextGate < static_cast<int>(m_gates.size())) {
        const Gate& gate = m_gates[m_nextGate];
        if (oldPosition.z < gate.z && m_position.z >= gate.z) {
            if (std::abs(m_position.x - gate.x) <= 12.0f &&
                std::abs(m_position.y - gate.y) <= 8.0f) {
                ++m_nextGate;
            } else {
                m_crashed = true;
            }
        }
    }

    for (const Obstacle& obstacle : m_obstacles) {
        const Vec3 delta = m_position - obstacle.position;
        const float radius = std::max({obstacle.scale.x, obstacle.scale.y, obstacle.scale.z}) + 2.2f;
        if (delta.dot(delta) < radius * radius) {
            m_crashed = true;
            break;
        }
    }
}

void PlaneSimulator::draw(const Mesh& cube, const Mesh& sphere, Shader& shader) const
{
    const Mat4 orientation = Mat4::RotationY(m_yaw) * Mat4::RotationX(-m_pitch) * Mat4::RotationZ(m_roll);
    auto drawPart = [&](const Vec3& offset, const Vec3& scale, const Vec3& color) {
        const Mat4 model = Mat4::Translation(m_position.x, m_position.y, m_position.z) *
                           orientation * Mat4::Translation(offset.x, offset.y, offset.z) *
                           Mat4::Scale(scale.x, scale.y, scale.z);
        shader.setMat4("model", model);
        shader.setVec3("color", color);
        cube.draw();
    };

    const Vec3 planeColor = m_crashed ? Vec3(0.95f, 0.12f, 0.08f) : Vec3(0.95f, 0.72f, 0.12f);
    drawPart(Vec3(0.0f, 0.0f, 0.0f), Vec3(0.65f, 0.45f, 3.0f), planeColor);
    drawPart(Vec3(0.0f, 0.0f, 0.25f), Vec3(4.6f, 0.16f, 0.8f), Vec3(0.1f, 0.72f, 0.95f));
    drawPart(Vec3(0.0f, 0.55f, -2.15f), Vec3(2.0f, 0.13f, 0.55f), Vec3(0.1f, 0.72f, 0.95f));
    drawPart(Vec3(0.0f, 0.45f, 1.9f), Vec3(0.65f, 0.7f, 0.8f), Vec3(0.95f, 0.9f, 0.75f));
    shader.setMat4("model", Mat4::Translation(m_position.x, m_position.y + 0.45f, m_position.z + 0.4f) *
                            orientation * Mat4::Scale(0.38f, 0.3f, 0.65f));
    shader.setVec3("color", Vec3(0.1f, 0.92f, 1.0f));
    sphere.draw();

    auto drawBlock = [&](const Vec3& position, const Vec3& scale, const Vec3& color) {
        shader.setMat4("model", Mat4::Translation(position.x, position.y, position.z) *
                                Mat4::Scale(scale.x, scale.y, scale.z));
        shader.setVec3("color", color);
        cube.draw();
    };

    for (std::size_t i = 0; i < m_gates.size(); ++i) {
        const Gate& gate = m_gates[i];
        const Vec3 color = static_cast<int>(i) == m_nextGate
            ? Vec3(0.12f, 1.0f, 0.35f)
            : Vec3(0.12f, 0.55f, 0.9f);
        drawBlock(Vec3(gate.x - 14.0f, gate.y, gate.z), Vec3(2.0f, 10.0f, 1.2f), color);
        drawBlock(Vec3(gate.x + 14.0f, gate.y, gate.z), Vec3(2.0f, 10.0f, 1.2f), color);
        drawBlock(Vec3(gate.x, gate.y + 10.0f, gate.z), Vec3(12.0f, 1.5f, 1.2f), color);
        drawBlock(Vec3(gate.x, gate.y - 10.0f, gate.z), Vec3(12.0f, 1.5f, 1.2f), color);
    }

    for (const Obstacle& obstacle : m_obstacles) {
        shader.setMat4("model", Mat4::Translation(obstacle.position.x, obstacle.position.y, obstacle.position.z) *
                                Mat4::Scale(obstacle.scale.x, obstacle.scale.y, obstacle.scale.z));
        shader.setVec3("color", Vec3(0.85f, 0.22f, 0.16f));
        cube.draw();
    }

}

Vec3 PlaneSimulator::cameraPosition() const
{
    const float horizontal = std::cos(m_pitch);
    return Vec3(m_position.x - std::sin(m_yaw) * horizontal * 20.0f,
                m_position.y + 4.0f,
                m_position.z - std::cos(m_yaw) * horizontal * 20.0f);
}

float PlaneSimulator::cameraYaw() const
{
    const Vec3 direction(std::sin(m_yaw) * std::cos(m_pitch),
                         std::sin(m_pitch),
                         std::cos(m_yaw) * std::cos(m_pitch));
    const Vec3 target = m_position + direction * 10.0f;
    const Vec3 camera = cameraPosition();
    return std::atan2(target.z - camera.z, target.x - camera.x);
}

float PlaneSimulator::cameraPitch() const
{
    const Vec3 direction(std::sin(m_yaw) * std::cos(m_pitch),
                         std::sin(m_pitch),
                         std::cos(m_yaw) * std::cos(m_pitch));
    const Vec3 target = m_position + direction * 10.0f;
    const Vec3 camera = cameraPosition();
    const float dx = target.x - camera.x;
    const float dy = target.y - camera.y;
    const float dz = target.z - camera.z;
    return std::atan2(dy, std::sqrt(dx * dx + dz * dz));
}

float PlaneSimulator::yaw() const { return m_yaw; }
float PlaneSimulator::pitch() const { return m_pitch; }
int PlaneSimulator::passedGates() const { return m_nextGate; }
bool PlaneSimulator::crashed() const { return m_crashed; }

}
