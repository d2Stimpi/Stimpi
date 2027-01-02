# Code review: paths, config.ini and the Runtime as a game (M2)

| | |
|---|---|
| Branch | `ProjectManager`, local |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), sections 4.2 to 4.5 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It read the code, and didn't build or run it |
| Result | 14 findings, 2 of them high: 12 fixed, 1 partly fixed, 1 open |

## Commits

| Commit | Content |
|---|---|
| `e6a47a9` | Reviewed: textures are copied into the project, asset paths are relative |
| `e618297` | Reviewed: the Runtime plays an exported game, fixed paths, `config.ini` |
| `22aaa7d` | Reviewed: the Editor opens the last used project |
| `9c4e3d6` | Reviewed: a scene file that can't be read no longer ends the application |
| `a080608` | Fixes for this review, not reviewed again |

## Findings

| # | Severity | Finding | Found in | New? | Status |
|---|---|---|---|---|---|
| 1 | **High** | Quick Save can overwrite a scene that couldn't be read with an empty one | `9c4e3d6` | New | Fixed |
| 2 | **High** | The Runtime crashes if the scene has no main camera | `e618297` | New | Fixed |
| 3 | Medium | A project without a `resources` folder can't save its asset registry | `22aaa7d` | On `main` too | Fixed |
| 4 | Medium | Valid YAML with wrong content still ends the application | `9c4e3d6` | On `main` too | Fixed |
| 5 | Medium | `OnCreate` of scripts runs before the camera is set | `e618297` | New in the Runtime | Fixed |
| 6 | Medium | Destroying the entity of the main camera leaves an invalid pointer | | On `main` too | Fixed |
| 7 | Low | `New > Scene` outside the assets folder does nothing, without a message | `e6a47a9` | New | Fixed |
| 8 | Low | `--game-dir` fails with characters such as umlauts | `e618297` | New | Fixed |
| 9 | Low | A game can't start from a folder with characters outside the Windows code page | | On `main` too | **Open** |
| 10 | Low | Absolute paths in old registries aren't converted | `e6a47a9` | On `main` too | Fixed |
| 11 | Low | `CreateGameFolder.bat data` can delete files in a wrong folder | `e618297` | New | Fixed |
| 12 | Low | Resizing a detached panel changes the size of the main window | `e618297` | New | Fixed |
| 13 | Low | Gaps in the tests | all | New | **Partly fixed** |
| 14 | Low | Outdated documentation | all | New | Fixed |

All fixes are in `a080608`, except 14, which is in the commit that added this file.

### Details

- **1:** `LoadScene` returns `false` and the active scene stays open. Quick Save asks for a file if the scene has none. Tests: `SceneLoadTest`.
- **2:** confirmed, the log of a game without its scene stopped at the first frame. The window is black now, and the log says why.
- **3:** saving creates missing folders, and the Editor shows a message if it fails.
- **6:** another main camera is used if there is one. Test: `SceneLoadTest.RenderCameraIsNotUsedAfterItIsRemoved`.
- **9:** example: a folder with a Cyrillic name on a western Windows. Many places use `path::string()`, which can't convert such names. The application now shows a message instead of just closing. To be fixed before games are given to other people.
- **13:** not tested automatically: `ProjectManager::OpenGame` (the tests already have a project open), `RuntimeLayer`, `EditorSettings`, and the window settings.

### For scene management

`RuntimeLayer` replaces a playing scene without calling `OnSceneStop`. This can't happen yet, because scripts can't load scenes.

## Checked without findings

Path separators on Windows and the web, name conflicts when copying textures, order of static initialisation, destruction at exit, `config.ini` parsing, script file watchers, loading graphs without writing them, build files.

## Tests after the fixes

- 115 tests pass in Debug.
- `DemoScene` plays from a copy of `Build/Game` outside the repo, with another working directory, and from a folder named `Mü ller`. Before the fixes, also in fullscreen and with another window size. The game wrote no files.
- `DemoScene` and its C# scripts run in the web build, in Chrome.
- The Editor opens `Sandbox`. Before the fixes, also a second project, and `Sandbox` if the last project doesn't exist.
- Not tested: the new menu items, messages and the texture dialog by hand, Release and Dist builds.
