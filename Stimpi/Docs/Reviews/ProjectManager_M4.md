# Code review: exporting a game to a folder (M4)

| | |
|---|---|
| Branch | `ProjectManager`, local |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), sections 7 and 9 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It read the code, and didn't build or run it |
| Result | 18 findings, none of them high: 15 fixed (2 of them in M5), 3 partly fixed |

Previous review: [ProjectManager_M3.md](ProjectManager_M3.md)

## Commits

| Commit | Content |
|---|---|
| `eeff4e0` | Reviewed: a starting scene without a main camera is a warning |
| `01f26d6` | Reviewed: `ProjectExporter::Export`, `ExportFolder` |
| `21b980d` | Fixes for this review, not reviewed again |

## Can it delete files that it didn't write?

**Not outside the output folder**, also not with an edited `export_manifest.yaml` or links to other folders. Inside of it, findings 1 and 2 were possible.

## Findings

| # | Severity | Finding | New? | Status |
|---|---|---|---|---|
| 1 | Medium | After a failed export, a file of the user can count as exported, and is deleted by the next one | New | Fixed |
| 2 | Medium | Changed files are replaced without a message, such as `config.ini` | New | Fixed |
| 3 | Medium | Two registry entries that only differ in case make each export fail, after the old one is deleted | New | Fixed |
| 4 | Medium | The last export is deleted before it is known that all files exist | New | Fixed |
| 5 | Medium | Files that the game needs are deleted if they are in the output folder | New | Fixed |
| 6 | Medium | If the game is running, most of it is deleted before the export stops | New | Fixed |
| 7 | Medium | If writing the list fails, the folder can't be used for an export again | New | Fixed |
| 8 | Medium | A game doesn't start from a folder with characters outside the Windows code page | On `main` too | **Partly fixed**, same as finding 9 of M2 |
| 9 | Low | If the list is a link, the file it links to is overwritten | New | Fixed |
| 10 | Low | The list can contain itself | New | Fixed |
| 11 | Low | A file where a folder is needed is only noticed after deleting | New | Fixed |
| 12 | Low | Renaming `Ä.png` to `ä.png` blocks the export | New | Fixed |
| 13 | Low | Unsaved project settings are exported, unsaved scenes are not | New | **Partly fixed**, documented. The window of M5 has to warn |
| 14 | Low | An empty manifest deletes the last export | New | Fixed |
| 15 | Low | Settings with line breaks or outer spaces damage `config.ini` | New | Fixed |
| 16 | Low | Some error texts are unclear, or have wrong umlauts | New | Fixed in M5 (`d780a5a`) |
| 17 | Low | `CreateGameFolder.bat` and the exporter can't use the same folder | New | Fixed in M5 (`d1420ec`), the script only creates the data of the web build |
| 18 | Low | Gaps in the tests | New | **Partly fixed** |

All fixes are in `21b980d`.

### Details

- **1, 2:** the list has a checksum of each file. If one was changed, the export stops, names the file, and changes nothing. If the application is closed during an export, there are no checksums, and the next export deletes the listed files.
- **6:** the exe and the DLLs next to it are deleted first. Windows doesn't allow that while the game runs.
- **8:** exporting to such a folder is an error now, and an asset name with characters such as umlauts a warning. A player can still move a game to such a folder.
- **15:** not checked: a section with another case, such as `window`, which the Runtime ignores.
- **16:** the message for a damaged list is fixed.
- **18:** not tested: a full disk, links to other folders, and the message for folders of finding 8.

## Checked without findings

Paths with `..`, absolute and network paths in the list. Links to other folders. Output folders in `bin/` or the Mono folder. Read-only files. Files that are not from an export are never overwritten. The normal project file is written as before. The Runtime reads the project, registry and `config.ini` of the game.

## Tests after the fixes

- 146 tests pass in Debug.
- A copy of the exported `DemoScene` plays from another folder and working directory, and changes none of its files.
- The Editor opens `Sandbox` with the same log as before. The web version builds, it was not run again.
- Not tested: Release and Dist builds, and a PC without the repo. The repo folder was not renamed, as the design suggests, because Visual Studio was open.
