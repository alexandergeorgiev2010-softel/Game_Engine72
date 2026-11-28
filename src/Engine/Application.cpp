#include "Engine/Application.h"
#include "Engine/Controllers/HumanController.h"
#include "Engine/Controllers/QLearningController.h"
#include "Engine/Controllers/QLearningTrainer.h"
#include "Engine/Controllers/RuleBasedController.h"
#include <glad/gl.h>
#include <GLFW/glfw3.h>

#include <chrono>
#include <cmath>
#include <cstdint>
#include <iostream>
#include <random>
#include <thread>
#include <utility>

namespace Engine {

Application::Application(ApplicationConfig config)
    : m_window(1600, 900, "Game Engine 72"),
      m_cube(Primitives::createCube()),
      m_sphere(Primitives::createSphere()),
      m_shader("src/Engine/Renderer/shaders/cube.vert", "src/Engine/Renderer/shaders/cube.frag"),
      m_robot(m_cube, m_sphere, m_shader, Vec3(0, 0, 0)),
      m_controller(std::make_unique<HumanController>()),
      m_camera({0.0f, 50.0f, 10.0f}),
      m_world(),
      m_config(std::move(config)),
      m_PhysicsWorld()
{
}

void Application::run()
{
    glEnable(GL_DEPTH_TEST);

    std::cout << "Starting " << m_config.name << '\n';

    if (m_config.battleArenaMode) {
        m_world.setupHabitat();
        m_battleArena.start(m_cube, m_sphere, m_shader, m_world);
    } else if (m_config.habitatMode) {
        m_world.setupHabitat();
        m_habitat.reset(m_robot, m_world);
        m_controller = std::make_unique<HumanController>();
        std::cout << "Habitat controls: H toggles AI/manual, arrows assist, B spawns a cell, T spawns a hazard, R resets.\n";
    } else if (m_config.miniGameMode) {
        m_controller = std::make_unique<HumanController>();
        m_miniGame.reset(m_robot, m_world);
        std::cout << "Mini-game controls: arrows move, R resets the course.\n";
    } else if (m_config.basicTestMode) {
        m_world.setupBasicTest();
        m_controller = std::make_unique<HumanController>();
        std::cout << "Basic movement test: arrows move/turn, Space jumps, B adds a block, N removes the last added block, R resets robot.\n";
    } else if (m_config.planeSimulatorMode) {
        m_planeSimulator.reset();
        std::cout << "Plane simulator: mouse steers, W/S change speed, F1 releases/captures mouse, R restarts. Fly through green gates.\n";
    } else if (m_config.ruleBasedMode) {
        std::random_device device;
        const std::uint32_t seed = device();
        m_controller = std::make_unique<RuleBasedController>(
            m_config.ruleBasedTurnNoiseRadians,
            seed
        );
        std::cout << "Fixed course, random turn noise: +/- "
                  << m_config.ruleBasedTurnNoiseRadians
                  << " rad | seed: " << seed << '\n';
    } else if (m_config.trainQLearning) {
        QLearningTrainer trainer;
        const auto qTable = trainer.train(m_robot, m_PhysicsWorld, m_world);
        m_controller = std::make_unique<QLearningController>(qTable);
        std::cout << "Training complete. Active controller: Q-learning.\n";
    } else {
        m_controller = std::make_unique<HumanController>();
        std::cout << "Active controller: Human.\n";
    }

    if (!m_config.miniGameMode && !m_config.habitatMode && !m_config.battleArenaMode) {
        m_robot.reset(Vec3(0.0f, 0.0f, 0.0f), 0.0f, m_world);
    }
    m_window.CaptureMouse();

    auto lastFrameTime = std::chrono::steady_clock::now();

    while (m_running) {
        m_profiler.BeginFrame();

        m_window.PollEvents();

        const auto currentFrameTime = std::chrono::steady_clock::now();
        const std::chrono::duration<float> frameDuration = currentFrameTime - lastFrameTime;
        const float deltaTime = frameDuration.count();
        lastFrameTime = currentFrameTime;

        m_profiler.BeginUpdate();
        update(deltaTime);
        m_profiler.EndUpdate();

        m_profiler.BeginRender();
        render();
        m_profiler.EndRender();

        ++m_frame;

        if (/*m_frame >= m_config.maxFrames ||*/ m_window.ShouldClose()) {
            m_running = false;
        }

        std::this_thread::sleep_for(std::chrono::milliseconds(16));

        m_profiler.EndFrame();
    }

    std::cout << "Application stopped.\n";
}

void Application::update(float deltaTime)
{
    float speed = 20.0f;

    if (m_config.planeSimulatorMode) {
        if (m_window.IsKeyPressed(GLFW_KEY_ESCAPE)) m_running = false;
        if (m_window.WasKeyPressed(GLFW_KEY_F1) || m_window.WasKeyPressed(GLFW_KEY_TAB)) {
            m_window.ToggleMouseCapture();
        }
        m_planeSimulator.update(deltaTime, m_window);
        m_camera.SetPose(m_planeSimulator.cameraPosition(),
                         m_planeSimulator.cameraYaw(),
                         m_planeSimulator.cameraPitch());
        if (m_planeSimulator.crashed()) {
            m_window.SetTitle("Plane Simulator | Crashed - press R to restart");
        } else if (m_planeSimulator.passedGates() == 14) {
            m_window.SetTitle("Plane Simulator | Course complete! | R restart");
        } else {
            m_window.SetTitle("Plane Simulator | Gates: " + std::to_string(m_planeSimulator.passedGates()) +
                              "/14 | mouse steer | W/S speed | R restart");
        }
        m_cubeRotation += deltaTime;
        return;
    }

    if (m_WaitingForSecondWTap) {
        m_wTapTimer -= deltaTime;

        if (m_wTapTimer <= 0.0f) {
            m_WaitingForSecondWTap = false;
        }
    }

    if (m_window.WasKeyPressed(GLFW_KEY_W)) {
        if (m_WaitingForSecondWTap) {
            m_camera.SetSprinting(true);
            m_WaitingForSecondWTap = false;
        } else {
            m_WaitingForSecondWTap = true;
            m_wTapTimer = 0.25f;
        }
    }

    if (!m_window.IsKeyPressed(GLFW_KEY_W)) {
        m_camera.SetSprinting(false);
    }

    if (m_window.IsKeyPressed(GLFW_KEY_W)) {
        m_camera.MoveForward(speed * deltaTime);
    }

    if (m_window.IsKeyPressed(GLFW_KEY_S)) {
        m_camera.MoveBackward(speed * deltaTime);
    }

    if (m_window.IsKeyPressed(GLFW_KEY_D)) {
        m_camera.MoveRight(speed * deltaTime);
    }

    if (m_window.IsKeyPressed(GLFW_KEY_A)) {
        m_camera.MoveLeft(speed * deltaTime);
    }

    if (m_window.IsKeyPressed(GLFW_KEY_ESCAPE)) {
        m_running = false;
    }

    if (m_window.WasKeyPressed(GLFW_KEY_F1) || m_window.WasKeyPressed(GLFW_KEY_TAB)) {
        m_window.ToggleMouseCapture();
    }

    if (m_config.battleArenaMode) {
        m_battleArena.step(deltaTime, m_window, m_PhysicsWorld, m_world);
    } else if (m_config.habitatMode) {
        m_habitat.step(deltaTime, m_window, m_robot, m_PhysicsWorld, m_world);
    } else {
        if (m_config.basicTestMode) {
            if (m_window.WasKeyPressed(GLFW_KEY_SPACE)) {
                m_robot.jump();
            }
            if (m_window.WasKeyPressed(GLFW_KEY_B)) {
                const Vec3 position = m_robot.getPosition();
                const float rotation = m_robot.getRotation();
                const float distance = 12.0f;
                m_world.addTestObstacle(
                    Vec3(position.x + std::sin(rotation) * distance, 0.0f,
                         position.z + std::cos(rotation) * distance),
                    Vec3(2.5f, 2.5f, 2.5f)
                );
            }
            if (m_window.WasKeyPressed(GLFW_KEY_N)) {
                m_world.removeLastTestObstacle();
            }
            if (m_window.WasKeyPressed(GLFW_KEY_R)) {
                m_robot.reset(Vec3(0.0f, 0.0f, 0.0f), 0.0f, m_world);
            }
        }
        if (m_config.miniGameMode && m_window.WasKeyPressed(GLFW_KEY_R)) {
            m_miniGame.reset(m_robot, m_world);
        }

        if (!m_config.miniGameMode || !m_miniGame.isFinished()) {
            m_controller->update(deltaTime, m_window, m_robot, m_world);
        }

        m_robot.update(deltaTime, m_PhysicsWorld, m_world);

        if (m_config.miniGameMode) {
            m_miniGame.update(m_robot, m_world);
        }
    }

    if (m_window.IsMouseCaptured()) {
        Vec3 MouseDelta = m_window.GetMouseDelta();
        float sensitivity = 0.0010f;

        m_camera.Rotate(-MouseDelta.x * sensitivity, -MouseDelta.y * sensitivity);
    }

    m_cubeRotation += 1.0f * deltaTime;
}

void Application::render()
{
    glClearColor(0.1f, 0.2f, 0.3f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

    m_shader.bind();

    Mat4 TerrainModel;
    m_shader.setMat4("model", TerrainModel);
    m_shader.setVec3("color", Vec3(0.1f, 0.7f, 0.1f));
    m_shader.setVec3("lightPosition", Vec3(100.0f, 100.0f, 100.0f));

    Mat4 view = m_camera.getViewMatrix();
    m_shader.setMat4("view", view);

    int width;
    int height;

    m_window.GetWindowSize(width, height);

    float aspect = static_cast<float>(width) / static_cast<float>(height);

    Mat4 projection = Mat4::Perspective(70.0f * 3.14159265 / 180.0f, aspect, 0.1f, 1000.0f);
    m_shader.setMat4("projection", projection);

    if (m_config.planeSimulatorMode) {
        m_planeSimulator.draw(m_cube, m_sphere, m_shader);
    } else {
    m_world.draw();

    for (const Obstacle& obstacle : m_world.getObstacles()) {
        Mat4 obstacleModel = Mat4::Translation(obstacle.position.x, obstacle.position.y, obstacle.position.z) *
                             Mat4::Scale(obstacle.scale.x, obstacle.scale.y, obstacle.scale.z);

        m_shader.setMat4("model", obstacleModel);
        m_shader.setVec3(
            "color",
                (m_config.habitatMode || m_config.battleArenaMode || m_config.basicTestMode)
                ? Vec3(0.35f, 0.4f, 0.45f)
                : Vec3(0.9f, 0.2f, 0.1f)
        );

        m_cube.draw();
    }

    if (m_config.miniGameMode && !m_config.habitatMode && !m_config.battleArenaMode) {
        m_miniGame.draw(m_cube, m_sphere, m_shader);
    }

    if (!m_config.habitatMode && !m_config.battleArenaMode && !m_config.basicTestMode) {
        // Goal marker - base
        const Vec3& goal = m_world.GetGoalPosition();

    Mat4 goalBaseModel = Mat4::Translation(goal.x, goal.y + 0.3f, goal.z) *
                         Mat4::Scale(3.0f, 0.3f, 3.0f);

    m_shader.setMat4("model", goalBaseModel);
    m_shader.setVec3("color", Vec3(0.0f, 1.0f, 0.2f));

    m_cube.draw();

    // Goal marker - pillar
    Mat4 goalPillarModel = Mat4::Translation(goal.x, goal.y + 3.5f, goal.z) *
                           Mat4::Scale(0.7f, 3.2f, 0.7f);

    m_shader.setMat4("model", goalPillarModel);
    m_shader.setVec3("color", Vec3(0.0f, 1.0f, 0.2f));

    m_cube.draw();

    // Goal marker - top
    Mat4 goalTopModel = Mat4::Translation(goal.x, goal.y + 7.5f, goal.z) *
                        Mat4::Scale(1.5f, 1.5f, 1.5f);

    m_shader.setMat4("model", goalTopModel);
    m_shader.setVec3("color", Vec3(1.0f, 1.0f, 0.0f));

    m_sphere.draw();

    }

    if (m_config.battleArenaMode) {
        m_battleArena.draw();
    } else if (m_config.habitatMode) {
        m_habitat.draw(m_cube, m_sphere, m_shader);
    }

    if (!m_config.battleArenaMode) {
        m_robot.draw();

    constexpr float sensorAngles[5] = {
        -1.04719755f,
        -0.52359878f,
         0.0f,
         0.52359878f,
         1.04719755f
    };

    const auto& sensors = m_robot.getRaySensors();

    for (unsigned int i = 0; i < sensors.size(); i++) {
        const RaySensor& sensor = sensors[i];

        const Vec3 origin = sensor.GetOrigin();
        const Vec3 direction = sensor.GetDirection();
        const float rayLength = sensor.GetDistance();

        const Vec3 rayCenter = origin + direction * (rayLength * 0.5f);

        Mat4 sensorMarkerModel = Mat4::Translation(origin.x, origin.y, origin.z) *
                                 Mat4::Scale(0.15f, 0.15f, 0.15f);

        m_shader.setMat4("model", sensorMarkerModel);
        m_shader.setVec3("color", Vec3(1.0f, 1.0f, 0.0f));
        m_sphere.draw();

        Mat4 rayModel = Mat4::Translation(rayCenter.x, rayCenter.y, rayCenter.z) *
                        Mat4::RotationY(m_robot.getRotation() + sensorAngles[i]) *
                        Mat4::Scale(0.035f, 0.035f, rayLength * 0.5f);

        m_shader.setMat4("model", rayModel);

        if (sensor.HasHit()) {
            m_shader.setVec3("color", Vec3(1.0f, 0.0f, 0.0f));
        } else {
            m_shader.setVec3("color", Vec3(0.0f, 1.0f, 0.0f));
        }

        m_cube.draw();
    }
    }
    }

    m_window.SwapBuffers();
}

}
