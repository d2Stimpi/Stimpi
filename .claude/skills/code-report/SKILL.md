---
name: code-report
description: Write two report documents for one area of the Stimpi codebase (a subsystem, folder or set of classes) - an Architecture & Implementation document and an Analysis document (correctness findings, functional gaps, performance, design/maintainability), both with code snippets. Use when asked to document, report on, analyze or review a section of the code as a written report.
---

# Code report

Produces two Markdown documents in `Stimpi/Docs/` for one area of the code:

| Document | File | Answers |
|---|---|---|
| Architecture & Implementation | `Stimpi/Docs/<Area>_Architecture.md` | How does it work? |
| Analysis | `Stimpi/Docs/<Area>_Analysis.md` | What is wrong or missing, and what to fix first? |

`<Area>` is PascalCase with no spaces (`ScriptEngine`, `Renderer2D`, `AssetManager`, `NodeGraph`). The two documents link to each other and use the same scope, date and commit.

Templates: `templates/architecture.md` and `templates/analysis.md` in this skill folder. Follow them exactly: same section numbers, same headings, same order. A section with nothing to say keeps its heading and says `None found.` or `Not applicable: <reason>`. Never drop or renumber a section.

## Step 1. Pin down the scope

Turn the request into a concrete list of folders or files. Example: "the scripting" → `Stimpi/Stimpi/src/Stimpi/Scripting/`, `Stimpi/Stimpi-ScriptCore/`. Include the code the area directly depends on when it is needed to explain behavior (a component, an observer, a utility), and name it in the Scope line as such. If the request is ambiguous enough that two reasonable scopes differ a lot, ask the user before reading.

## Step 2. Gather the facts with the script

Run from the repo root:

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File .claude/skills/code-report/gather.ps1 -Area <Area> -Paths <path1>,<path2>
```

It prints the commit, branch, local changes in scope, every source file with its line count, recent commits touching the scope, and which `Docs/<Area>_*` files already exist. Use its output for the header block and the file table. Do not guess these values.

## Step 3. Read the code

Read every file in scope, not only headers. Follow calls out of the scope far enough to know what they do (entry points, callers, the threads that events come in on). Record `file:line` as you go. Every claim in either document must point at code.

## Step 4. Write the Architecture document

Fill `templates/architecture.md`. It describes the code as it is, without judgment: no findings, no "should". If something looks wrong while you write it, note it for the Analysis document instead.

## Step 5. Write the Analysis document

Fill `templates/analysis.md`.

**Severity rubric.** Use it exactly, and put it at the top of section 2:

- **High (H):** crash, undefined behavior, data loss or corruption, or a feature that is broken in a normal workflow.
- **Medium (M):** wrong behavior in a reachable but less common path; an error path that crashes instead of reporting.
- **Low (L):** latent bug, leak at shutdown, dead or misleading code, cosmetic.

Number findings `H1, H2, …, M1, …, L1, …` and order them by severity, then by impact. Each finding has, in this order:

1. A title that states the defect as a fact (`Removing a ScriptComponent never unregisters its instance`).
2. Where and why: `file:line` and the cause, a short paragraph.
3. A snippet of the current code (see the snippet rules).
4. A failure scenario: concrete steps or inputs and what goes wrong.
5. **Fix:** what to change, with a snippet of the suggested code when the fix is a code change of a few lines.

Sections 3-5 (gaps, performance, design) use short bullet points or tables. They may have snippets but don't need them. Section 6 (fix order) is a numbered list that refers to the finding ids.

## Step 6. Verify before saving

This is required. First run the snippet checker on both documents. It compares every snippet that has a `path:from-to` header against the source:

```powershell
py -3 -I .claude/skills/code-report/verify_snippets.py Stimpi Stimpi/Docs/<Area>_Architecture.md Stimpi/Docs/<Area>_Analysis.md
```

Fix every `FAIL` it reports. Then, for every finding and every line reference in the text:

- Re-open the cited file at the cited line and confirm the line number is right and the code matches the snippet character for character (apart from marked elisions). Removing indentation that every line of a snippet shares is allowed; the checker ignores leading whitespace.
- Re-check the reasoning of each H and M finding against the code: is the path really reachable, is there a guard elsewhere that you missed (a caller check, an early return, a lock)? Drop or downgrade a finding that does not hold, rather than hedging it.
- Anything you could not confirm from the code is labeled **Unverified** with the reason. Don't present it as a finding.

## Step 7. Previous reports

If `gather.ps1` reports that `Docs/<Area>_Analysis.md` already exists, read it first. In the new Analysis document, fill section 7 *Changes since previous report*: each old finding id is **Fixed** (say what changed), **Still open** (its new id), or **No longer applies**, plus a list of new findings. Overwrite both files. Git holds the old versions. If no previous report exists, section 7 says `First report.`

The existing `Docs/ScriptEngine_Analysis.md` predates this skill and combines both documents. Treat it as the previous report for `ScriptEngine`.

## Snippet rules (both documents)

Snippets exist to make the text clearer. Each one must earn its place.

- **Real code excerpts** start with a comment giving the location, and are verbatim:
  ````
  ```cpp
  // Stimpi/src/Stimpi/Scene/Component.cpp:77-80
  if (!component.m_ScriptInstance)
      ScriptEngine::OnScriptComponentRemove(entity);
  ```
  ````
  Lines left out are replaced with `// ...` (C++/C#) or `# ...` (YAML) on their own line. Don't reformat, rename or "tidy" the code.
- **Samples you wrote** (usage examples, suggested fixes, call sequences) start with `// Example (not from the codebase)` or `// Suggested fix`. Samples must compile in principle: real type names, real function signatures from the code.
- Keep snippets short: usually 3-15 lines, at most about 25. Show the lines that matter, not whole functions.
- Use the right language tag: `cpp`, `csharp`, `yaml`, `lua`, `glsl`. Use a bare fence for diagrams and call trees.
- Paths in snippet headers and in text are relative to `Stimpi/` for engine code (`Stimpi/src/...`, `Editor/src/...`, `Stimpi-ScriptCore/...`), the same convention as `CLAUDE.md`. `gather.ps1` prints paths from the repo root, so drop the leading `Stimpi/` when you copy them into a document.

## Writing rules

- The header block (scope, date, commit, method) is filled from `gather.ps1` and is honest about the method: say "static code reading only, nothing was built or run" unless you actually built, ran or tested something, and if so say what.
- Write plain statements. Avoid "might", "could potentially", "seems to" unless the uncertainty is real, and then say what it depends on.
- Use backticks for identifiers and file names.
- Ignore diffs in `imgui.ini`, `*.d2s` and `*.fab` files under `assets/` and `Editor/`; they change whenever the editor runs.

## When done

Tell the user the two file paths, the count of findings by severity, and the top 3 items from the fix order. Don't paste the documents into chat. Optional PDF export, only if the user asks and `pandoc` is installed:

```powershell
pandoc Stimpi/Docs/<Area>_Analysis.md -o Stimpi/Docs/<Area>_Analysis.pdf
```
