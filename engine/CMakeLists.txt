# ---------------------------------------------------------------------------
# Engine : un module = une bibliothèque statique (modularité "link-time" du sujet)
# Ne connaît aucun jeu. Construit seul (cmake -S engine -B build-engine) ou depuis le CMake d'un jeu
# (add_subdirectory(engine)), qui lie ensuite les modules dont il a besoin : engine_core, engine_render...
# ---------------------------------------------------------------------------
cmake_minimum_required(VERSION 3.20)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    project(Engine LANGUAGES CXX)
    set(CMAKE_CXX_STANDARD 20)
    set(CMAKE_CXX_STANDARD_REQUIRED ON)
    set(CMAKE_CXX_EXTENSIONS OFF)
    set(CMAKE_EXPORT_COMPILE_COMMANDS ON)
    if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
        set(CMAKE_BUILD_TYPE Release)
    endif()
    set(ENGINE_STANDALONE ON)
endif()

# Un jeu sans fenêtre (un serveur) se passe de Raylib : -DENGINE_BUILD_GRAPHICS=OFF
option(ENGINE_BUILD_GRAPHICS "Build the render, audio, input and ui modules (Raylib)" ON)
option(ENGINE_BUILD_SCRIPTING "Build the Python scripting modules (pybind11)" ON)
# Dossier de la bibliothèque dynamique du réseau (à côté des exécutables du jeu)
set(ENGINE_OUTPUT_DIR ${CMAKE_BINARY_DIR} CACHE PATH "Where the shared library of the network module is written")

if(ENGINE_STANDALONE)
    include(${CMAKE_CURRENT_SOURCE_DIR}/cmake/EngineDependencies.cmake)
endif()

# Warnings de tous les modules
add_library(engine_warnings INTERFACE)
if(MSVC)
    target_compile_options(engine_warnings INTERFACE /W4 /utf-8)
else()
    target_compile_options(engine_warnings INTERFACE -Wall -Wextra)
endif()

