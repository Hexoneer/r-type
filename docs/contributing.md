# Contributing

How to propose a change to R-Type: the workflow, the commit and code
conventions, and what a complete contribution contains. The documentation
conventions live in [conventions.md](conventions.md); this page covers
everything else.

## Getting started

Set up a build once (see the README, section Dependencies — supported on
Linux and Windows), then:

```bash
cmake -S . -B build            # full configure, needed once
cmake --build build -j          # Linux
cmake --build build --config Release -j   # Windows
ctest --test-dir build --output-on-failure   # add -C Release on Windows
```

For a faster loop while iterating:

- `-DRTYPE_BUILD_DOCS=OFF` — no doxygen/python requirement at configure;
- `-DRTYPE_BUILD_CLIENT=OFF` — server-only work, no Raylib download →
  much quicker configure and build;
- `export CPM_SOURCE_CACHE=$HOME/.cache/CPM` — the CPM download cache,
  avoids refetching Raylib/Asio after a clean of the build directory.

Run the binaries from the repository root (`./r-type_server`, `./r-type_client`): at start they move into the
game folder `games/rtype/` (set by the build, or by the environment variable `RTYPE_DIR`), where the client
loads `assets/` and `ui/` and the server loads `scripts/`, `scenes/` and its entity templates. Started from a
folder that already has an `entities.json` (`games/rtype/`, or an installed game), they stay there.

## The workflow: one issue, one branch, one PR

1. Open an issue first (bug or feature), so the discussion happens before
   the code: `main` only receives things someone thought about.
2. One branch per issue, named after it:
   `<issue-number>-<short-kebab-description>` — for example
   `18-windows-support-for-the-project`. GitHub links the branch, the PR
   and the issue together automatically.
3. Open the pull request early (draft), keep small commits along the way —
   but the history that reaches `main` must tell the story of the change,
   not of your day.
4. To resolve conflicts or pick up new changes, merge `main` *into your
   branch* — never the other way around, and never rewrite the history of
   `main`.
5. The PR is merged when: the CI is green (build and tests on Linux
   with GCC and Windows with MSVC — [.github/workflows/ci.yml](../.github/workflows/ci.yml)),
   at least one teammate reviewed it, and no `[WIP]` commit remains in
   the history (squash or rebase them away).

## Commit messages

Format: `[TYPE] imperative summary`, under 72 characters.

| Type | Content |
|---|---|
| `[ADD]` | A new file, feature or capability. |
| `[FIX]` | A bug fix or a compile error. |
| `[UPDATE]` | A change to an existing feature. |
| `[DOC]` | Documentation only. |
| `[MOVE]` | Files moved or renamed, content unchanged. |

Good and bad examples (all real):

```
[ADD] three new monsters: Swooper, Rusher and Tank      ✓
[FIX] update CMakeLists.txt for Windows support          ✓
db fix added                                            ✗ what is fixed?
idk, minor changes                                      ✗
```

If the subject cannot say what the commit does in one line, the commit is
probably doing too much — split it.

## Code style

- **C++20**, no extensions; the build treats warnings as a quality gate:
  MSVC `/W4 /utf-8`, GCC/Clang `-Wall -Wextra`. A contribution that
  introduces a warning on either compiler is not finished.
- **Naming**: classes and files `PascalCase` (`Registry.hpp`, `NetServer`),
  methods and functions `camelCase` (`createEntity`, `takeJoinRequest`),
  private members prefixed with `_` (`_registry`). Macros, where
  unavoidable, `SCREAMING_SNAKE_CASE`.
- **Everything is in English**: code, comments, commit messages — the
  documentation language rule applies to the sources too.
- **Build system**: a new engine module is registered with
  `engine_add_module()` in `engine/CMakeLists.txt` (the engine builds alone:
  `cmake -S engine -B build-engine`, and never includes a file of
  `games/`), a user-facing toggle is an `option(RTYPE_BUILD_...)` (game) or
  `option(ENGINE_BUILD_...)` (engine), third-party dependencies go through
  CPM in `engine/cmake/EngineDependencies.cmake` (engine) or
  `cmake/Dependencies.cmake` (game only) — never a copy of the sources
  inside the repository.

## A complete contribution

The project rule, from [conventions.md](conventions.md):
**a feature is not complete until it is documented.** In practice a PR
contains:

- **Code** following the style above, with Doxygen comments on every
  public symbol (`@brief`, `@param`, `@return` — see conventions.md for
  the exact rules and examples).
- **A test** for an engine-level change (`engine/tests/`, run through CTest);
  for a game change, the tests of the game (`games/rtype/tests/`).
- **The documentation** written in the same PR as the code: a new page in
  `docs/` listed in the toctree for a guide, the affected sections
  (`architecture.md` diagrams included) updated otherwise.
- **The protocol and the RFC**, for any networking change: a new opcode
  is documented in `Network.md` *and* in the RFC in the same PR, so the
  protocol documentation never describes an older protocol than the
  server speaks.

Rebuild the docs (`cmake --build build --target docs`) before submitting
a documentation change — Sphinx warnings appear in the build output.

## What never goes into the repository

- Generated files: Python bytecode (`__pycache__/`, `.pyc`), build output
  (`build/`, `*.o`, `*.exe`), the generated documentation
  (`docs/_build/`, `docs/html/`, `docs/xml/`, `docs/api/`).
- Third-party sources pasted into the tree, or binaries of any kind.
- Credentials: the `auth/db/` account files are runtime data, they are
  for the machine running the server, not for Git.
