"""Convert a Markdown file to a print-ready, self-contained HTML file.

Usage: python -I md2html.py <input.md> <output.html> <pylib_dir>

<pylib_dir> holds the `markdown` and `pygments` packages, installed with
`python -m pip install --target <pylib_dir> markdown pygments`.
"""
import sys, pathlib, html as htmllib

src, dst, lib = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
sys.path.insert(0, lib)
import markdown
from pygments.formatters import HtmlFormatter

text = src.read_text(encoding="utf-8")
body = markdown.markdown(
    text,
    extensions=["tables", "fenced_code", "codehilite", "sane_lists", "toc"],
    extension_configs={"codehilite": {"guess_lang": False, "css_class": "hl"}},
)
css = HtmlFormatter(style="friendly").get_style_defs(".hl")
title = htmllib.escape(src.stem)
page = f"""<!DOCTYPE html><html><head><meta charset="utf-8"><title>{title}</title>
<style>
@page {{ size: A4; margin: 18mm 16mm; }}
body {{ font-family: "Segoe UI", Arial, sans-serif; font-size: 10.5pt; line-height: 1.5; color: #1f2328; }}
h1 {{ font-size: 22pt; border-bottom: 2px solid #d0d7de; padding-bottom: 4px; }}
h2 {{ font-size: 16pt; border-bottom: 1px solid #d0d7de; padding-bottom: 3px; margin-top: 28px; break-after: avoid; }}
h3 {{ font-size: 12.5pt; margin-top: 22px; break-after: avoid; }}
code {{ font-family: Consolas, "Cascadia Mono", monospace; font-size: 9pt; background: #f3f4f6; padding: 1px 4px; border-radius: 3px; }}
.hl {{ background: #f6f8fa; border: 1px solid #e1e4e8; border-radius: 5px; padding: 8px 10px; margin: 10px 0; break-inside: avoid; }}
.hl pre {{ margin: 0; white-space: pre-wrap; word-break: break-word; }}
.hl code, pre code {{ background: none; padding: 0; font-size: 8.5pt; }}
table {{ border-collapse: collapse; width: 100%; margin: 10px 0; font-size: 9.5pt; }}
th, td {{ border: 1px solid #d0d7de; padding: 5px 8px; vertical-align: top; text-align: left; }}
th {{ background: #f0f2f5; }}
tr {{ break-inside: avoid; }}
hr {{ border: none; border-top: 1px solid #d0d7de; margin: 20px 0; }}
a {{ color: #0969da; text-decoration: none; }}
{css}
</style></head><body>{body}</body></html>"""
dst.write_text(page, encoding="utf-8")
print(f"wrote {dst}")
