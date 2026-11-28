cmake_minimum_required(VERSION 3.20)

project(Game_Engine72)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

if(APPLE)
    find_package(glfw3 3.5 REQUIRED
        PATHS /usr/local/Cellar/glfw/3.5.1/lib/cmake
    )
elseif(UNIX)
    find_package(glfw3 3.5 REQUIRED
        PATHS "$ENV{HOME}/.local/opt/glfw/lib/cmake/glfw3"
    )
elseif(WIN32)
    find_package(glfw3 3.5 REQUIRED)
endif()

add_executable(Game_Engine72
    src/Engine/Application.cpp
    src/Engine/main.cpp
    src/Engine/Window/Window.cpp
    src/Engine/Physics/PhysicsWorld.cpp
    src/Engine/Renderer/Mesh.cpp
    src/Engine/Renderer/Primitives.cpp
    src/Engine/Renderer/Shader.cpp
    src/Engine/Renderer/Camera.cpp
    src/Engine/World/Terrain.cpp
    src/Engine/World/World.cpp
    src/Engine/World/WorldObject.cpp
    src/Engine/World/Robot.cpp
    src/Engine/World/MiniGameMode.cpp
    src/Engine/World/HabitatMode.cpp
    src/Engine/World/BattleArenaMode.cpp
    src/Engine/World/PlaneSimulator.cpp
    src/Engine/Sensors/Ray.cpp
    src/Engine/Sensors/RaySensor.cpp
    src/Engine/Debug/Profiler.cpp
    src/Engine/Procedural/PerlinNoise.cpp
    src/Engine/Controllers/HumanController.cpp
    src/Engine/Controllers/RuleBasedController.cpp
    src/Engine/Controllers/NeuralNetworkController.cpp
    src/Engine/Controllers/GeneticAlgorithm.cpp
    src/Engine/Controllers/QLearningController.cpp
    src/Engine/Controllers/QLearningTrainer.cpp
    third_party/glad/src/gl.c
)

target_include_directories(Game_Engine72 PRIVATE
    src
    third_party/glad/include
)

target_link_libraries(Game_Engine72 PRIVATE
    glfw
)
