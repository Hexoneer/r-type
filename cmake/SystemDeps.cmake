# Installe à la configuration les paquets système manquants (Linux : apt/dnf/pacman, Windows : winget).
#   Compilateur C++ et CMake exclus : ils doivent déjà être là pour arriver jusqu'ici.
#   Désactiver : -DRTYPE_INSTALL_SYSTEM_DEPS=OFF
#
# Sous Linux, les installations passent par sudo (sauf si on est déjà root) et
# peuvent demander le mot de passe dans le terminal.
# Sous Windows, winget peut afficher des dialogues d'élévation UAC.

option(RTYPE_INSTALL_SYSTEM_DEPS "Installer automatiquement les paquets système manquants" ON)

# --- Windows : winget -----------------------------------------------------------
# Même logique que sous Linux : les programmes manquants sont installés au
# configure, ici via winget (git pour CPM ; python/doxygen/graphviz pour la
# doc, python avec fichiers de développement pour le module de scripting).
# Raylib n'exige rien : opengl32 et ws2_32 sont fournis par le Windows SDK.
if(CMAKE_HOST_SYSTEM_NAME STREQUAL "Windows" AND RTYPE_INSTALL_SYSTEM_DEPS)
    find_program(_rtype_winget winget)
    if(NOT _rtype_winget)
        message(WARNING "winget introuvable : installez les dépendances manquantes à la main (voir README, section Dependencies)")
        return()
    endif()

    # rtype_winget_need(<programme> <id winget>) : programme introuvable => paquet à installer
    function(rtype_winget_need what id)
        find_program(_rtype_found_${what} ${what})
        if(NOT _rtype_found_${what})
            set(_winget_missing ${_winget_missing} ${id} PARENT_SCOPE)
        endif()
        unset(_rtype_found_${what} CACHE)
    endfunction()

    # CPM télécharge les dépendances avec git
    rtype_winget_need(git Git.Git)

    if(RTYPE_BUILD_DOCS)
        # Doxygen/Graphviz : même détection que le bloc DOCUMENTATION de
        # CMakeLists.txt (find_package, registre Windows inclus). find_program
        # seul ne les verrait jamais : l'installeur Doxygen ne s'ajoute pas au PATH.
        find_package(Doxygen QUIET)
        if(NOT DOXYGEN_FOUND)
            set(_winget_missing ${_winget_missing} DimitriVanHeesch.Doxygen)
        endif()
        if(NOT DOXYGEN_DOT_EXECUTABLE)
            set(_winget_missing ${_winget_missing} Graphviz.Graphviz)
        endif()
    endif()

    # Python (documentation et/ou module de scripting) : même détection que le
    # reste du projet (find_package, registre Windows inclus) — le stub du
    # Microsoft Store n'y survit pas, FindPython3 exécute chaque candidat pour
    # le valider. Composants exigés : interpréteur pour la documentation (venv),
    # Development.Embed en plus pour pybind11 (Python.h + bibliothèque d'import).
    if(RTYPE_BUILD_DOCS OR RTYPE_BUILD_SCRIPTING)
        set(_rtype_python_components Interpreter)
        if(RTYPE_BUILD_SCRIPTING)
            list(APPEND _rtype_python_components Development.Embed)
        endif()
        find_package(Python3 COMPONENTS ${_rtype_python_components} QUIET)
        if(NOT Python3_FOUND)
            # Portée "fichier" : PARENT_SCOPE est réservé aux fonctions
            set(_winget_missing ${_winget_missing} Python.Python.3.13)
        endif()
    endif()

    if(NOT _winget_missing)
        return()
    endif()

    message(STATUS "Installation des programmes manquants via winget : ${_winget_missing}")
    foreach(id ${_winget_missing})
        execute_process(
            COMMAND ${_rtype_winget} install --id ${id} --exact --silent
                    --accept-package-agreements --accept-source-agreements
            RESULT_VARIABLE _rc
        )
        if(_rc EQUAL -1978335189)
            # 0x8A15002B : "paquet déjà installé", winget n'a rien eu à faire
            message(STATUS "${id} : déjà installé, rien à faire")
        elseif(NOT _rc EQUAL 0)
            message(WARNING "L'installation de ${id} a échoué (code ${_rc}). Commande à lancer à la main :\n  winget install --id ${id} --exact")
        endif()
    endforeach()

    # winget met à jour le PATH dans le registre, mais ce processus CMake garde
    # l'ancien : un programme fraîchement installé peut rester introuvable
    # jusqu'à la configuration suivante.
    message(STATUS "Si certains outils restent introuvables, relancez : cmake -S . -B build")
    return()
endif()

if(NOT RTYPE_INSTALL_SYSTEM_DEPS OR NOT CMAKE_HOST_SYSTEM_NAME STREQUAL "Linux")
    return()
endif()

find_program(_rtype_apt apt-get)
find_program(_rtype_dnf dnf)
find_program(_rtype_pacman pacman)
if(_rtype_apt)
    set(_mgr apt)
elseif(_rtype_dnf)
    set(_mgr dnf)
