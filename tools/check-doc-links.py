"""Check local inline Markdown links and images in a checkout or installed SDK."""

import argparse
from pathlib import Path
import re
import sys
from urllib.parse import unquote, urlsplit


LINK = re.compile(r"\]\(([^()\s]+)\)")
HEADING = re.compile(r"^#{1,6}\s+(.+)$", re.MULTILINE)
EXPLICIT_ID = re.compile(r'\bid="([^"]+)"')


def markdown_anchors(path):
    """Return generated heading anchors and explicit HTML IDs from a Markdown file."""
    content = path.read_text(encoding="utf-8")
    anchors = set(EXPLICIT_ID.findall(content))
    for heading in HEADING.findall(content):
        slug = re.sub(r"[^\w -]", "", heading.strip().lower()).replace(" ", "-")
        unique = slug
        suffix = 1
        while unique in anchors:
            unique = f"{slug}-{suffix}"
            suffix += 1
        anchors.add(unique)
    return anchors


def check_links(root):
    """Check links in project guides under root and return the number of broken links."""
    pages = sorted(root.glob("*.md"))
    for directory in ("docs", "examples", "tests", "third_party"):
        pages.extend(sorted((root / directory).rglob("*.md")))
    if not pages:
        print(f"No Markdown files found in {root}", file=sys.stderr)
        return 1

    broken = 0
    checked = 0
    for page in pages:
        content = page.read_text(encoding="utf-8")
        for link in LINK.finditer(content):
            target = link.group(1)
            url = urlsplit(target)
            if url.scheme or url.netloc:
                continue
            destination = page.parent / unquote(url.path) if url.path else page
            checked += 1
            if not destination.exists() or (
                url.fragment
                and destination.suffix.lower() == ".md"
                and unquote(url.fragment) not in markdown_anchors(destination)
            ):
                line = content.count("\n", 0, link.start()) + 1
                print(f"{page.relative_to(root)}:{line}: broken link: {target}", file=sys.stderr)
                broken += 1
    print(f"Checked {checked} local links across {len(pages)} Markdown files. Broken: {broken}.")
    return broken


def main():
    """Read the documentation root and return 1 for any broken link or 0 on success."""
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("root", type=Path, help="Checkout or installed documentation root")
    return int(check_links(parser.parse_args().root) != 0)


if __name__ == "__main__":
    sys.exit(main())
