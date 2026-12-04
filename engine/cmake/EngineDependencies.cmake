# Dépendances tierces de l'engine via CPM : Asio, nlohmann/json, Raylib (modules graphiques), pybind11 (scripting)
# Utilisé par engine/CMakeLists.txt quand l'engine est construit seul, et par le CMake du jeu.
include_guard(GLOBAL)
include(${CMAKE_CURRENT_LIST_DIR}/CPM.cmake)

# --- Asio (réseau UDP, header-only, mode standalone sans Boost) : module network
CPMAddPackage(
    NAME asio
    GITHUB_REPOSITORY chriskohlhoff/asio
    GIT_TAG asio-1-30-2
    DOWNLOAD_ONLY YES)

if(asio_ADDED AND NOT TARGET asio::asio)
    add_library(asio INTERFACE)
    add_library(asio::asio ALIAS asio)
    target_include_directories(asio SYSTEM INTERFACE ${asio_SOURCE_DIR}/asio/include)
    target_compile_definitions(asio INTERFACE ASIO_STANDALONE ASIO_NO_DEPRECATED)
    find_package(Threads REQUIRED)
    target_link_libraries(asio INTERFACE Threads::Threads)
    if(WIN32)
        target_compile_definitions(asio INTERFACE _WIN32_WINNT=0x0A00)
        target_link_libraries(asio INTERFACE ws2_32 mswsock)
    endif()
endif()

# --- nlohmann/json (parser des fichiers JSON, header-only) : noyau
CPMAddPackage(
    NAME nlohmann_json
    GITHUB_REPOSITORY nlohmann/json
    VERSION 3.11.3
    OPTIONS "JSON_BuildTests OFF" "JSON_Install OFF")

# --- Raylib (fenêtre, rendu 2D, entrées, audio) : modules render, audio, input, ui
if(ENGINE_BUILD_GRAPHICS)
    CPMAddPackage(
        NAME raylib
        GITHUB_REPOSITORY raysan5/raylib
        GIT_TAG 5.5
        OPTIONS
            "BUILD_SHARED_LIBS OFF"
            "BUILD_EXAMPLES OFF"
            "CUSTOMIZE_BUILD OFF")
endif()

# --- pybind11 (binding C++ <-> Python + interpréteur embarqué) : module scripting
# Les en-têtes et la bibliothèque Python viennent du système (python3-dev).
if(ENGINE_BUILD_SCRIPTING)
    set(PYBIND11_FINDPYTHON ON)
    CPMAddPackage(
        NAME pybind11
        GITHUB_REPOSITORY pybind/pybind11
        GIT_TAG v2.13.6
        OPTIONS "PYBIND11_TEST OFF" "PYBIND11_INSTALL OFF")
endif()
