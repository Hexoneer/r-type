cmake_minimum_required(VERSION 3.20)
project(R-Type LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release)
endif()

# Le serveur n'a besoin ni de Raylib ni du rendu/audio/input : -DRTYPE_BUILD_CLIENT=OFF (CI, Docker)
option(RTYPE_BUILD_SERVER "Construire r-type_server" ON)
option(RTYPE_BUILD_CLIENT "Construire r-type_client (Raylib)" ON)
# Déclaré avant l'inclusion de SystemDeps.cmake : l'installation automatique
# des paquets (apt/dnf/pacman/winget) en dépend dès le premier configure
option(RTYPE_BUILD_DOCS "Add the 'docs' target when Doxygen is installed" ON)
# Scripting Python embarqué (pybind11 + en-têtes Python) : -DRTYPE_BUILD_SCRIPTING=OFF pour s'en passer
option(RTYPE_BUILD_SCRIPTING "Construire le module de scripting Python (pybind11)" ON)

# Binaires r-type_server / r-type_client déposés à la racine (aussi avec MSVC, sans sous-dossier Debug/Release)
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR})
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} CONFIG_UPPER)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${CMAKE_SOURCE_DIR})
endforeach()

# Warnings communs à tous les targets (appliqués via rtype_warnings)
add_library(rtype_warnings INTERFACE)
if(MSVC)
    target_compile_options(rtype_warnings INTERFACE /W4 /utf-8)
else()
    target_compile_options(rtype_warnings INTERFACE -Wall -Wextra)
endif()

# Modules de l'engine construits : le serveur se passe des modules graphiques, le scripting suit
# l'option du jeu (lus par les dépendances de l'engine et par engine/CMakeLists.txt)
set(ENGINE_BUILD_GRAPHICS ${RTYPE_BUILD_CLIENT})
set(ENGINE_BUILD_SCRIPTING ${RTYPE_BUILD_SCRIPTING})

# Paquets système manquants (git, doxygen, en-têtes OpenGL/X11 sous Linux, python sous Windows...)
# installés automatiquement : Linux via apt/dnf/pacman (sudo), Windows via winget
include(cmake/SystemDeps.cmake)

# Dépendances tierces via CPM : celles de l'engine (engine/cmake/) puis celles du jeu (cmake/)
include(cmake/Dependencies.cmake)


# ---------------------------------------------------------------------------
# Engine (engine/CMakeLists.txt) : ne connaît pas R-Type, construit aussi seul (cmake -S engine -B build-engine)
# ---------------------------------------------------------------------------
# libshared_network.so / shared_network.dll à côté des exécutables
set(ENGINE_OUTPUT_DIR ${CMAKE_SOURCE_DIR} CACHE PATH "" FORCE)
# Les tests de l'engine (engine/tests) suivent ceux du jeu ; enable_testing() avant, pour que CTest les voie
option(RTYPE_BUILD_TESTS "Construire les tests et le benchmark" ON)
set(ENGINE_BUILD_TESTS ${RTYPE_BUILD_TESTS})
if(RTYPE_BUILD_TESTS)
    enable_testing()
endif()
add_subdirectory(engine)


