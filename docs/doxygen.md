# Documentation generation

This guide describes how the project documentation is produced: one site,
built by Sphinx, combining the written pages (`docs/*.md`) and the API
reference extracted from the source code comments.

## The pipeline

```
  /** */ comments (headers)        docs/*.md written pages
          │                                  │
          ▼                                  │
  doxygen (Doxyfile) ── XML ── Breathe/Exhale │
                                             ▼
                                      sphinx-build
                                             │
                                             ▼
                         docs/_build/html/  (the site)
```

Doxygen is a silent backend: nothing it produces is opened by a human
directly anymore. Sphinx is the front-end and the single documentation
product: written guides, full API reference and search in one interlinked
site.

## Requirements

- `doxygen` (`sudo apt install doxygen`)
- `graphviz` (`sudo apt install graphviz`) — architecture diagrams
  ([architecture.md](architecture.md)), rendered by Sphinx
- `python3` + `python3-venv` (`sudo apt install python3 python3-venv`)

On Windows, the CMake configure installs the missing ones automatically
through winget (`doxygen`, `graphviz`, Python 3); the manual equivalents are
listed in the README, section Dependencies.

No Python package is installed manually: the toolchain (Sphinx, Breathe,
Exhale, MyST parser, Furo theme) is pinned in `docs/requirements.txt` and
bootstrapped automatically into a local `.venv/` on the first run.
Editing `requirements.txt` triggers a re-install on the next build — no
manual step, ever.

## Generating the site

From the repository root:

```bash
cmake --build build --target serve-docs
```

The command rebuilds the site, serves it on `http://localhost:8000`,
and runs until `Ctrl+C`. This is the normal way to read the
documentation: just open `http://localhost:8000` in a browser.

A generation-only `docs` target (no server) exists for CI and scripts:

```bash
cmake --build build --target docs    # output: docs/_build/html/index.html
```

The first run creates `.venv/` (one-time, needs network access); later runs
reuse it. The build is clean-room: the generated directories (`docs/xml/`,
`docs/api/`, `docs/_build/`, `docs/html/`) are wiped and regenerated on
every run, so no stale file can survive a configuration change.

The whole documentation toolchain can be disabled at configure time (no
doxygen/python requirement):

```bash
cmake -S . -B build -DRTYPE_BUILD_DOCS=OFF
```

## Warnings

Warnings are printed on purpose: they are the documentation backlog
tracker ([conventions.md](conventions.md), rule 3: a feature is not
complete until it is documented).

- **Doxygen warnings** (`Member X is not documented`): the real backlog.
  Each one points to an undocumented public member. Today they all come
  from the empty stub headers and disappear as those get implemented.
- **Sphinx warnings**: three "Duplicate C++ declaration" for
  `Scheduler::Entry` — a known Exhale quirk with nested structs, nothing
  to fix; see the comment in `conf.py`.

Do not set `GENERATE_HTML = NO` in the `Doxyfile`: on doxygen 1.9.8 this
produces 60+ false "not documented" warnings (the undocumented-parameter
checks live in the HTML generation pass). HTML output stays enabled as a
byproduct for that reason.

Do not flip `HAVE_DOT` back to `YES` either: Doxygen renders ~230 diagrams
into `docs/html/` (about 10 minutes per build) that nothing consumes —
the Sphinx site only reads the XML. The useful diagrams are hand-curated
dot sources rendered inside the site itself, see
[architecture.md](architecture.md). Graphviz is still a requirement,
but for Sphinx now, not for Doxygen.

## Adding a page

1. write `docs/<name>.md`
2. list it in the `toctree` of `docs/index.md`
3. rebuild — the page joins the site with the same navigation and search

This is where new pages belong as the project grows; the network
protocol is documented in its RFC and the technology choices in the
[technical and comparative study](technical-study.md).
