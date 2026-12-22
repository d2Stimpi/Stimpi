# <Area>: Analysis

- **Scope:** <same as the Architecture document>.
- **Date:** <YYYY-MM-DD>, `<branch>` at `<short hash>` <"+ local changes in scope" if any>.
- **Method:** static code reading only. Nothing was built or run. Each finding points at the code it is based on.
- **Companion document:** [<Area>_Architecture.md](<Area>_Architecture.md) (how the code works).

---

## 1. Summary

<One paragraph: overall state of the area and where the weak spots are.>

| Area | State |
|---|---|
| <sub-area> | <Works / Works with caveats / Fragile / Broken / Missing>: <one line> |

**Findings:** <n> High, <n> Medium, <n> Low. Section 6 lists the fixes in priority order.

---

## 2. Correctness Findings

Severity: **High** = crash, undefined behavior, data loss or corruption, or a broken feature in a normal workflow. **Medium** = wrong behavior in a reachable but less common path, or an error path that crashes instead of reporting. **Low** = latent, leak at shutdown, dead or misleading code, cosmetic.

### H1. <Defect stated as a fact>

<Where and why: file:line and the cause.>

```cpp
// Stimpi/src/Stimpi/<path>.cpp:<from>-<to>
<verbatim excerpt>
```

**Failure scenario:** <concrete steps or inputs → what goes wrong>.

**Fix:** <what to change>.

```cpp
// Suggested fix
<code>
```

### M1. <…>

### L1. <…>

<"None found." under any severity with no findings, e.g. "No High findings.">

---

## 3. Functional Gaps

<Features that are missing, stubbed, half-done or marked TODO, with locations. Bullets or a table:>

| Gap | Where | Effect |
|---|---|---|
| <gap> | `<file:line>` | <what the user/developer can't do> |

## 4. Performance Observations

<Hot paths, per-frame allocations, lookups by string, redundant work, copies. Say how often each runs (per frame, per entity, per load) so the cost is clear. Snippets where they help.>

## 5. Design and Maintainability Notes

<Coupling, naming, duplication, ownership confusion, missing tests, error handling style, things that make the next change hard. Not bugs.>

## 6. Recommended Fix Order

1. **<H1>** <one line: why first: impact vs effort>.
2. …

## 7. Changes since previous report

<"First report." or, for each previous finding: Fixed / Still open (new id) / No longer applies; then the new findings.>

| Previous | Status | Notes |
|---|---|---|
| <old id> | <Fixed / Still open as Hx / No longer applies> | <what changed> |