# ---------------------------------------------------------------------------
# Jeu : R-Type (un serveur autoritaire + un client graphique)
#   rtype_add_game_binary(<cible> <dossier> <libs...>) : ignoré tant qu'il n'y a pas de .cpp dans src/
# ---------------------------------------------------------------------------
function(rtype_add_game_binary target dir)
    file(GLOB_RECURSE sources CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/${dir}/src/*.cpp)
    if(NOT sources)
        message(STATUS "${target} : aucun .cpp dans ${dir}/src, target ignoré")
        return()
    endif()
    add_executable(${target} ${sources})
    target_include_directories(${target} PRIVATE ${CMAKE_SOURCE_DIR}/${dir}/src)
    target_link_libraries(${target} PRIVATE ${ARGN} rtype_warnings)
    # Linux/macOS : les bibliothèques dynamiques (libshared_network.so) sont cherchées à côté de l'exécutable
    if(NOT WIN32)
        if(APPLE)
            set(origin @loader_path)
        else()
            set(origin $ORIGIN)
        endif()
        set_target_properties(${target} PROPERTIES BUILD_RPATH "${origin}" INSTALL_RPATH "${origin}")
    endif()
    install(TARGETS ${target} RUNTIME DESTINATION .)
endfunction()

# -------------------
#
# DOCUMENTATION
#
# -------------------
# (option RTYPE_BUILD_DOCS déclarée en tête : SystemDeps.cmake en dépend)
if(RTYPE_BUILD_DOCS)
    find_package(Doxygen QUIET)
    find_package(Python3 COMPONENTS Interpreter QUIET)

    if(NOT DOXYGEN_FOUND)
        if(WIN32)
            set(RTYPE_DOCS_DOXYGEN_HINT "winget install DimitriVanHeesch.Doxygen")
        else()
            set(RTYPE_DOCS_DOXYGEN_HINT "sudo apt install doxygen graphviz")
        endif()
        message(
            STATUS
            "Doxygen not found: 'docs' target disabled "
            "(install it with: ${RTYPE_DOCS_DOXYGEN_HINT})"
        )
    endif()

    if(NOT Python3_FOUND)
        if(WIN32)
            set(RTYPE_DOCS_PYTHON_HINT "winget install Python.Python.3.13")
        else()
            set(RTYPE_DOCS_PYTHON_HINT "sudo apt install python3 python3-venv")
        endif()
        message(
            FATAL_ERROR
            "Python 3 is required to configure with RTYPE_BUILD_DOCS=ON.\n"
            "  Install it: ${RTYPE_DOCS_PYTHON_HINT}\n"
            "  Or disable: cmake -S . -B build -DRTYPE_BUILD_DOCS=OFF"
        )
    endif()

    # --- Python toolchain (Sphinx, Breathe, Exhale, MyST, Furo) ----------------
    # The venv lives at the repository root (.venv/, gitignored) and is
    # bootstrapped automatically: once when missing, and again whenever
    # docs/requirements.txt changes.
    set(RTYPE_DOCS_VENV   ${CMAKE_SOURCE_DIR}/.venv)
    # Layout du venv : bin/ sur Linux, Scripts/ sur Windows
    if(WIN32)
        set(RTYPE_DOCS_PYTHON ${RTYPE_DOCS_VENV}/Scripts/python.exe)
    else()
        set(RTYPE_DOCS_PYTHON ${RTYPE_DOCS_VENV}/bin/python)
    endif()
    set(RTYPE_DOCS_STAMP  ${RTYPE_DOCS_VENV}/.pip-stamp)

    # Diagrammes de docs/architecture.md : chemin absolu vers dot, indépendant du
    # PATH (une session ouverte avant l'installation de Graphviz ne le voit pas).
    set(RTYPE_DOCS_SPHINX_ARGS)
    if(DOXYGEN_DOT_EXECUTABLE)
        list(APPEND RTYPE_DOCS_SPHINX_ARGS -D graphviz_dot=${DOXYGEN_DOT_EXECUTABLE})
    endif()

    add_custom_command(
        OUTPUT ${RTYPE_DOCS_STAMP}
        DEPENDS ${CMAKE_SOURCE_DIR}/docs/requirements.txt
        COMMAND ${Python3_EXECUTABLE} -m venv ${RTYPE_DOCS_VENV}
        COMMAND ${RTYPE_DOCS_PYTHON} -m pip install -q -r ${CMAKE_SOURCE_DIR}/docs/requirements.txt
        COMMAND ${CMAKE_COMMAND} -E touch ${RTYPE_DOCS_STAMP}
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Bootstrapping the docs Python venv (first run or requirements changed)"
        VERBATIM
    )

    # --- 'docs' target ----------------------------------------------------------
    # DEPENDS guarantees the venv first, then the commands run in order,
    # stopping at the first failure.
    add_custom_target(
        docs
        DEPENDS ${RTYPE_DOCS_STAMP}
        # None of doxygen, exhale or breathe delete removed files from their
        # output directories, and breathe caches the previous run's XML file
        # set: wipe all of them before regenerating, so every build is rebuilt
        # from the current sources only (deterministic, slightly slower).
        # (docs/html is Doxygen's own text-only HTML byproduct, see doxygen.md)
        COMMAND ${CMAKE_COMMAND} -E rm -rf ${CMAKE_SOURCE_DIR}/docs/xml ${CMAKE_SOURCE_DIR}/docs/api ${CMAKE_SOURCE_DIR}/docs/_build ${CMAKE_SOURCE_DIR}/docs/html
        COMMAND ${DOXYGEN_EXECUTABLE} ${CMAKE_SOURCE_DIR}/docs/Doxyfile
        COMMAND ${RTYPE_DOCS_PYTHON} -m sphinx -M html ${CMAKE_SOURCE_DIR}/docs ${CMAKE_SOURCE_DIR}/docs/_build ${RTYPE_DOCS_SPHINX_ARGS}
        COMMAND ${CMAKE_COMMAND} -E echo "Docs built: docs/_build/html/index.html — or serve it: cmake --build build --target serve-docs"
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Generating the documentation site (docs/_build/html/index.html)"
    )

    # --- 'serve-docs' target ---------------------------------------------------
    # Rebuilds the site (DEPENDS docs) then serves it on localhost:8000.
    # Blocking by design: the command runs until Ctrl+C.
    add_custom_target(
        serve-docs
        DEPENDS docs
        COMMAND ${Python3_EXECUTABLE} -m http.server 8000 --directory ${CMAKE_SOURCE_DIR}/docs/_build/html
        WORKING_DIRECTORY ${CMAKE_SOURCE_DIR}
        COMMENT "Serving the documentation site on http://localhost:8000 (Ctrl+C to stop)"
    )
endif()


# Code partagé client/serveur (protocole binaire sur le module réseau de l'engine) : statique
#   #include "protocol/Messages.hpp"
set(RTYPE_SHARED_DIR ${CMAKE_SOURCE_DIR}/games/rtype/shared)
file(GLOB_RECURSE RTYPE_SHARED_SOURCES CONFIGURE_DEPENDS ${RTYPE_SHARED_DIR}/*.cpp)
add_library(rtype_shared STATIC ${RTYPE_SHARED_SOURCES})
target_include_directories(rtype_shared PUBLIC ${RTYPE_SHARED_DIR})
target_link_libraries(rtype_shared PUBLIC engine_network asio::asio magic_enum::magic_enum nlohmann_json::nlohmann_json PRIVATE rtype_warnings)

# Serveur sans graphisme : uniquement le noyau, le réseau et la physique
if(RTYPE_BUILD_SERVER)
    set(RTYPE_SERVER_MODULES engine_core engine_network engine_physics)
    # Les règles du jeu (vagues, tirs, déplacements...) sont écrites en Python : pas de serveur sans scripting
    if(NOT TARGET engine_scripting)
        message(FATAL_ERROR "The server runs its game rules as Python scripts (games/rtype/scripts/*.py): it needs "
                            "-DRTYPE_BUILD_SCRIPTING=ON (pybind11, python3-dev), or build only the client with "
                            "-DRTYPE_BUILD_SERVER=OFF")
    endif()
    list(APPEND RTYPE_SERVER_MODULES engine_scripting)
    rtype_add_game_binary(r-type_server games/rtype/server rtype_shared ${RTYPE_SERVER_MODULES}
                          picosha2::picosha2 nlohmann_json::nlohmann_json)
    # Dossier du jeu (assets, scenes, ui, json) où le serveur se place au démarrage, d'où qu'il soit lancé
    if(TARGET r-type_server)
        target_compile_definitions(r-type_server PRIVATE RTYPE_GAME_DIR="${CMAKE_SOURCE_DIR}/games/rtype")
    endif()
    # Base de comptes : chemin absolu dans les sources pour le développement ; une release la met à côté du serveur
    # (-DRTYPE_ACCOUNTS_FILE=accounts.json : relatif au dossier du jeu, où le serveur se place au démarrage)
    set(RTYPE_ACCOUNTS_FILE "${CMAKE_SOURCE_DIR}/games/rtype/server/src/auth/db/accounts.json" CACHE STRING
        "Account database of r-type_server (relative: to the game folder)")
    if(TARGET r-type_server)
        target_compile_definitions(r-type_server PRIVATE RTYPE_ACCOUNTS_FILE="${RTYPE_ACCOUNTS_FILE}")
    endif()
    if(TARGET r-type_server)
        target_compile_definitions(r-type_server PRIVATE RTYPE_SCRIPTING)
        # Scripts Python (games/rtype/scripts/*.py) importés à l'exécution depuis le dossier du jeu
        install(DIRECTORY games/rtype/scripts DESTINATION .)
        install(DIRECTORY games/rtype/scenes DESTINATION .)
    endif()
    # Entités (stats lues par le serveur, apparence par le client), chemin relatif au dossier de lancement
    install(FILES games/rtype/entities.json games/rtype/game.json games/rtype/rules.json DESTINATION .)
endif()

if(RTYPE_BUILD_CLIENT)
    rtype_add_game_binary(r-type_client games/rtype/client rtype_shared engine)
    if(TARGET r-type_client)
        target_compile_definitions(r-type_client PRIVATE RTYPE_GAME_DIR="${CMAKE_SOURCE_DIR}/games/rtype")
    endif()
    # Chat vocal : capture/lecture (RtAudio) et codec de la voix (Opus)
    if(TARGET r-type_client)
        target_link_libraries(r-type_client PRIVATE RtAudio::rtaudio Opus::opus)
    endif()
    if(TARGET r-type_client AND TARGET engine_scripting)
        target_compile_definitions(r-type_client PRIVATE RTYPE_SCRIPTING)
        # Scripts du client (games/rtype/scripts/client/*.py) lancés depuis son terminal
        install(DIRECTORY games/rtype/scripts DESTINATION .)
    endif()
    # Sprites (assets/sprites/*.gif) chargés à l'exécution par le RessourceManager
    install(DIRECTORY games/rtype/assets DESTINATION .)
    # Écrans du module UI (ui/theme.json et un fichier par écran)
    install(DIRECTORY games/rtype/ui DESTINATION .)
    # Scènes (scenes/*.json) : musique du menu et du niveau, lues par le client
    install(DIRECTORY games/rtype/scenes DESTINATION .)
    # Entités : l'apparence de chaque sorte d'entité annoncée par le serveur
    install(FILES games/rtype/entities.json games/rtype/visuals.json games/rtype/rules.json DESTINATION .)
endif()

# ---------------------------------------------------------------------------
# Jeu : Doodle Jump (games/doodlejump) : que du JSON et des scripts Python, lancés par un main.cpp de 3 lignes
# ---------------------------------------------------------------------------
option(RTYPE_BUILD_DOODLE "Construire doodle-jump (jeu en JSON et Python)" ON)
if(RTYPE_BUILD_DOODLE AND TARGET engine_runtime)
    add_subdirectory(games/doodlejump)
endif()

# ---------------------------------------------------------------------------
# Tests (CTest) et benchmark : -DRTYPE_BUILD_TESTS=OFF pour les désactiver
#   cmake --build build && ctest --test-dir build --output-on-failure
#   (générateur Visual Studio : ajouter --config Release au build et -C Release à ctest)
# ---------------------------------------------------------------------------
if(RTYPE_BUILD_TESTS)
    add_subdirectory(games/rtype/tests) # les tests de R-Type (ceux de l'engine : engine/tests, ajoutés avec lui)
endif()
