"""Add site navigation to the standalone Mr.Docs pages before publishing."""

from html import escape
from pathlib import Path
import re
import sys
from posixpath import relpath


NAVIGATION = (
    ("Documentation home", "index.html"),
    ("C++ API index", "reference/index.html"),
    ("Core", "reference/hum/core.html"),
    ("DSP", "reference/hum/dsp.html"),
    ("I/O", "reference/hum/io.html"),
)

STYLES = """
<style>
.hum-reference-nav {
    display: flex;
    flex-wrap: wrap;
    gap: 0.25rem 1rem;
    padding: 0.5rem 1rem;
    margin-block-end: 1rem;
    border-block-end: 1px solid currentColor;
}
.hum-reference-nav a {
    display: inline-flex;
    align-items: center;
    min-height: 44px;
    color: inherit;
    text-decoration: underline;
}
.hum-reference-nav a:focus-visible {
    outline: 2px solid currentColor;
    outline-offset: 2px;
}
.hum-reference-nav a[aria-current="page"] {
    font-weight: bold;
}
</style>
"""


def add_navigation(reference_root):
    for _, target in NAVIGATION[1:]:
        if not (reference_root.parent / target).is_file():
            raise SystemExit(f"Missing generated API navigation target: {target}")

    for page in sorted(reference_root.rglob("*.html")):
        relative = page.relative_to(reference_root.parent)
        links = []
        for label, target in NAVIGATION:
            href = escape(relpath(target, relative.parent.as_posix()), quote=True)
            current = ' aria-current="page"' if relative.as_posix() == target else ""
            links.append(f'    <a href="{href}"{current}>{label}</a>')
        nav = '\n<nav class="hum-reference-nav" aria-label="C++ API reference">\n'
        nav += "\n".join(links) + "\n</nav>\n"

        html = page.read_text(encoding="utf-8")
        head = re.search(r"</head\s*>", html, re.IGNORECASE)
        body = re.search(r"<body\b[^>]*>", html, re.IGNORECASE)
        if not head or not body:
            raise SystemExit(f"Expected a standalone Mr.Docs HTML document: {page}")

        html = html[:body.end()] + nav + html[body.end():]
        head_content = html[:head.start()]
        if not re.search(r"""<meta\b[^>]*\bname=["']viewport["']""", head_content, re.IGNORECASE):
            head_content += '<meta name="viewport" content="width=device-width, initial-scale=1">\n'
        html = head_content + STYLES + html[head.start():]
        page.write_text(html, encoding="utf-8")


if __name__ == "__main__":
    add_navigation(Path(sys.argv[1]))
