# Tests de R-Type : un exécutable par fichier, lancés par CTest. Ceux de l'engine sont dans engine/tests.
# Les binaires vont dans <build>/tests (pas à la racine comme r-type_server / r-type_client).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} CONFIG_UPPER)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${CMAKE_BINARY_DIR}/tests)
endforeach()

set(RTYPE_DIR ${CMAKE_SOURCE_DIR}/games/rtype)
set(RTYPE_SERVER_SRC ${RTYPE_DIR}/server/src)
set(RTYPE_CLIENT_SRC ${RTYPE_DIR}/client/src)
# TestUtils.hpp (CHECK) vient des tests de l'engine
set(TESTS_INCLUDE ${CMAKE_CURRENT_SOURCE_DIR} ${CMAKE_SOURCE_DIR}/engine/tests)

# Fenêtre Raylib réelle : dessine un sprite des assets via RaylibRenderer et compte les pixels affichés.
# Il faut un écran (ou `xvfb-run ctest`) ; sans écran le test est ignoré (code 77).
if(TARGET engine_render)
    add_executable(test_render_window test_render_window.cpp)
    target_include_directories(test_render_window PRIVATE ${TESTS_INCLUDE})
    target_compile_definitions(test_render_window PRIVATE
        RTYPE_ASSETS_DIR="${RTYPE_DIR}/assets")
    target_link_libraries(test_render_window PRIVATE engine_render engine_core rtype_warnings)
    add_test(NAME render_window COMMAND test_render_window)
    set_tests_properties(render_window PROPERTIES SKIP_RETURN_CODE 77)
endif()