#   engine_add_module(<nom> DIR <dossier> [DEPS <modules>...] [LIBS <libs tierces>...] [EXCLUDE <regex>])
# Les includes sont "à plat" (#include "Entity.hpp") : chaque dossier de headers est exposé.
function(engine_add_module name)
    cmake_parse_arguments(MOD "" "DIR;EXCLUDE" "DEPS;LIBS" ${ARGN})
    set(root ${CMAKE_CURRENT_SOURCE_DIR}/${MOD_DIR})

    file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${root}/*.cpp)
    # Sources construites ailleurs (UdpSocket.cpp : bibliothèque dynamique du réseau)
    if(MOD_EXCLUDE)
        list(FILTER sources EXCLUDE REGEX "${MOD_EXCLUDE}")
    endif()
    file(GLOB_RECURSE headers CONFIGURE_DEPENDS ${root}/*.hpp)
    set(include_dirs)
    foreach(header ${headers})
        get_filename_component(dir ${header} DIRECTORY)
        list(APPEND include_dirs ${dir})
    endforeach()
    list(REMOVE_DUPLICATES include_dirs)

    add_library(engine_${name} STATIC ${sources})
    target_include_directories(engine_${name} PUBLIC ${include_dirs})
    target_link_libraries(engine_${name} PUBLIC ${MOD_DEPS} ${MOD_LIBS} PRIVATE engine_warnings)

    set(ENGINE_MODULES ${ENGINE_MODULES} engine_${name} PARENT_SCOPE)
endfunction()

# Socket UDP du module réseau : bibliothèque DYNAMIQUE
#   Linux : libshared_network.so, Windows : shared_network.dll (+ .lib d'import)
add_library(engine_network_socket SHARED ${CMAKE_CURRENT_SOURCE_DIR}/modules/network/UdpSocket.cpp)
target_include_directories(engine_network_socket PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/modules/network)
target_link_libraries(engine_network_socket PUBLIC asio::asio PRIVATE engine_warnings)
# ENGINE_NETWORK_BUILD : NetworkExport.hpp exporte les symboles (dllexport) au lieu de les importer
target_compile_definitions(engine_network_socket PRIVATE ENGINE_NETWORK_BUILD)
set_target_properties(engine_network_socket PROPERTIES
    OUTPUT_NAME shared_network
    # Seuls les symboles marqués ENGINE_NETWORK_API sont exportés (même comportement que MSVC)
    CXX_VISIBILITY_PRESET hidden
    VISIBILITY_INLINES_HIDDEN ON
    RUNTIME_OUTPUT_DIRECTORY ${ENGINE_OUTPUT_DIR}
    LIBRARY_OUTPUT_DIRECTORY ${ENGINE_OUTPUT_DIR})
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} CONFIG_UPPER)
    set_target_properties(engine_network_socket PROPERTIES
        RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${ENGINE_OUTPUT_DIR}
        LIBRARY_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${ENGINE_OUTPUT_DIR})
endforeach()
install(TARGETS engine_network_socket RUNTIME DESTINATION . LIBRARY DESTINATION .)

# Noyau : ECS, événements, ressources, systèmes, scènes, temps, Engine
engine_add_module(core DIR core LIBS nlohmann_json::nlohmann_json)

# Modules sans fenêtre (client et serveur)
# Réseau : sérialisation binaire, format des paquets, séquences et fiabilité ; le socket UDP est
# dans la bibliothèque dynamique engine_network_socket
engine_add_module(network DIR modules/network DEPS engine_core LIBS asio::asio engine_network_socket
                  EXCLUDE "/UdpSocket\\.cpp$")
engine_add_module(physics DIR modules/physics DEPS engine_core)

# Modules graphiques (Raylib : fenêtre, rendu 2D, entrées, audio)
if(ENGINE_BUILD_GRAPHICS)
    engine_add_module(render DIR modules/render DEPS engine_core LIBS raylib)
    engine_add_module(audio  DIR modules/audio  DEPS engine_core LIBS raylib)
    engine_add_module(input  DIR modules/input  DEPS engine_core LIBS raylib)
    # Écrans décrits en JSON (boutons, sliders, champs, listes), dessinés avec le rendu, pilotés par les entrées
    engine_add_module(ui     DIR modules/ui     DEPS engine_core engine_render engine_input)
endif()
# Scripting : interpréteur Python embarqué (pybind11)
if(ENGINE_BUILD_SCRIPTING)
    engine_add_module(scripting DIR modules/scripting DEPS engine_core LIBS pybind11::embed)
    # Module Python `ui` : les écrans du module UI depuis les scripts
    if(TARGET engine_ui)
        engine_add_module(ui_scripting DIR modules/ui_scripting DEPS engine_ui engine_scripting)
    endif()
    # Module Python `ecs` et composants JSON du moteur : un jeu entièrement en JSON et en scripts
    if(TARGET engine_render AND TARGET engine_input AND TARGET engine_audio)
        engine_add_module(ecs_scripting DIR modules/ecs_scripting
                          DEPS engine_scripting engine_render engine_input engine_audio engine_physics)
        # Lance un jeu qui n'est que du JSON et du Python (game.json) : un exécutable, engine-run, sans C++ de jeu
        engine_add_module(runtime DIR modules/runtime
                          DEPS engine_ecs_scripting engine_scripting engine_render engine_input engine_audio engine_physics engine_core)
        add_executable(engine-run runner/main.cpp)
        target_include_directories(engine-run PRIVATE modules/runtime)
        target_link_libraries(engine-run PRIVATE engine_runtime engine_warnings)
        set_target_properties(engine-run PROPERTIES RUNTIME_OUTPUT_DIRECTORY ${ENGINE_OUTPUT_DIR})
        if(NOT WIN32)
            # libshared_network.so (module réseau) est cherchée à côté de l'exécutable
            set_target_properties(engine-run PROPERTIES BUILD_RPATH "$ORIGIN" INSTALL_RPATH "$ORIGIN")
        endif()
        install(TARGETS engine-run RUNTIME DESTINATION .)
    endif()
endif()

# engine regroupe tout ce qui est construit ; un jeu peut aussi ne lier que les modules dont il a besoin
add_library(engine INTERFACE)
target_link_libraries(engine INTERFACE ${ENGINE_MODULES})

# Tests de l'engine (engine/tests) : par défaut seulement quand il est construit seul ; un jeu les active avec
# ENGINE_BUILD_TESTS (et appelle enable_testing() avant add_subdirectory(engine))
option(ENGINE_BUILD_TESTS "Build the tests of the engine" ${ENGINE_STANDALONE})
if(ENGINE_BUILD_TESTS)
    if(ENGINE_STANDALONE)
        enable_testing()
    endif()
    add_subdirectory(tests)
endif()
