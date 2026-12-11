#!/usr/bin/env python3
# Copyright (C) 2026 Kevin Remisoski (Kr3m). GPL-2.0-or-later.
"""Convert a Markdown file to PDF: pandoc (or python-markdown) to HTML, headless Chrome to PDF.

    tools/docs/md2pdf.py changes.md                 # writes changes.pdf beside it
    tools/docs/md2pdf.py changes.md -o out.pdf --landscape

Nothing is fetched: the HTML is self-contained and Chrome runs with a throw-away profile.
"""

import argparse
import html
import os
import shutil
import subprocess
import sys
import tempfile
from pathlib import Path

CSS = """
@page { size: A4 %(orient)s; margin: 16mm 14mm; }
body { font-family: "DejaVu Sans", sans-serif; font-size: 10pt; line-height: 1.4; color: #111; }
h1 { font-size: 18pt; border-bottom: 2px solid #333; padding-bottom: 4px; }
h2 { font-size: 14pt; margin-top: 18px; border-bottom: 1px solid #999; }
h3 { font-size: 11.5pt; }
h1, h2, h3 { page-break-after: avoid; }
code, pre { font-family: "DejaVu Sans Mono", monospace; font-size: 8.5pt; }
code { background: #f1f1f1; padding: 0 2px; border-radius: 2px; }
pre { background: #f4f4f4; padding: 6px 8px; border: 1px solid #ddd; white-space: pre-wrap; }
pre code { background: none; padding: 0; }
table { border-collapse: collapse; width: 100%%; margin: 8px 0; font-size: 9pt; }
th, td { border: 1px solid #bbb; padding: 3px 6px; vertical-align: top; text-align: left; }
th { background: #e8e8e8; }
tr { page-break-inside: avoid; }
blockquote { border-left: 3px solid #bbb; margin-left: 0; padding-left: 10px; color: #444; }
"""

BROWSERS = ("google-chrome", "google-chrome-stable", "chromium", "chromium-browser")


def to_html(src: Path, title: str, landscape: bool) -> str:
    css = CSS % {"orient": "landscape" if landscape else "portrait"}
    if shutil.which("pandoc"):
        body = subprocess.run(
            ["pandoc", "--from", "gfm", "--to", "html5", str(src)],
            check=True, capture_output=True, text=True).stdout
    else:
        try:
            import markdown
        except ImportError:
            sys.exit("md2pdf: needs pandoc or the python3 markdown module")
        body = markdown.markdown(src.read_text(encoding="utf-8"),
                                 extensions=["tables", "fenced_code"])
    return ("<!DOCTYPE html><html><head><meta charset='utf-8'>"
            f"<title>{html.escape(title)}</title><style>{css}</style></head>"
            f"<body>{body}</body></html>")


def find_browser() -> str:
    for name in BROWSERS:
        path = shutil.which(name)
        if path:
            return path
    sys.exit("md2pdf: no Chrome or Chromium found (" + ", ".join(BROWSERS) + ")")


def main() -> int:
    ap = argparse.ArgumentParser(description="Convert a Markdown file to PDF.")
    ap.add_argument("input", type=Path)
    ap.add_argument("-o", "--output", type=Path, help="default: the input with .pdf")
    ap.add_argument("--landscape", action="store_true")
    ap.add_argument("--html", action="store_true", help="also keep the .html beside the PDF")
    a = ap.parse_args()

    src = a.input.resolve()
    if not src.is_file():
        sys.exit(f"md2pdf: {a.input} not found")
    out = (a.output or src.with_suffix(".pdf")).resolve()
    page = to_html(src, src.stem, a.landscape)
    browser = find_browser()

    # snap Chromium cannot read the system temp folder; work beside the output instead
    with tempfile.TemporaryDirectory(prefix=".md2pdf-", dir=out.parent) as tmp:
        page_path = Path(tmp) / (src.stem + ".html")
        page_path.write_text(page, encoding="utf-8")
        cmd = [browser, "--headless", "--disable-gpu", "--no-first-run",
               "--disable-extensions", "--disable-background-networking",
               f"--user-data-dir={Path(tmp) / 'profile'}",
               "--no-pdf-header-footer", f"--print-to-pdf={out}", page_path.as_uri()]
        r = subprocess.run(cmd, capture_output=True, text=True, timeout=120)
        if a.html:
            shutil.copyfile(page_path, out.with_suffix(".html"))
    if r.returncode != 0 or not out.is_file() or out.stat().st_size == 0:
        sys.stderr.write(r.stderr)
        sys.exit(f"md2pdf: {os.path.basename(browser)} did not write {out}")
    print(f"md2pdf: wrote {out}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
