"""Verify code snippets in code-report documents against the source.

Each fenced block whose first line is a comment like `// path:12-20` or `# path:5`
must match the file's lines in that range, in order, ignoring leading/trailing
whitespace per line. Lines `// ...` / `# ...` are elisions (skip any number of lines).
Usage: python verify_snippets.py <stimpi_dir> <doc.md> [...]
"""
import re
import sys
from pathlib import Path

HEADER = re.compile(r'^\s*(?://|#)\s*([\w./\-]+):(\d+)(?:-(\d+))?\s*$')
ELISION = {'// ...', '# ...'}


def blocks(text):
    lines = text.splitlines()
    i = 0
    while i < len(lines):
        m = re.match(r'^(\s*)```(\w*)\s*$', lines[i])
        if m and m.group(2):
            indent = len(m.group(1))
            j = i + 1
            body = []
            while j < len(lines) and not re.match(r'^\s*```\s*$', lines[j]):
                body.append(lines[j][indent:] if lines[j][:indent].strip() == '' else lines[j])
                j += 1
            yield i + 1, body
            i = j + 1
        else:
            i += 1


def resolve(root, rel):
    for cand in (root / rel, root.parent / rel):
        if cand.is_file():
            return cand
    return None


def check(root, doc):
    ok = fail = 0
    for lineno, body in blocks(doc.read_text(encoding='utf-8')):
        if not body:
            continue
        m = HEADER.match(body[0])
        if not m:
            continue
        rel, a, b = m.group(1), int(m.group(2)), int(m.group(3) or m.group(2))
        src = resolve(root, rel)
        if not src:
            print(f'FAIL {doc.name}:{lineno} file not found: {rel}')
            fail += 1
            continue
        file_lines = src.read_text(encoding='utf-8-sig', errors='replace').splitlines()
        window = [l.strip() for l in file_lines[a - 1:b]]
        pos = 0
        problem = None
        elided = False
        for s in body[1:]:
            s = s.strip()
            if s in ELISION:
                elided = True
                continue
            if elided:
                try:
                    pos = window.index(s, pos) + 1
                except ValueError:
                    problem = f'line not found after elision: {s!r}'
                    break
                elided = False
            else:
                # blank lines inside the snippet may correspond to blank lines in source
                if pos < len(window) and window[pos] == s:
                    pos += 1
                else:
                    problem = f'mismatch at range offset {pos}: snippet {s!r} vs source {window[pos] if pos < len(window) else "<end>"!r}'
                    break
        if problem is None and not elided and pos != len(window):
            problem = f'snippet ends at offset {pos} but range has {len(window)} lines'
        if problem:
            print(f'FAIL {doc.name}:{lineno} {rel}:{a}-{b}: {problem}')
            fail += 1
        else:
            ok += 1
    print(f'{doc.name}: {ok} ok, {fail} failed')
    return fail


if __name__ == '__main__':
    root = Path(sys.argv[1])
    sys.exit(1 if sum(check(root, Path(d)) for d in sys.argv[2:]) else 0)
