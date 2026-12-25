# SPDX-FileCopyrightText: 2026 Robert Marskar <robert.marskar@sintef.no>
#
# SPDX-License-Identifier: BSD-3-Clause

# The integrations' site: Sphinx with the EBGeometry library's theme (Shibuya, the same version), accent and
# stylesheet, and the bar the three EBGeometry sites share: Library, Integrations and Benchmarks, in that order, with
# the current site's entry marked (my_theme.css). The bar stays at the top of the page as it scrolls, and the site's
# title beside it says which site this is, also at phone width, where the entries fold into a menu.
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
    "accent_color": "blue",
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
