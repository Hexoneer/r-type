# Celles de l'engine (Asio, nlohmann/json, Raylib, pybind11), puis celles du jeu seulement
include(${CMAKE_SOURCE_DIR}/engine/cmake/EngineDependencies.cmake)

# --- RtAudio (capture micro + lecture du chat vocal) : client uniquement
# Linux : ALSA (libasound2-dev, voir SystemDeps.cmake), PulseAudio/JACK si présents ; Windows : WASAPI ; macOS : CoreAudio
if(RTYPE_BUILD_CLIENT)
    CPMAddPackage(
        NAME rtaudio
        GITHUB_REPOSITORY thestk/rtaudio
        GIT_TAG 6.0.1
        OPTIONS
            "BUILD_SHARED_LIBS OFF"
            "RTAUDIO_BUILD_STATIC_LIBS ON"
            "RTAUDIO_BUILD_TESTING OFF"
            "RTAUDIO_BUILD_PYTHON OFF"
            # Raylib définit déjà une cible "uninstall"
            "RTAUDIO_TARGETNAME_UNINSTALL rtaudio_uninstall")
    if(TARGET rtaudio AND NOT TARGET RtAudio::rtaudio)
        add_library(RtAudio::rtaudio ALIAS rtaudio)
    endif()
endif()

# --- Opus (codec de la voix, encodage/décodage des paquets du chat vocal) : client uniquement
if(RTYPE_BUILD_CLIENT)
    CPMAddPackage(
        NAME opus
        GITHUB_REPOSITORY xiph/opus
        GIT_TAG v1.5.2
        OPTIONS
            "BUILD_SHARED_LIBS OFF"
            "BUILD_TESTING OFF"
            "OPUS_BUILD_SHARED_LIBRARY OFF"
            "OPUS_BUILD_TESTING OFF"
            "OPUS_BUILD_PROGRAMS OFF"
            "OPUS_INSTALL_PKG_CONFIG_MODULE OFF"
            "OPUS_INSTALL_CMAKE_CONFIG_MODULE OFF")
endif()

# --- magic_enum (réflexion statique sur les enums, header-only) : client et serveur
CPMAddPackage(
    NAME magic_enum
    GITHUB_REPOSITORY Neargye/magic_enum
    GIT_TAG v0.9.7)

# --- PicoSHA2 (SHA-256 pour le hachage des mots de passe, header-only) : serveur
CPMAddPackage(
    NAME picosha2
    GITHUB_REPOSITORY okdshin/PicoSHA2
    GIT_TAG v1.0.1
    DOWNLOAD_ONLY YES)

if(picosha2_ADDED AND NOT TARGET picosha2::picosha2)
    add_library(picosha2 INTERFACE)
    add_library(picosha2::picosha2 ALIAS picosha2)
    target_include_directories(picosha2 SYSTEM INTERFACE ${picosha2_SOURCE_DIR})
endif()
