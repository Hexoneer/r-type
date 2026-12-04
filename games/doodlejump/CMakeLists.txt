# Doodle Jump : le binaire d'un jeu fait uniquement de JSON et de scripts Python (main.cpp : 3 lignes).
#   Depuis le CMake de R-Type : add_subdirectory(games/doodlejump), après l'engine.
#   Seul :  cmake -S games/doodlejump -B build-doodle && cmake --build build-doodle -j2
#   Lancer : ./doodle-jump            (binaire déposé à la racine du dépôt ; ou ./doodle-jump <dossier du jeu>)
cmake_minimum_required(VERSION 3.20)

if(NOT TARGET engine_runtime)
    # Construit seul : on prend l'engine comme dépendance (ses bibliothèques Raylib, pybind11... incluses)
    project(DoodleJump LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release)
    endif()
    get_filename_component(REPO_ROOT ${CMAKE_CURRENT_SOURCE_DIR}/../.. ABSOLUTE)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${REPO_ROOT})
    foreach(config ${CMAKE_CONFIGURATION_TYPES})
        string(TOUPPER ${config} CONFIG_UPPER)
        set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${REPO_ROOT})
    endforeach()
    set(ENGINE_BUILD_GRAPHICS ON)
    set(ENGINE_BUILD_SCRIPTING ON)
    set(ENGINE_BUILD_TESTS OFF)
    set(ENGINE_OUTPUT_DIR ${REPO_ROOT} CACHE PATH "" FORCE)
    include(${REPO_ROOT}/engine/cmake/EngineDependencies.cmake)
    add_subdirectory(${REPO_ROOT}/engine engine)
endif()

add_executable(doodle-jump src/main.cpp)
target_link_libraries(doodle-jump PRIVATE engine_runtime engine_warnings)
# Dossier du jeu quand on n'en donne pas à l'exécutable
target_compile_definitions(doodle-jump PRIVATE DOODLE_GAME_DIR="${CMAKE_CURRENT_SOURCE_DIR}")
# libshared_network.so (module réseau de l'engine) est cherchée à côté de l'exécutable
if(NOT WIN32)
    set_target_properties(doodle-jump PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
endif()
