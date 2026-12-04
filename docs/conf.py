# Sphinx configuration for the R-Type documentation.
#
# Pipeline (run by the 'docs' CMake target):
#   doxygen (docs/Doxyfile) -> docs/xml  ->  Sphinx renders docs/_build/html
# Sphinx is the front-end of the documentation; Doxygen is a silent backend.

project = "R-Type"
author = "Hugo Sorgues, Hatim Ouaadi, Theo Vitte, Pierre-Alexandre Mondoloni"
copyright = "2026, Epitech R-Type team"
release = "0.1"

# --- Extensions -------------------------------------------------------------
extensions = [
    "myst_parser",  # Markdown pages (docs/*.md)
    "breathe",      # Embeds Doxygen XML into Sphinx
    "exhale",       # Auto-generates the full API reference pages from it
    "sphinx.ext.graphviz",  # Architecture diagrams (docs/architecture.md)
]

# --- Theme -------------------------------------------------------------------
html_theme = "furo"

# --- Doxygen bridge -----------------------------------------------------------
# Paths are relative to this file's directory (docs/).
breathe_projects = {"R-Type Engine": "./xml"}
breathe_default_project = "R-Type Engine"

exhale_args = {
    "containmentFolder": "./api",
    "rootFileName": "library_root.rst",
    "rootFileTitle": "API Reference",
    "doxygenStripFromPath": "..",
    "createTreeView": True,
    # Furo already builds the page navigation in its sidebar; Exhale's inline
    # page TOCs would only duplicate it (and trigger Furo's "unnecessary
    # table of contents" error admonition on every API page).
    "contentsDirectives": False,
}

primary_domain = "cpp"

# --- MyST (Markdown) -----------------------------------------------------------
myst_heading_anchors = 3

# The Sphinx output lives inside the source directory (docs/_build): exclude
# it from the source scan, otherwise its files show up as orphan documents.
exclude_patterns = ["_build"]

# Silenced warnings, each with its reason:
# - "docutils": line-length lints on Exhale *generated* files
#   (file_view_hierarchy etc.), never hand-written.
# Remaining accepted warnings: the "Duplicate C++ declaration" trio for
# Scheduler::Entry — a known Exhale quirk with nested structs (no
# suppression category exists for it).
suppress_warnings = ["docutils"]
