# Tests unitaires de l'engine : un exécutable par fichier, lancés par CTest. Aucune dépendance à un jeu.
# Les binaires vont dans <build>/tests (pas à côté des exécutables du jeu).
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/tests)
foreach(config ${CMAKE_CONFIGURATION_TYPES})
    string(TOUPPER ${config} CONFIG_UPPER)
    set(CMAKE_RUNTIME_OUTPUT_DIRECTORY_${CONFIG_UPPER} ${CMAKE_BINARY_DIR}/tests)
endforeach()

#   engine_add_test(<nom> <libs...>) : tests/test_<nom>.cpp lié à ces modules
function(engine_add_test name)
    add_executable(test_${name} test_${name}.cpp)
    target_include_directories(test_${name} PRIVATE ${CMAKE_CURRENT_SOURCE_DIR})
    target_link_libraries(test_${name} PRIVATE ${ARGN} engine_warnings)
    add_test(NAME ${name} COMMAND test_${name})
endfunction()

# Noyau : ECS, ordonnanceur, pas fixe, parser JSON, profileur, scènes
foreach(name registry scheduler timestep engine parser profiler scene)
    engine_add_test(${name} engine_core)
endforeach()
# Console de développement (commandes, garde, aide), sans le terminal
engine_add_test(console engine_core)
# EventBus (publish, post / dispatch, threads), et les collisions publiées dessus
engine_add_test(events engine_physics engine_core)
# Physique : collisions AABB entre Rigidbody2D, composant Velocity
engine_add_test(collision engine_physics engine_core)
engine_add_test(velocity engine_physics engine_core)
engine_add_test(physics_components engine_physics engine_core)
# Réseau (format des paquets, séquences, fiabilité), sans socket
engine_add_test(network engine_network)

# Benchmark : non enregistré dans CTest (les durées ne sont pas déterministes)
#   ./<build>/tests/bench_engine [nb_entites] [nb_frames]
add_executable(bench_engine bench_engine.cpp)
target_link_libraries(bench_engine PRIVATE engine_core engine_warnings)

# Scripting Python embarqué : scripts écrits à la volée dans le dossier temporaire du système
if(TARGET engine_scripting)
    engine_add_test(script engine_scripting engine_core)
endif()

# Modules graphiques (Raylib). Les tests utilisent de faux périphériques : aucune fenêtre, aucune carte son.
if(TARGET engine_render)
    engine_add_test(render engine_render engine_core)
    engine_add_test(animation engine_render engine_core)
endif()
if(TARGET engine_audio)
    engine_add_test(audio engine_audio engine_core)
endif()
# Fenêtre Raylib réelle : vérifie RaylibInput (toutes les touches relevées sur une fenêtre au repos).
# Il faut un écran (ou `xvfb-run ctest`) ; sans écran le test est ignoré (code 77).
if(TARGET engine_input AND TARGET engine_render)
    engine_add_test(input_window engine_input engine_render engine_core)
    set_tests_properties(input_window PROPERTIES SKIP_RETURN_CODE 77)
endif()
# Module UI : écrans JSON, navigation, événements, rendu (sans fenêtre)
if(TARGET engine_ui)
    engine_add_test(ui engine_ui engine_render engine_input engine_core)
endif()
# Module Python `ui` : un écran chargé, rempli et lu depuis un script
if(TARGET engine_ui_scripting)
    engine_add_test(ui_scripting engine_ui_scripting engine_ui engine_scripting engine_render engine_input engine_core)
endif()

# Le lanceur de jeux (engine-run) sur un jeu de test qui n'est que du JSON et du Python, sans fenêtre :
# les scripts vérifient les composants, les requêtes et les collisions, puis quittent (sinon code 3 : échec)
if(TARGET engine-run)
    add_test(NAME runner COMMAND engine-run ${CMAKE_CURRENT_SOURCE_DIR}/fixtures/mini_game --headless --frames 1200)
endif()