# Entrées : les actions et les touches par défaut de R-Type (l'engine n'en lie aucune), avec un faux périphérique
if(TARGET engine_input)
    add_executable(test_input test_input.cpp ${RTYPE_CLIENT_SRC}/Controls/Controls.cpp)
    target_include_directories(test_input PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
    target_link_libraries(test_input PRIVATE engine_ui engine_input engine_core rtype_warnings)
    add_test(NAME input COMMAND test_input)
endif()

# LifeSystem du serveur écrit en Python : le vrai composant Life + les bindings R-Type + scripts/life_system.py
if(TARGET engine_scripting)
    add_executable(test_script_life test_script_life.cpp ${RTYPE_SERVER_SRC}/scripting/RTypeBindings.cpp)
    target_include_directories(test_script_life PRIVATE ${TESTS_INCLUDE} ${RTYPE_SERVER_SRC})
    target_compile_definitions(test_script_life PRIVATE RTYPE_SCRIPTING RTYPE_SCRIPTS_DIR="${RTYPE_DIR}/scripts")
    target_link_libraries(test_script_life PRIVATE engine_scripting engine_core engine_physics rtype_warnings)
    add_test(NAME script_life COMMAND test_script_life)
endif()

# Systèmes Logic du serveur écrits en Python (scripts/*.py) face au vrai gamelogic
if(TARGET engine_scripting)
    add_executable(test_script_game test_script_game.cpp
        ${RTYPE_SERVER_SRC}/scripting/RTypeBindings.cpp
        ${RTYPE_SERVER_SRC}/scripting/GameBindings.cpp
        ${RTYPE_SERVER_SRC}/GameLogic/gamelogic.cpp
        ${RTYPE_SERVER_SRC}/Log.cpp
        ${RTYPE_SERVER_SRC}/components/ComponentsRegistration.cpp)
    target_include_directories(test_script_game PRIVATE ${TESTS_INCLUDE} ${RTYPE_SERVER_SRC})
    target_compile_definitions(test_script_game PRIVATE RTYPE_SCRIPTING
        RTYPE_SCRIPTS_DIR="${RTYPE_DIR}/scripts"
        RTYPE_ENTITIES_FILE="${RTYPE_DIR}/entities.json"
        RTYPE_SCENE_FILE="${RTYPE_DIR}/scenes/level1.json")
    target_link_libraries(test_script_game PRIVATE engine_scripting engine_core engine_physics rtype_shared rtype_warnings)
    add_test(NAME script_game COMMAND test_script_game)
endif()

# Les règles d'une room (rules.json) : valeurs, difficultés, valeurs du client rendues valides, Connect et RoomList
add_executable(test_rules test_rules.cpp)
target_include_directories(test_rules PRIVATE ${TESTS_INCLUDE})
target_compile_definitions(test_rules PRIVATE RTYPE_RULES_FILE="${RTYPE_DIR}/rules.json")
target_link_libraries(test_rules PRIVATE rtype_shared rtype_warnings)
add_test(NAME rules COMMAND test_rules)

# Le serveur dit au client si son compte est admin : AuthResultMsg::admin
add_executable(test_auth_admin test_auth_admin.cpp)
target_include_directories(test_auth_admin PRIVATE ${TESTS_INCLUDE})
target_link_libraries(test_auth_admin PRIVATE rtype_shared rtype_warnings)
add_test(NAME auth_admin COMMAND test_auth_admin)

# Les options de r-type_server et r-type_client (shared/CommandLine.hpp)
add_executable(test_command_line test_command_line.cpp)
target_include_directories(test_command_line PRIVATE ${TESTS_INCLUDE} ${RTYPE_DIR}/shared)
target_link_libraries(test_command_line PRIVATE rtype_warnings)
add_test(NAME command_line COMMAND test_command_line)

# Meilleurs scores des comptes (AccountStore) et message Scoreboard, réglages des comptes
foreach(name scoreboard settings)
    add_executable(test_${name} test_${name}.cpp ${RTYPE_SERVER_SRC}/auth/AccountStore.cpp ${RTYPE_SERVER_SRC}/Log.cpp)
    target_include_directories(test_${name} PRIVATE ${TESTS_INCLUDE} ${RTYPE_SERVER_SRC})
    target_link_libraries(test_${name} PRIVATE rtype_shared picosha2::picosha2 nlohmann_json::nlohmann_json rtype_warnings)
    add_test(NAME ${name} COMMAND test_${name})
endforeach()

# Fichier de réglages du client (options et dernier username) : sans Raylib, seulement la lecture/écriture du JSON
add_executable(test_local_settings test_local_settings.cpp ${RTYPE_CLIENT_SRC}/Menu/LocalSettings.cpp)
target_include_directories(test_local_settings PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
target_link_libraries(test_local_settings PRIVATE rtype_shared nlohmann_json::nlohmann_json rtype_warnings)
add_test(NAME local_settings COMMAND test_local_settings)

# Sélection des niveaux : le niveau dans Connect, ConnectAck et RoomList, et la liste des niveaux (scenes/levels.json)
add_executable(test_levels test_levels.cpp)
target_include_directories(test_levels PRIVATE ${TESTS_INCLUDE})
target_compile_definitions(test_levels PRIVATE
    RTYPE_LEVEL_LIST="${RTYPE_DIR}/scenes/levels.json"
    RTYPE_SOURCE_DIR="${RTYPE_DIR}")
target_link_libraries(test_levels PRIVATE rtype_shared engine_core rtype_warnings)
add_test(NAME levels COMMAND test_levels)

# Apparence des entités côté client (le "sprite" de entities.json), sans Raylib
add_executable(test_entity_looks test_entity_looks.cpp ${RTYPE_CLIENT_SRC}/network/EntityLooks.cpp)
target_include_directories(test_entity_looks PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
target_compile_definitions(test_entity_looks PRIVATE RTYPE_ENTITIES_FILE="${RTYPE_DIR}/entities.json")
target_link_libraries(test_entity_looks PRIVATE rtype_shared nlohmann_json::nlohmann_json rtype_warnings)
add_test(NAME entity_looks COMMAND test_entity_looks)

# Resynchronisation périodique (WorldSync) : le message, les morceaux remis ensemble et les corrections du client, sans Raylib
add_executable(test_world_sync test_world_sync.cpp ${RTYPE_CLIENT_SRC}/network/WorldSyncTracker.cpp)
target_include_directories(test_world_sync PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
target_link_libraries(test_world_sync PRIVATE rtype_shared rtype_warnings)
add_test(NAME world_sync COMMAND test_world_sync)

# Ce que le client dessine autour des entités (visuals.json) : police, couleurs, explosions, étoiles
if(TARGET engine_render)
    add_executable(test_visuals test_visuals.cpp ${RTYPE_CLIENT_SRC}/Visuals/Visuals.cpp)
    target_include_directories(test_visuals PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
    target_compile_definitions(test_visuals PRIVATE RTYPE_VISUALS_FILE="${RTYPE_DIR}/visuals.json")
    target_link_libraries(test_visuals PRIVATE engine_render engine_core nlohmann_json::nlohmann_json rtype_warnings)
    add_test(NAME visuals COMMAND test_visuals)
endif()

# Le menu de R-Type sur les écrans du module UI (ui/*.json)
if(TARGET engine_ui)
    add_executable(test_menu_ui test_menu_ui.cpp ${RTYPE_CLIENT_SRC}/Menu/Menu.cpp)
    target_include_directories(test_menu_ui PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
    target_compile_definitions(test_menu_ui PRIVATE RTYPE_UI_DIR="${RTYPE_DIR}/ui" RTYPE_RULES_FILE="${RTYPE_DIR}/rules.json")
    target_link_libraries(test_menu_ui PRIVATE engine_ui engine_render engine_input engine_core rtype_shared rtype_warnings)
    add_test(NAME menu_ui COMMAND test_menu_ui)
endif()

# La musique des scènes du client : celle du niveau, celle du boss, sans redémarrage à chaque GameStatus
if(TARGET engine_audio)
    add_executable(test_boss_music test_boss_music.cpp ${RTYPE_CLIENT_SRC}/Scene/Scenes.cpp)
    target_include_directories(test_boss_music PRIVATE ${TESTS_INCLUDE} ${RTYPE_CLIENT_SRC})
    target_compile_definitions(test_boss_music PRIVATE RTYPE_DIR="${RTYPE_DIR}")
    target_link_libraries(test_boss_music PRIVATE engine_audio engine_core rtype_warnings)
    add_test(NAME boss_music COMMAND test_boss_music)
endif()
