/*
** R-Type
** File description:
** TestUtils
*/

#pragma once
#include <cstdio>

// Mini framework de test sans dépendance. Contrairement à assert(), CHECK reste actif en Release.
inline int& testFailures()
{
    static int failures = 0;
    return failures;
}

#define CHECK(cond)                                                              \
    do {                                                                         \
        if (!(cond)) {                                                           \
            std::fprintf(stderr, "%s:%d: CHECK failed: %s\n", __FILE__, __LINE__, #cond); \
            ++testFailures();                                                    \
        }                                                                        \
    } while (0)

#define TEST_MAIN_END()                                                          \
    (testFailures() == 0 ? (std::puts("OK"), 0)                                  \
                         : (std::fprintf(stderr, "%d check(s) failed\n", testFailures()), 1))
