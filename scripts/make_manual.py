"""Writes the user manual as a PDF: docs/USER_MANUAL.md with docs/CONTROL_REFERENCE.md as an appendix.

    python scripts/make_manual.py [out.pdf]        (default: build/manual/ZYGOTE REVERB Manual.pdf)

The Markdown used by these two files (headings, paragraphs, lists, tables, code blocks, images, links, bold,
italic, code) is turned into one HTML page here; Microsoft Edge or Google Chrome, whichever is installed, prints it
without a window and with an empty profile of its own.
"""
from __future__ import annotations

import html
import pathlib
import re
import subprocess
import sys
import tempfile

ROOT = pathlib.Path(__file__).resolve().parents[1]
DOCS = ROOT / "docs"
BROWSERS = [pathlib.Path(p) / b for b in ("Microsoft/Edge/Application/msedge.exe", "Google/Chrome/Application/chrome.exe")
            for p in ("C:/Program Files (x86)", "C:/Program Files")]

CSS = """
@page { size: A4; margin: 18mm 17mm 18mm 17mm; @bottom-center { content: counter(page); font: 9pt 'Segoe UI'; color: #777; } }
@page :first { @bottom-center { content: ''; } }
body { font: 10pt/1.5 'Segoe UI', sans-serif; color: #1c1f24; }
h1 { font-size: 27pt; margin: 0 0 4mm; letter-spacing: .5px; }
h2 { font-size: 16pt; margin: 9mm 0 3mm; padding-bottom: 1.2mm; border-bottom: 1.5px solid #3aa7cf; break-after: avoid; }
h3 { font-size: 12pt; margin: 6mm 0 2mm; break-after: avoid; }
p, ul, ol { margin: 0 0 3mm; } li { margin-bottom: 1mm; } p, li { orphans: 3; widows: 3; }
a { color: #1b7ea3; text-decoration: none; }
table { border-collapse: collapse; width: 100%; margin: 0 0 4mm; font-size: 9pt; }
th { text-align: left; background: #eef3f6; } th, td { border: 1px solid #d5dbe0; padding: 1.3mm 2mm; vertical-align: top; }
tr { break-inside: avoid; }
code { font: 9pt Consolas, monospace; background: #f1f3f5; padding: 0 1mm; border-radius: 2px; }
pre { background: #f1f3f5; padding: 3mm; border-radius: 3px; break-inside: avoid; } pre code { font-size: 7.6pt; line-height: 1.25; padding: 0; }
img { width: 100%; border-radius: 4px; margin: 1mm 0 2mm; } figure { margin: 0; break-inside: avoid; }
hr { border: 0; margin: 4mm 0; } .appendix { break-before: page; } .appendix table { font-size: 7.8pt; } .appendix td:nth-child(2) { width: 26%; }
"""


def slug(text: str) -> str:
    """The anchor GitHub gives a heading."""
    return re.sub(r"[^\w\- ]", "", text.lower()).replace(" ", "-")


def inline(text: str) -> str:
    parts = re.split(r"(`[^`]+`)", text)
    for i, part in enumerate(parts):
        if part.startswith("`") and part.endswith("`") and len(part) > 1:
            parts[i] = f"<code>{html.escape(part[1:-1])}</code>"
            continue
        s = html.escape(part.replace("\\*", "\x01"), quote=False)
        s = re.sub(r"!\[([^\]]*)\]\(([^)]+)\)", r'<figure><img src="\2" alt="\1"></figure>', s)
        s = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r'<a href="\2">\1</a>', s)
        s = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", s)
        s = re.sub(r"(?<![\w*])\*([^*]+)\*(?![\w*])", r"<i>\1</i>", s)
        parts[i] = s.replace("\x01", "*")
    return "".join(parts)


def cells(line: str) -> list[str]:
    return [c.replace("\\|", "|").strip() for c in re.split(r"(?<!\\)\|", line.strip().strip("|"))]


