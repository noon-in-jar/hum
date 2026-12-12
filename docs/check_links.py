"""Check rendered HTML links and anchors at the deployed site URL."""

from html.parser import HTMLParser
from pathlib import Path
import sys
from posixpath import normpath
from urllib.parse import quote, unquote, urljoin, urlsplit


class Page(HTMLParser):
    def __init__(self, path):
        super().__init__()
        self.anchors = set()
        self.links = []
        self.feed(path.read_text(encoding="utf-8"))

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        for key in ("href", "src"):
            if attrs.get(key):
                self.links.append((self.getpos()[0], attrs[key]))
        if attrs.get("id"):
            self.anchors.add(attrs["id"])
        if tag == "a" and attrs.get("name"):
            self.anchors.add(attrs["name"])


def check(root, site_url):
    site = urlsplit(site_url)
    files = {path for path in root.rglob("*") if path.is_file()}
    pages = {path: Page(path) for path in sorted(files) if path.suffix == ".html"}
    if root / "index.html" not in pages or root / "reference/index.html" not in pages:
        sys.exit("Expected both the documentation landing page and C++ reference")

    failed = False
    for path, page in pages.items():
        relative = path.relative_to(root).as_posix()
        url_path = relative.removesuffix("index.html") if path.name == "index.html" else relative
        url = urljoin(site_url, quote(url_path))
        for line, link in page.links:
            target = urlsplit(urljoin(url, link))
            if target.scheme not in ("http", "https") or target.netloc != site.netloc:
                continue
            decoded_path = unquote(target.path)
            target_path = normpath(decoded_path)
            if target_path == site.path.rstrip("/") or target_path.startswith(site.path):
                destination = root / target_path[len(site.path):]
                if decoded_path.endswith("/") or destination / "index.html" in files:
                    destination /= "index.html"
                if destination in files and (
                    not target.fragment
                    or destination not in pages
                    or unquote(target.fragment) in pages[destination].anchors
                ):
                    continue
            print(f"{relative}:{line}: broken internal link {link!r}", file=sys.stderr)
            failed = True

    return failed


if __name__ == "__main__":
    sys.exit(check(Path(sys.argv[1]), sys.argv[2]))
