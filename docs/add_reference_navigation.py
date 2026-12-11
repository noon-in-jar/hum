"""Render generated Mr.Docs bodies in the MkDocs shell and index their symbols."""

from collections import defaultdict
from html import escape
from html.parser import HTMLParser
import json
from pathlib import Path, PurePosixPath
from posixpath import relpath
import re

from markupsafe import Markup
from mkdocs.plugins import event_priority


REFERENCE = "reference/index.html"


class ReferencePage(HTMLParser):
    """Read metadata and retain the original HTML for links and declarations."""

    def __init__(self, path):
        super().__init__()
        self.source = path.read_text(encoding="utf-8")
        self.line_offsets = [0]
        self.line_offsets.extend(match.end() for match in re.finditer("\n", self.source))
        self.start = self.end = None
        self.heading = None
        self.headings = []
        self.ids = set()
        self.words = []
        self.brief_words = []
        self.brief_depth = 0
        self.feed(self.source)
        self.close()
        if self.start is None or self.end is None or not self.headings or self.headings[0][0] != "h1":
            raise ValueError(f"Expected a Mr.Docs document with a first-level heading: {path}")
        self.title = " ".join("".join(self.headings[0][4]).split())
        self.brief = " ".join("".join(self.brief_words).split())
        self.overload_group = any("".join(heading[4]).strip() == "Synopses" for heading in self.headings)

    def source_offset(self):
        line, column = self.getpos()
        return self.line_offsets[line - 1] + column

    def handle_starttag(self, tag, attrs):
        attrs = dict(attrs)
        if tag == "body":
            self.start = self.source_offset() + len(self.get_starttag_text())
        if self.start is None or self.end is not None:
            return
        if tag in {"footer", "script"}:
            # Mr.Docs appends a footer and permalink script after the content.
            self.end = self.source_offset()
            return
        if tag == "div" and (self.brief_depth or "brief" in (attrs.get("class") or "").split()):
            self.brief_depth += 1
        self.ids.update(value for value in (attrs.get("id"), attrs.get("name")) if value)
        if tag in {"h1", "h2", "h3", "h4", "h5", "h6"}:
            self.heading = (tag, attrs.get("id"), self.source_offset(), self.get_starttag_text(), [])
            self.headings.append(self.heading)

    def handle_data(self, data):
        if self.start is not None and self.end is None:
            self.words.append(data)
        if self.brief_depth:
            self.brief_words.append(data)
        if self.heading:
            self.heading[4].append(data)

    def handle_endtag(self, tag):
        if tag == "div" and self.brief_depth:
            self.brief_depth -= 1
        if self.heading and tag == self.heading[0]:
            self.heading = None
        if tag == "body" and self.end is None:
            self.end = self.source_offset()

    def content_and_toc(self):
        pieces = []
        toc = []
        cursor = self.start
        for tag, identifier, offset, raw_tag, words in self.headings[1:]:
            title = " ".join("".join(words).split())
            if not title:
                continue
            if not identifier:
                slug = re.sub(r"[^a-z0-9]+", "-", title.lower()).strip("-") or "section"
                identifier = f"section-{slug}"
                suffix = 2
                while identifier in self.ids:
                    identifier = f"section-{slug}-{suffix}"
                    suffix += 1
                self.ids.add(identifier)
                pieces.extend((self.source[cursor:offset], raw_tag[:-1], f' id="{escape(identifier)}">'))
                cursor = offset + len(raw_tag)
            toc.append({"title": title, "url": f"#{identifier}", "level": int(tag[1])})
        pieces.append(self.source[cursor:self.end])
        return Markup("".join(pieces)), toc


def reference_parent(location):
    directory = PurePosixPath(location).parent
    return REFERENCE if directory == PurePosixPath("reference") else f"{directory}.html"


def reference_navigation(pages):
    children = defaultdict(list)
    parents = {}
    groups = {
        (reference_parent(location), page.title): location
        for location, page in pages.items() if page.overload_group
    }
    for location, page in pages.items():
        if location != REFERENCE:
            parent = reference_parent(location)
            if not page.overload_group:
                parent = groups.get((parent, page.title), parent)
            parents[location] = parent if parent in pages else REFERENCE
            children[parents[location]].append(location)
    for siblings in children.values():
        siblings.sort(key=lambda location: (pages[location].title.casefold(), location))
    return parents, children


def branches(location, pages, parents, children):
    # Keep top-level namespaces visible from the global index.
    lineage = {location, "reference/hum.html"}
    parent = location
    while parent in parents:
        parent = parents[parent]
        lineage.add(parent)

    def branch(target):
        parent = parents.get(target)
        title = pages[target].title
        if parent:
            parent_page = pages[parent]
            if parent_page.overload_group and parent_page.title == title:
                title = pages[target].brief or title.rsplit("::", 1)[-1]
            else:
                title = title.removeprefix(parent_page.title + "::")
        descendants = children[target] if target in lineage else []
        if len(descendants) > 12:
            # Show the current branch before the alphabetical list of sibling symbols.
            descendants = sorted(descendants, key=lambda child: child not in lineage)
        return {
            "title": "C++ API index" if target == REFERENCE else title,
            "url": relpath(target, PurePosixPath(location).parent),
            "current": target == location,
            "children": [branch(child) for child in descendants],
        }

    return [branch(REFERENCE)]


@event_priority(-100)
def on_post_build(config):
    """Render from the staged originals so repeated builds produce the same pages."""
    site = Path(config.site_dir)
    source = Path(config.docs_dir)
    pages = {
        file.relative_to(source).as_posix(): ReferencePage(file)
        for file in sorted((source / "reference").rglob("*.html"))
    }
    if REFERENCE not in pages:
        raise ValueError("Missing generated C++ API index")
    parents, children = reference_navigation(pages)
    template = config.theme.get_env().get_template("main.html")

    index_path = site / "search/search_index.json"
    index = json.loads(index_path.read_text(encoding="utf-8"))
    for location, page in pages.items():
        content, toc = page.content_and_toc()
        title = "C++ API reference" if location == REFERENCE else page.title
        index["docs"].append({
            "location": location,
            "title": title,
            "summary": page.brief,
            "text": " ".join(" ".join(page.words).split()),
        })
        document = template.render(
            config=config,
            page=None,
            base_url=relpath(".", PurePosixPath(location).parent),
            reference={
                "title": title,
                "content": content,
                "toc": toc,
                "navigation": branches(location, pages, parents, children),
            },
        )
        (site / location).write_text(document, encoding="utf-8")
    index_path.write_text(json.dumps(index, ensure_ascii=False), encoding="utf-8")
