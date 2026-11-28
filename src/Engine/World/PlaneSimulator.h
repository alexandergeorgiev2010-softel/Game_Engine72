#pragma once

#include "Engine/Math/Vec3.h"
#include <vector>

namespace Engine {

class Mesh;
class Shader;
class Window;

class PlaneSimulator {
public:
    void reset();
    void update(float deltaTime, Window& window);
    void draw(const Mesh& cube, const Mesh& sphere, Shader& shader) const;
    Vec3 cameraPosition() const;
    float cameraYaw() const;
    float cameraPitch() const;
    float yaw() const;
    float pitch() const;
    int passedGates() const;
    bool crashed() const;

private:
    struct Gate {
        float x;
        float y;
        float z;
    };

    struct Obstacle {
        Vec3 position;
        Vec3 scale;
    };

    Vec3 m_position;
    float m_yaw = 0.0f;
    float m_pitch = 0.0f;
    float m_roll = 0.0f;
    float m_yawRate = 0.0f;
    float m_pitchRate = 0.0f;
    float m_speed = 38.0f;
    int m_nextGate = 0;
    bool m_crashed = false;
    std::vector<Gate> m_gates;
    std::vector<Obstacle> m_obstacles;
};

}
