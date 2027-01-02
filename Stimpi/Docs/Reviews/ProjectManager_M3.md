# Code review: finding the files of a game (M3)

| | |
|---|---|
| Branch | `ProjectManager`, local |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), sections 6, 7 and 9 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It read the code, and didn't build or run it |
| Result | 15 findings, none of them high: 12 fixed, 1 partly fixed, 2 open |

Previous review: [ProjectManager_M2.md](ProjectManager_M2.md)

## Commits

| Commit | Content |
|---|---|
| `6e32d6f` | Reviewed: `ProjectExporter::BuildManifest`, `AssetDependencyCollector`, export settings |
| `d846482` | Fixes for this review, not reviewed again |

## Findings

| # | Severity | Finding | New? | Status |
|---|---|---|---|---|
| 1 | Medium | A missing animation, shader or animation texture is only a warning, but crashes the game | Crash on `main` too | Fixed |
| 2 | Medium | False warning for each prefab in a scene, because its entity is named after the file | New | Fixed |
| 3 | Medium | A starting scene outside the assets folder is left out without an error | New | Fixed |
| 4 | Medium | No warning for absolute paths, which only work on the developer's PC | New | Fixed |
| 5 | Low | No warning for an unknown shader in a script | New | Fixed |
| 6 | Low | A scene whose main camera is set by a script can't be exported | New | **Open**, question 15 of the design |
| 7 | Low | The check for a main camera accepts entities that the scene loader skips | New | **Open** |
| 8 | Low | A wrong export setting keeps the whole project from opening | New | Fixed |
| 9 | Low | Always included assets with characters such as umlauts aren't found | New | Fixed |
| 10 | Low | Names such as `NUL` are accepted for the game | New | Fixed |
| 11 | Low | False warning for URLs in scripts | New | Fixed |
| 12 | Low | A YAML alias to itself ends in an endless recursion | New | Fixed |
| 13 | Low | An absolute path with another case isn't found | New | Fixed |
| 14 | Low | Release binaries need Visual Studio too, but only Debug has a warning | New | Fixed, until M6 |
| 15 | Low | Gaps in the tests | New | **Partly fixed** |

All fixes are in `d846482`.

### Details

- **1:** the missing asset is logged, and the default shader or nothing is drawn. Checked with a copy of the game without the ground texture, a sprite sheet, an animation and the custom shader. Tests: `MissingAssetTest`. A missing texture is logged in every frame.
- **6:** the export stops, as decided in the design. The assets of the scene are listed now.
- **7:** only possible in a scene file that was edited by hand.
- **9:** no test for a path with such characters.
- **13:** no test.
- **15:** new tests for findings 1 to 5, 8, 10 to 12, and for reading a DLL from the C# compiler. Not tested: DLLs with a damaged string table or very long strings. `SandboxExportTest` uses the real `DemoScene`, so it can fail if that scene changes a lot.

## Checked without findings

All references between assets in components, script fields, animations and shader graphs. Calls from scripts that take the name of an asset. Assets that use each other. Reading the script DLLs, without endless loops or reading past the end of the file. The same binaries, Mono assemblies and engine files as in `CreateGameFolder.bat`.

## Tests after the fixes

- 133 tests pass in Debug.
- A folder with only the files of the manifest plays `DemoScene`. The project file, registry and `config.ini` were written by a script, which is part of M4.
- The Editor opens `Sandbox` with the same log as before. The web version builds, it was not run again.
- Not tested: Release and Dist builds, and the Editor's panel for an animated sprite with a missing asset.
