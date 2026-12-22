# <Area>: Architecture and Implementation

- **Scope:** <folders/files>, plus <dependencies read for context, and why>.
- **Date:** <YYYY-MM-DD>, `<branch>` at `<short hash>` <"+ local changes in scope" if gather.ps1 reported any>.
- **Method:** static code reading only. Nothing was built or run.
- **Companion document:** [<Area>_Analysis.md](<Area>_Analysis.md) (findings, gaps, fix order).

---

## 1. Overview

<One or two paragraphs: what this area is for, who uses it (engine, editor, runtime, scripts), and the one or two design ideas that explain most of the code.>

| Item | Value |
|---|---|
| Files | <n> files, <total> lines |
| Main types | `<TypeA>`, `<TypeB>`, … |
| Entry points | `<Function>` (<file:line>), … |
| Depends on | <subsystems / libraries> |
| Used by | <subsystems / projects> |

## 2. Files

| File | Lines | Role |
|---|---|---|
| `<path>` | <n> | <one line> |

## 3. Types and responsibilities

<A tree or diagram of the main types and what each owns. A bare code fence with a text tree works well:>

```
TypeA (static, state in s_Data)
 ├─ owns:  ...
 └─ uses:  ...
TypeB   one line on what it wraps or does
```

### 3.1 <TypeA>

<Responsibilities, key members, invariants it maintains. Include a short excerpt of the declaration when it helps:>

```cpp
// Stimpi/src/Stimpi/<path>.h:<from>-<to>
<verbatim excerpt>
```

### 3.2 <TypeB>

<…one subsection per important type…>

## 4. Lifecycle and control flow

<Initialization, per-frame work, shutdown, and any other important flows (e.g. hot reload, serialization). Use a numbered list or a call tree for each, with file:line on each step.>

### 4.1 Initialization

1. <step> (`<file:line>`)

### 4.2 <Per-frame / main flow>

```
Caller
  → Function (file:line)
       ├─ ...
       └─ ...
```

### 4.3 Shutdown

## 5. Data and state

<What state exists, where it lives (static, member, component, asset), who writes it, who reads it, and its lifetime. Threads: which thread each entry point is called on. Ownership of pointers and handles.>

## 6. Serialization and file formats

<YAML keys, file types, versioning. Include an example of the serialized form:>

```yaml
# Example (not from the codebase)
<sample>
```

<"Not applicable: <reason>" if the area serializes nothing.>

## 7. Integration points

<How the rest of the engine reaches this area and how it reaches out: events and listeners, ECS observers, C++↔C# internal calls (ScriptGlue / InternalCalls.cs), editor panels, asset importers, Renderer.>

## 8. Usage examples

<Short samples showing how this area is used, from C++ and/or C# as relevant. Prefer real call sites from the codebase (with location headers); add written samples only where no real one is clear.>

```cpp
// Example (not from the codebase)
<sample>
```

## 9. Extension guide

<How to add the usual new thing to this area (a new component type, a new internal call, a new asset type, a new shader node): the files to touch, in order. Reference an existing skill (e.g. add-component) instead of repeating it.>

## 10. Glossary

| Term | Meaning |
|---|---|
| <term> | <meaning in this codebase> |
