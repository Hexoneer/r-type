# Documentation Rules

This document defines the documentation conventions of the R-Type project.
Every contributor must follow these rules. New rules will be added as the
documentation toolchain evolves.

## 1. Language

- All documentation must be written in **English**: markdown documents,
  code comments, Doxygen tags, and anything meant for other developers.
- Non-English content must be translated when the file containing it is
  modified.

## 2. Doxygen

- The API is documented **with Doxygen** in the headers (`.hpp`).
- Every public class, method, function and member must be documented with
  at least `@brief`; functions and methods with parameters also require
  `@param` / `@return`.
- Doxygen comments use the `/** ... */` block style:

  ```cpp
  /**
   * @brief Creates a new entity in the registry.
   *
   * @return The handle of the newly created entity.
   */
  EntityHandle createEntity();
  ```

- Implementation files (`.cpp`) are not documented, except for
  non-obvious implementation details.
- These comments feed the documentation pipeline (Doxygen XML rendered by
  the Sphinx site, see [doxygen.md](doxygen.md)); the Doxygen style must
  stay consistent so generation works.

## 3. New features

- **A feature is not complete until it is documented.**
- Documentation is written in the same change as the code (same branch,
  same pull request) — never left "for later".