def to_html(markdown: str) -> str:
    out, lines, i = [], markdown.splitlines(), 0
    while i < len(lines):
        line = lines[i]
        if not line.strip():
            i += 1
        elif line.startswith("```"):
            block = []
            i += 1
            while i < len(lines) and not lines[i].startswith("```"):
                block.append(lines[i])
                i += 1
            i += 1
            out.append("<pre><code>" + html.escape("\n".join(block)) + "</code></pre>")
        elif m := re.match(r"(#{1,3}) (.+)", line):
            level, text = len(m[1]), m[2]
            out.append(f'<h{level} id="{slug(text)}">{inline(text)}</h{level}>')
            i += 1
        elif re.fullmatch(r"-{3,}", line.strip()):
            out.append("<hr>")
            i += 1
        elif line.startswith("|"):
            rows = []
            while i < len(lines) and lines[i].startswith("|"):
                rows.append(cells(lines[i]))
                i += 1
            head, body = rows[0], rows[2:]
            table = "<table>"
            if any(head):
                table += "<tr>" + "".join(f"<th>{inline(c)}</th>" for c in head) + "</tr>"
            out.append(table + "".join("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>" for r in body) + "</table>")
        elif m := re.match(r"(-|\d+\.) ", line):
            tag = "ul" if m[1] == "-" else "ol"
            items = []
            while i < len(lines) and (re.match(r"(-|\d+\.) ", lines[i]) or lines[i].startswith("  ")):
                if re.match(r"(-|\d+\.) ", lines[i]):
                    items.append(re.sub(r"^(-|\d+\.) ", "", lines[i]))
                else:
                    items[-1] += " " + lines[i].strip()
                i += 1
            out.append(f"<{tag}>" + "".join(f"<li>{inline(x)}</li>" for x in items) + f"</{tag}>")
        else:
            block = []
            while i < len(lines) and lines[i].strip() and not re.match(r"(#{1,3} |\||```|- |\d+\. )", lines[i]):
                block.append(lines[i].strip())
                i += 1
            out.append(f"<p>{inline(' '.join(block))}</p>")
    return "\n".join(out)


def main() -> None:
    target = pathlib.Path(sys.argv[1]) if len(sys.argv) > 1 else ROOT / "build" / "manual" / "ZYGOTE REVERB Manual.pdf"
    browser = next((b for b in BROWSERS if b.exists()), None)
    if browser is None:
        sys.exit("Neither Edge nor Chrome found: cannot print the PDF")
    manual = (DOCS / "USER_MANUAL.md").read_text(encoding="utf-8")
    reference = (DOCS / "CONTROL_REFERENCE.md").read_text(encoding="utf-8")
    body = to_html(manual).replace('href="CONTROL_REFERENCE.md"', 'href="#control-reference"')
    body = re.sub(r'href="([A-Z_]+\.md)"', r'href="https://github.com/ZygoteCode/ZYGOTE-REVERB/blob/main/docs/\1"', body)
    appendix = re.sub(r"<h1[^>]*>.*?</h1>", '<h1 id="control-reference">Appendix: control reference</h1>', to_html(reference), count=1)
    appendix = appendix.replace('href="USER_MANUAL.md"', 'href="#zygote-reverb--user-manual"')
    appendix = re.sub(r'href="([A-Z_]+\.md)"', r'href="https://github.com/ZygoteCode/ZYGOTE-REVERB/blob/main/docs/\1"', appendix)
    page = (f'<!DOCTYPE html><html lang="en"><head><meta charset="utf-8"><title>ZYGOTE REVERB User Manual</title>'
            f"<style>{CSS}</style></head><body>{body}<div class=\"appendix\">{appendix}</div></body></html>")
    page = page.replace('src="images/', f'src="{(DOCS / "images").as_uri()}/')
    target.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory() as tmp:
        source = pathlib.Path(tmp) / "manual.html"
        source.write_text(page, encoding="utf-8")
        subprocess.run([str(browser), "--headless=new", "--disable-gpu", f"--user-data-dir={tmp}/profile", "--no-first-run", "--no-pdf-header-footer",
                        "--allow-file-access-from-files", f"--print-to-pdf={target}", source.as_uri()], check=True, capture_output=True, timeout=180)
    if not target.exists():
        sys.exit("The browser wrote no PDF")
    print(f"wrote {target} ({target.stat().st_size // 1024} kB)")


if __name__ == "__main__":
    main()
