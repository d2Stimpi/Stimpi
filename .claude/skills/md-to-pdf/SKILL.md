---
name: md-to-pdf
description: Convert a Markdown document (such as a report in Stimpi/Docs/) into a styled A4 PDF with syntax-highlighted code, tables and no browser header/footer. Use when asked to make a PDF out of a .md file, export a report to PDF, or regenerate a PDF after the Markdown changed.
---

# Markdown to PDF

Two steps: `md2html.py` (in this folder) turns the Markdown into a self-contained, print-styled HTML file, then headless Microsoft Edge prints that HTML to PDF. No pandoc, wkhtmltopdf, node or poppler is installed on this machine, so don't look for them.

## Tools on this machine

| Tool | Path / note |
|---|---|
| Python 3.14 | `C:/Users/d2sti/AppData/Local/Python/pythoncore-3.14-64/python.exe`. Plain `python` on PATH is the Microsoft Store stub and fails. |
| Edge | `C:/Program Files (x86)/Microsoft/Edge/Application/msedge.exe` (Chrome at `C:/Program Files/Google/Chrome/Application/chrome.exe` takes the same flags) |
| `markdown`, `pygments` | Not installed globally. Install them into the session scratchpad with `pip --target` (step 1). |

## Steps

Use the Bash tool. Set `S` to the session's scratchpad directory (forward slashes) and `SKILL` to this skill's folder.

1. **Install the Python packages** into the scratchpad, once per session (skip if `$S/pylib/markdown` exists):
   ```bash
   PY="/c/Users/d2sti/AppData/Local/Python/pythoncore-3.14-64/python.exe"
   "$PY" -m pip install --quiet --target "$S/pylib" markdown pygments
   ```

2. **Check the output path.** The PDF goes next to the Markdown with the same name (`Foo.md` → `Foo.pdf`) unless the user names another place. If a PDF already exists there, run `git ls-files --error-unmatch <pdf>`:
   - tracked and committed: overwriting is safe; tell the user it can be restored with `git restore <pdf>`.
   - untracked: ask before overwriting, or write to a new name.

3. **Render HTML, then print to PDF:**
   ```bash
   "$PY" -I "$SKILL/md2html.py" "C:/path/to/Doc.md" "$S/Doc.html" "$S/pylib" && \
   "/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" --headless=new --disable-gpu \
     --no-pdf-header-footer --print-to-pdf="C:\\path\\to\\Doc.pdf" "file:///$S/Doc.html"
   ```
   Edge prints `N bytes written to file ...` on success. It can also print unrelated `ERROR:...sync...` network lines, which are harmless. Don't pipe its output through `tail -1`, and confirm success with `ls -la` on the PDF.
   - `--print-to-pdf` needs a Windows path with backslashes, written as `\\` inside double quotes in bash.
   - The `file:///` URL takes the forward-slash drive path (`file:///C:/...`).

4. **Check the result.** The Read tool can't render PDF pages here (no `pdftoppm`), so screenshot the HTML instead and look at it:
   ```bash
   "/c/Program Files (x86)/Microsoft/Edge/Application/msedge.exe" --headless=new --disable-gpu \
     --window-size=900,2400 --screenshot="C:\\...\\scratchpad\\preview.png" "file:///$S/Doc.html"
   ```
   Then Read `preview.png`. Check that the headings, tables, code blocks and inline code render.

5. **Report** the PDF path and size, whether an existing file was replaced (and how to restore it), and anything that didn't render right.

## What the styling does

`md2html.py` uses the `tables`, `fenced_code`, `codehilite` (Pygments `friendly` style), `sane_lists` and `toc` extensions. The CSS sets an A4 page with 18/16 mm margins, Segoe UI body text and Consolas code. Code blocks wrap long lines instead of being cut off at the page edge, and headings, code blocks and table rows are kept from splitting across pages. To change the look, edit the `<style>` block in `md2html.py`.

Relative links in the Markdown (for example to a companion `.md`) stay as links in the PDF but won't resolve outside the repo.
