# Code review: Project and ProjectManager (M1)

| | |
|---|---|
| Branch | `ProjectManager`, local, based on `main` at `ae35fe4` |
| Design | [ProjectExporter.md](../Ideas/ProjectExporter.md), section 4.1 |
| Reviewed | 1 January 2027, by a separate Claude agent that didn't write the code. It read the code, and didn't build or run it |
| Result | No high severity findings. 7 findings, all fixed |

## Commits

| Commit | Content |
|---|---|
| `fb771dc` | Commit 1, reviewed: `Project` becomes an object, `ProjectManager` replaces `ResourceManager` |
| `ec45dcd` | Commit 2, reviewed: `ProjectDir` removed |
| `554458d` | Fixes for this review, not reviewed again |
| `8a34ab3` | Design document committed, `CLAUDE.md` corrected |
| `e6a47a9` | Fix for finding 1, reviewed with [M2](ProjectManager_M2.md) |

Show a commit with `git show <commit>`, or everything with `git diff main..ProjectManager`.

## Findings

| # | Severity | Finding | Found in | New? | Status | Fixed in |
|---|---|---|---|---|---|---|
| 1 | Medium | Absolute asset paths get into the registry | `ec45dcd` | On `main` too | Fixed | `e6a47a9` |
| 2 | Low | Asset registry isn't saved if the project file can't be written | `fb771dc` | New | Fixed | `554458d` |
| 3 | Low | `OpenProject` can throw, although it promises not to | `fb771dc` | Exceptions on `main` too | Fixed | `554458d` |
| 4 | Low | `ProjectTest.SaveAndLoad` doesn't test saving the asset registry | `fb771dc` | New | Fixed | `554458d` |
| 5 | Low | The design document isn't on the branch | both | New | Fixed | `8a34ab3` |
| 6 | Low | Docs still describe `ProjectDir` and `ResourceManager` | `ec45dcd` | New | Fixed for the web guide | `554458d` |
| 7 | Low | `CLAUDE.md` is wrong about the Runtime's asset manager | `ec45dcd` | On `main` too | Fixed | `554458d`, `8a34ab3` |

### 1. Absolute asset paths get into the registry (fixed)

- **Where:** `Editor/src/Gui/SpriteAnimPanel.cpp:16`, the texture dialog of the sprite component in `SceneHierarchyWindow.cpp`, and `File > New > Scene` in `MainMenuBar.cpp`.
- **Problem:** they register the full path of the file. `SpriteAnimPanel` does it on every start of the Editor, so each start followed by saving the project adds an entry. `Sandbox_Registry.d2ar` has 7 such entries under `D:/GitHub/Stimpi`.
- **Effect:** a copied project still loads these files from the original folder, or not at all on another PC. An exported game would have the same problem.
- **Fix:** `AssetManagerEditor` makes paths relative to the assets folder. A texture from outside of it is copied to `assets/textures`, which is logged. Other files from outside are refused. Tests: `ProjectTest.RegistryHasRelativePaths`, `ProjectTest.ImportTextureCopiesToTheAssetsFolder`.
- **Remaining:** the 7 old entries are still in `Sandbox_Registry.d2ar`. No scene, prefab or animation uses them.

### 2. Asset registry isn't saved if the project file can't be written (fixed)

- **Problem:** `Project::Save` returned after the first failure. On `main`, both files were always tried. With a read-only `.d2sproj`, the handles of new assets were lost, while saved scenes used them.
- **Fix:** both files are always tried, and the result is `false` if one fails. Test: `ProjectTest.SaveWithoutProjectFileAccess`.
- **Remaining:** a failure is only visible in the log, the Editor shows no message.

### 3. OpenProject can throw, although it promises not to (fixed)

- **Problem:** a broken `.egh` file in `resources/vs` ended the application without naming the file, when the new project was already active. `Project::Load` only handled YAML errors, not errors of the file system.
- **Fix:** `LoadProjectExecTrees` logs and skips a broken file. `Project::Load` handles every exception. Test: `ProjectTest.BrokenGraphFiles`.

### 4. SaveAndLoad doesn't test saving the asset registry (fixed)

- **Problem:** the registry is only written in editor mode, and the tests don't run in it. The test read back its own input.
- **Fix:** the test switches to editor mode, and checks an asset that was added before saving.
- **Remaining:** the active project can't be closed yet, so there is no test for `OpenProject` with a broken file, for registering shaders or for the listeners. To be added with switching projects.

### 5. The design document isn't on the branch (fixed)

The commit messages refer to `ProjectExporter.md`. It was only staged in the working copy, and is committed now.

### 6. Docs still describe ProjectDir and ResourceManager (fixed for the web guide)

- **Fix:** `RuntimeWeb_Guide.md` is corrected.
- **Remaining:** `RuntimeWeb_Guide.pdf` has the old text. `Ideas/EmscriptenEngineTodo.md`, `Testing/EngineTesting_Strategy.md` and the presentation mention old names, they describe the code of their time. `Editor/.d2sproj` is an old project file that seems unused.

### 7. CLAUDE.md is wrong about the Runtime's asset manager (fixed)

- **Problem:** it says that the Runtime uses `AssetManagerRuntime`. `EDITOR_OVERRIDE_FALLBACK` in `Project.cpp` always selects `AssetManagerEditor`. `ProjectManager::ActivateProject` depends on that.
- **Fix:** a TODO in `ActivateProject`.
- **Fix:** the sentence in `CLAUDE.md` is corrected.

## Checked without findings

Order of steps when a project becomes active, shader registration, use of the active project before it is set, destruction at exit, threads, listeners, error detection when writing files, working directory, includes, leftover references in code and build files.

## Tests after the fixes

- 102 tests pass in Debug, 10 of them new (`ProjectTest`).
- The Editor and Runtime start with `DemoScene`, and log the same lines as after `fb771dc`.
- Not tested: play mode and the menus by hand, Release builds.
