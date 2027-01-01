# Code review: the export window (M5)

| | |
|---|---|
| Branch | `ProjectManager`, local |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), section 7 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It read the code, and didn't build or run it |
| Result | 8 findings, none of them high: all fixed, and the older bug next to finding 1 in M6 |

Previous review: [ProjectManager_M4.md](ProjectManager_M4.md)

## Commits

| Commit | Content |
|---|---|
| `d780a5a` | Reviewed: keep or replace changed files, unsaved changes |
| `d1420ec` | Reviewed: `ExportWindow`, `CreateGameFolder.bat` only for the web build |
| `b667a26` | Fixes for this review, not reviewed again |

## Can it lose a file that should be kept?

**No such case was found.** A file that is kept is not written or deleted, also if the export fails halfway. A file that is changed while the question is open stops the export.

## Findings

| # | Severity | Finding | New? | Status |
|---|---|---|---|---|
| 1 | Medium | "Save scene" in the window can write the played scene over its file | New | Fixed |
| 2 | Medium | A scene that is changed while the window is open is exported from its old file, and the warning comes after it | New | Fixed, it asks first |
| 3 | Low to medium | After a failed "Save As" the scene counts as saved | Partly | Fixed, and the Editor shows a message |
| 4 | Low | The result and the hint about unsaved settings can be out of date | New | Fixed |
| 5 | Low | An invalid window size in the project file is logged in every frame | New | Fixed |
| 6 | Low | A relative output folder is in the working directory of the Editor, without showing it | New | Fixed, it is in the project folder and shown completely |
| 7 | Low | The design document doesn't match the code | New | Fixed in the document, which is not committed yet |
| 8 | Low | Gaps in the tests | New | Fixed |

**Fixed in M6 (`fda4b19`), older than M5:** `File > Quick Save` had the problem of finding 1. While a scene was played, it saved the played state over the scene file.

## Found while testing, before the review

- A scene file from an older version was reported as unsaved. The scene is now compared with how it was loaded.
- The animations of a component were saved in a random order, so saving could change the file without a change in the scene.
- An asset that is in the registry more than once couldn't be selected in the search popup. Each path is now listed once, and only if the file exists.

## Checks

- All projects and the web build are built in Debug, 150 tests pass.
- Tried in the running Editor, with a copy of the project: export, both questions, keep and replace, play and stop, a folder with other files, a relative folder, a folder name with special characters, an always included asset.
- An exported `DemoScene` was played from another folder.
- Not tried: the folder dialog ("..."), "Open folder", Release and Dist.