elseif(_rtype_pacman)
    set(_mgr pacman)
else()
    message(WARNING "Aucun gestionnaire de paquets connu (apt, dnf, pacman) : installez les dépendances à la main (voir README)")
    return()
endif()

set(_missing)

# rtype_need(<check> <apt> <dnf> <pacman>) : <check> = programme ou fichier d'en-tête manquant => ajoute le paquet
function(rtype_need kind what apt dnf pacman)
    if(kind STREQUAL "PROGRAM")
        find_program(_rtype_found_${what} ${what})
        set(found ${_rtype_found_${what}})
        unset(_rtype_found_${what} CACHE)
    elseif(kind STREQUAL "HEADER")
        find_path(_rtype_found_header ${what})
        set(found ${_rtype_found_header})
        unset(_rtype_found_header CACHE)
    elseif(kind STREQUAL "PYDEV")
        # Python.h présent pour l'interpréteur python3 du système (embarqué par pybind11)
        execute_process(COMMAND python3 -c "import os, sys, sysconfig; sys.exit(0 if os.path.exists(os.path.join(sysconfig.get_paths()['include'], 'Python.h')) else 1)"
            RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
        if(rc EQUAL 0)
            set(found yes)
        endif()
    elseif(kind STREQUAL "PYVENV")
        execute_process(COMMAND python3 -c "import venv, ensurepip"
            RESULT_VARIABLE rc OUTPUT_QUIET ERROR_QUIET)
        if(rc EQUAL 0)
            set(found yes)
        endif()
    endif()
    if(NOT found)
        set(_missing ${_missing} ${${_mgr}} PARENT_SCOPE)
    endif()
endfunction()

# CPM télécharge les dépendances avec git
rtype_need(PROGRAM git                git                    git                  git)

if(RTYPE_BUILD_DOCS)
    rtype_need(PROGRAM doxygen        doxygen                doxygen              doxygen)
    rtype_need(PROGRAM dot            graphviz               graphviz             graphviz)
    rtype_need(PROGRAM python3        "python3 python3-venv" python3              python)
    rtype_need(PYVENV  python3        python3-venv           python3              python)
endif()

if(RTYPE_BUILD_SCRIPTING)
    # Scripting Python embarqué (pybind11) : interpréteur + en-têtes de développement
    rtype_need(PROGRAM python3        python3                python3              python)
    rtype_need(PYDEV   python3        python3-dev            python3-devel        python)
endif()

if(RTYPE_BUILD_CLIENT)
    # Raylib (GLFW) : OpenGL + X11 (+ extensions XRandR/Xi/Xcursor/Xinerama)
    rtype_need(HEADER GL/gl.h                    libgl1-mesa-dev  mesa-libGL-devel    mesa)
    rtype_need(HEADER X11/Xlib.h                 libx11-dev       libX11-devel        libx11)
    rtype_need(HEADER X11/extensions/Xrandr.h    libxrandr-dev    libXrandr-devel     libxrandr)
    rtype_need(HEADER X11/extensions/XInput2.h   libxi-dev        libXi-devel         libxi)
    rtype_need(HEADER X11/Xcursor/Xcursor.h      libxcursor-dev   libXcursor-devel    libxcursor)
    rtype_need(HEADER X11/extensions/Xinerama.h  libxinerama-dev  libXinerama-devel   libxinerama)
    # RtAudio (chat vocal) : backend ALSA
    rtype_need(HEADER alsa/asoundlib.h           libasound2-dev   alsa-lib-devel      alsa-lib)
endif()

if(NOT _missing)
    return()
endif()

# Les listes "a b" (plusieurs paquets dans un argument) sont éclatées, doublons retirés
string(REPLACE " " ";" _missing "${_missing}")
list(REMOVE_DUPLICATES _missing)

if(_mgr STREQUAL "apt")
    set(_install apt-get install -y ${_missing})
    set(_update apt-get update)
elseif(_mgr STREQUAL "dnf")
    set(_install dnf install -y ${_missing})
elseif(_mgr STREQUAL "pacman")
    set(_install pacman -S --needed --noconfirm ${_missing})
endif()

set(_sudo)
execute_process(COMMAND id -u OUTPUT_VARIABLE _uid OUTPUT_STRIP_TRAILING_WHITESPACE)
if(NOT _uid STREQUAL "0")
    find_program(_rtype_sudo sudo)
    if(NOT _rtype_sudo)
        message(WARNING "Paquets manquants (${_missing}) et sudo introuvable : installez-les à la main")
        return()
    endif()
    set(_sudo ${_rtype_sudo})
endif()

message(STATUS "Installation des paquets système manquants : ${_missing}")
if(_update)
    execute_process(COMMAND ${_sudo} ${_update} RESULT_VARIABLE _rc)
endif()
execute_process(COMMAND ${_sudo} ${_install} RESULT_VARIABLE _rc)
if(NOT _rc EQUAL 0)
    message(WARNING "L'installation automatique a échoué (code ${_rc}). Commande à lancer à la main :\n  sudo ${_install}")
endif()
