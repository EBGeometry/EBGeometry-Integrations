# SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
#
# SPDX-License-Identifier: BSD-3-Clause

# The integrations' site: Sphinx with the EBGeometry library's theme (Shibuya, the same version), the same top bar as
# the library's and the benchmarks' sites, and an accent color of its own, so that a reader can tell the three apart.
#
# Build: pip install -r Docs/requirements.txt && sphinx-build -W --keep-going Docs Docs/_build/html

project = "EBGeometry Integrations"
author = ""
copyright = "the EBGeometry contributors"
html_show_copyright = False
html_title = "EBGeometry Integrations"

extensions = [
    "sphinxcontrib.bibtex",
]

bibtex_bibfiles = ["references.bib"]

exclude_patterns = ["_build", "requirements.txt"]

html_theme = "shibuya"
html_theme_options = {
    "accent_color": "teal",
    "color_mode": "dark",
    "github_url": "https://github.com/EBGeometry/EBGeometry-Integrations",
    "nav_links": [
        {"title": "Library", "url": "https://ebgeometry.github.io/EBGeometry/"},
        {"title": "Integrations", "url": "https://ebgeometry.github.io/EBGeometry-Integrations/"},
        {"title": "Benchmarks", "url": "https://ebgeometry.github.io/EBGeometry-benchmarks/"},
    ],
}
html_static_path = ["_static"]


def setup(app):
    app.add_css_file("my_theme.css")
