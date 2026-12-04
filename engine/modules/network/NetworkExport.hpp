/*
** NetworkExport
** File description:
** NetworkExport
*/

#pragma once

// Visibilité des symboles de la bibliothèque dynamique du réseau de l'engine (UdpSocket)
// (libshared_network.so / shared_network.dll).
//   - ENGINE_NETWORK_BUILD : défini par CMake pendant la compilation de la lib (export)
//   - sinon, côté client/serveur : import depuis la DLL sous Windows
#if defined(_WIN32) || defined(__CYGWIN__)
    #ifdef ENGINE_NETWORK_BUILD
        #define ENGINE_NETWORK_API __declspec(dllexport)
    #else
        #define ENGINE_NETWORK_API __declspec(dllimport)
    #endif
#elif defined(__GNUC__) || defined(__clang__)
    #define ENGINE_NETWORK_API __attribute__((visibility("default")))
#else
    #define ENGINE_NETWORK_API
#endif
