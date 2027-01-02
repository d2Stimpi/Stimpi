"""Convert a Markdown file to a print-ready, self-contained HTML file.

Usage: python -I md2html.py <input.md> <output.html> <pylib_dir> [<mermaid.min.js>]

<pylib_dir> holds the `markdown` and `pygments` packages, installed with
`python -m pip install --target <pylib_dir> markdown pygments`.

<mermaid.min.js> is needed if the document has ```mermaid diagrams. The browser draws them when it opens the HTML.
"""
import re, sys, pathlib, html as htmllib

src, dst, lib = pathlib.Path(sys.argv[1]), pathlib.Path(sys.argv[2]), sys.argv[3]
sys.path.insert(0, lib)
import markdown
from pygments.formatters import HtmlFormatter

text = src.read_text(encoding="utf-8")

# Keep the diagrams away from the Markdown converter, they are put back below
diagrams = []
def take_diagram(match):
    diagrams.append(match[1])
    return f'<div class="diagram-{len(diagrams)}"></div>'
text = re.sub(r"^```mermaid[ \t]*\n(.*?)^```[ \t]*$", take_diagram, text, flags=re.S | re.M)
if diagrams and len(sys.argv) < 5:
    sys.exit("The document has Mermaid diagrams, give the path of mermaid.min.js as the 4th argument")

body = markdown.markdown(
    text,
    extensions=["tables", "fenced_code", "codehilite", "sane_lists", "toc"],
    extension_configs={"codehilite": {"guess_lang": False, "css_class": "hl"}},
)
# Long paths in tables: allow a line break after each slash
def break_paths(cell):
    return re.sub(r"<code>(.*?)</code>", lambda code: "<code>" + code[1].replace("/", "/<wbr>") + "</code>", cell[0], flags=re.S)
body = re.sub(r"<td.*?</td>", break_paths, body, flags=re.S)
# A line that introduces a table, a code block or a diagram stays on the same page
body = re.sub(r"<p>(?=(?:(?!</p>).)*:(?:</strong>)?</p>)", '<p class="lead">', body, flags=re.S)

script = ""
if diagrams:
    for number, diagram in enumerate(diagrams, 1):
        body = body.replace(f'<div class="diagram-{number}"></div>', f'<pre class="mermaid">{htmllib.escape(diagram)}</pre>')
    # Scaled by width and height. CSS zoom would cut off the text
    script = f"""<script src="{pathlib.Path(sys.argv[4]).resolve().as_uri()}"></script>
<script>
const size = {{ useMaxWidth: false }};
mermaid.initialize({{ startOnLoad: false, flowchart: {{ ...size, rankSpacing: 36 }}, sequence: size, class: size, state: size, er: size }});
document.fonts.ready.then(() => mermaid.run()).then(() => document.querySelectorAll(".mermaid svg").forEach(svg => {{
    const box = svg.viewBox.baseVal;
    const scale = Math.min(0.72, 640 / box.width, 720 / box.height);
    svg.setAttribute("width", box.width * scale);
    svg.setAttribute("height", box.height * scale);
    svg.style.maxWidth = "none";
}}));
</script>"""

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
.hl code, pre code {{ background: none; padding: 0; font-size: 7.8pt; }}
table {{ border-collapse: collapse; width: 100%; margin: 10px 0; font-size: 9.5pt; }}
th, td {{ border: 1px solid #d0d7de; padding: 5px 8px; vertical-align: top; text-align: left; }}
th {{ background: #f0f2f5; }}
tr {{ break-inside: avoid; }}
.lead {{ break-after: avoid; }}
.mermaid {{ text-align: center; margin: 12px 0; break-inside: avoid; }}
.mermaid foreignObject {{ overflow: visible; }}
hr {{ border: none; border-top: 1px solid #d0d7de; margin: 20px 0; }}
a {{ color: #0969da; text-decoration: none; }}
{css}
</style></head><body>{body}{script}</body></html>"""
dst.write_text(page, encoding="utf-8")
print(f"wrote {dst}, {len(diagrams)} diagrams")
