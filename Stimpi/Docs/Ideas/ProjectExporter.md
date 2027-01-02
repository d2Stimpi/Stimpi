# Project exporter: from project to playable folder

Draft 10, 1 January 2027, based on `main` at `ae35fe4`. **M1 to M6 are implemented** on the branch `ProjectManager`, with the reviews in [Docs/Reviews](../Reviews/). Section 3 describes the state before M1.

**How to comment:** add a line such as `> **AS:** why not X?` where it applies. Settled points move to [section 12](#12-decisions).

## 1. Summary

**Proposal: a `ProjectExporter` that first builds a list of everything the game needs (`ExportManifest`), then copies it to a folder that runs without the engine's source or the editor.** Before that, `Project` and the paths in the engine have to be prepared (section 4).

- What the game needs is found by following references from the starting scene. The YAML files are scanned, no asset is loaded.
- Building the manifest and copying the files are separate steps, so the editor can preview an export and tests can check it without writing files.
- An exported game has a fixed folder layout, so the engine knows where everything is. `config.ini` holds the settings that can be changed without the editor.
- `Project` becomes an object that represents one project, and `ResourceManager` becomes `ProjectManager`, which opens and switches projects.

## 2. Goals

**Version 1**

- Handle the preparation steps first (section 4).
- Export the open project from the editor (`Project > Export`) to a folder of loose files.
- Include only assets that are used, plus a list of assets to always include.
- Report missing and unregistered assets before anything is copied.
- Run on a Windows PC without Visual Studio or the repo.

**Not in version 1**

- Packing assets into one file, or converting them to faster formats. `AssetManagerRuntime` stays a stub.
- Scene management: loading, transitions, preloading. It gets its own design document, section 7 has what the exporter needs from it.
- An installer, code signing, or a web export.
- Building the engine or the scripts. The export uses what is already built.

## 3. Current state

### Who owns what

| Data | Owner | Change needed |
|---|---|---|
| Project settings and folders | `Project`, `ProjectConfig` | Static class today, becomes an object (section 4) |
| Which assets exist (handle, type, path) | `AssetManagerEditor` | Read access to the registry |
| Opening projects, "project changed" listeners | `ResourceManager` | Becomes `ProjectManager` (section 4) |
| Writing text files | `ResourceManager::WriteToFile` | Moves to `FileSystem`, and has to report errors |
| What the game needs | Nobody | New classes |

`ResourceManager` tracks no resources, despite its name. Its path getters forward to `Project`, and it already loads the default project and keeps the listeners. That makes it a good start for `ProjectManager`.

### Problems that affect the export

| ID | Problem | Effect on an exported game | Needed for |
|---|---|---|---|
| P1 | `yaml-cppd.dll` is a debug build, linked in every configuration. It needs `MSVCP140D.dll` and `ucrtbased.dll` | **Doesn't start on a PC without Visual Studio**, and these DLLs may not be redistributed | M6 |
| P2 | `ProjectDir` is saved as an absolute path, and is only ignored if it doesn't exist | On the dev PC, the exported game would load assets from the repo, which hides missing files | M1 |
| P3 | `../Sandbox.d2sproj` and `../mono/lib/mono/4.5` are relative to the working directory | The folder layout is fixed, and a wrong working directory breaks the game | M2 |
| P4 | `ExecTreeRegistry::RegisterExecTree` saves each `.egh` file again while loading it | The game writes to its own folder, which fails in `Program Files` | M2 |
| P5 | The Runtime waits for `P` to start playing, and then writes `tmp.d2s`. Until then, the mouse moves an editor camera | Not usable as a game | M2 |
| P6 | The Runtime is a `ConsoleApp` | A console window opens with the game | M6 |
| P7 | The Release build needs the VC++ runtime (`MSVCP140.dll`, `VCRUNTIME140.dll`, `VCRUNTIME140_1.dll`), which is not part of Windows | Doesn't start on a PC where no other program installed it | M6 |

### State of the asset registry

`Sandbox_Registry.d2ar` has 90 entries:

- **9 point to files that don't exist.** 7 of them are absolute paths under `D:/GitHub/Stimpi`. Six are the same texture, probably from `SpriteAnimPanel.cpp:16`, which registers an absolute path each time the panel is created.
- **The three prefabs in `assets/` are not registered:** `Player.fab`, `Demo.Projectile.fab` and `UI_Icon_1.fab`. The registry only has the old `scenes\Player.fab`, which no longer exists.

An export only copies what is used, so dead entries are left out by themselves. A prefab without a handle can't be referenced by a scene, so it has to be registered first.

## 4. Preparation steps

### 4.1 `Project` and `ProjectManager`

`Project` is a static class today, so there can only ever be one, and opening a second one mixes the two. `File > Open > Project` already has these problems:

| What | Today, when another project is opened |
|---|---|
| Asset registry, loaded assets | **Kept.** The new registry is added to the old one, and saving the project then writes both |
| `ShaderRegistry`, `ExecTreeRegistry` | Kept, and a shader with the same file name as an old one is ignored |
| `ScriptRuntime` | Reads its paths once, in its constructor. The scripts of the old project stay in use |
| Active scene, undo history | Kept |
| "Project changed" listeners | Never called, so the content browser keeps showing the old folder |

**Proposal:** a `Project` object holds everything that belongs to one project. `ProjectManager` owns the active one. Only one project is open at a time, because the renderer, the script runtime and the registries above are shared by the whole process.

```mermaid
classDiagram
    class ProjectManager {
        -shared_ptr~Project~ m_ActiveProject
        -vector m_OnProjectChangedListeners
        +OpenProject(projectFile) bool
        +CloseProject()
        +GetActiveProject() Project
        +RegisterOnProjectChangedListener(listener)
    }
    class Project {
        -path m_FilePath
        -ProjectConfig m_Config
        -ProjectPaths m_Paths
        -shared_ptr~AssetManagerBase~ m_AssetManager
        +Load(projectFile, paths)$ Project
        +Save() bool
        +GetConfig() ProjectConfig
        +GetPaths() ProjectPaths
        +GetAssetManager() AssetManagerBase
    }
    class ProjectPaths
    class ProjectConfig
    class AssetManagerBase

    ProjectManager *-- "0..1" Project : active
    Project *-- ProjectConfig
    Project *-- ProjectPaths
    Project *-- AssetManagerBase
```

- **`Project::Load` only reads files.** It must not change global state, because the old project is still active, and stays active if loading fails. Today loading a registry also registers its shaders globally. That moves to the moment the project becomes active.
- **`ProjectDir` is removed from `.d2sproj`.** A project's folder is always the folder of its project file. This solves P2, and the project can be moved or cloned anywhere.

Switching projects:

```mermaid
flowchart TD
    A["OpenProject(file)"] --> B["Project::Load"]
    B -->|failed| X["Report it, the old project stays open"]
    B -->|ok| C["Stop playing, close the scene,<br/>clear the undo history"]
    C --> D["Clear the shader, ExecTree<br/>and node graph registries"]
    D --> E["Make the new project active,<br/>register its shaders and graphs"]
    E --> F["ScriptRuntime: new paths,<br/>catalog and file watchers"]
    F --> G["Call the listeners"]
    G --> H["Load the starting scene"]
```

Mono keeps running during a switch, because it can't be started twice in one process. Only the paths, the catalog and the watchers are replaced.

**The Editor opens the last used project at startup.** Its path is saved in `Editor/editor.ini`, which is not committed to git. If there is none, or the file no longer exists, `../Sandbox.d2sproj` is opened.

**Until switching works**, `File > Open > Project` can use this: it saves the new path and asks to restart the Editor. That avoids mixing two projects, with very little code.

**Where the rest of `ResourceManager` goes:**

| Function | New place |
|---|---|
| `LoadDefaultProject` | `ProjectManager::OpenProject`. The Editor opens the last used project, the Runtime its game, and Testing `Sandbox.d2sproj` |
| `GetProjectPath`, `GetAssetsPath`... | `Project::GetPaths()` |
| `WriteToFile`, `WriteToFileAppend`, `ClearFile` | `FileSystem`. They return `bool`, today a failed write goes unnoticed |
| `CompareYamlFileContent` | `YamlUtils` |
| `Test` | Removed |

About 100 lines use the static `Project` functions, and about 30 use `ResourceManager`. Most changes are mechanical, so this can be one commit without any change in behaviour, followed by one that makes switching work.

### 4.2 Engine files and project files

`resources/` holds both today. With one project this doesn't matter, but a second project would need its own copy of the engine's shaders and scripts.

| Belongs to | Files |
|---|---|
| Engine | `resources/shaders`, `resources/icons`, `resources/misc/fonts`, `Stimpi-ScriptCore.dll`, `mono/` |
| Project | `Sandbox_Registry.d2ar`, `Sandbox_GraphsRegistry.d2ar`, `resources/vs`, `assets/` |

A few editor icons, such as `folder.png` and `camera.png`, are also loaded from the project's `assets/textures`.

The paths are separated in code first. Moving the files is only needed once there is a second project.

### 4.3 Fixed paths

Two structs replace all the paths that are put together in different places today. Every subsystem gets its paths from them, and none builds its own:

```cpp
// The same for every project
struct EnginePaths
{
	std::filesystem::path m_ShadersDir;
	std::filesystem::path m_CoreScript;		// Stimpi-ScriptCore.dll
	std::filesystem::path m_MonoDir;

	static EnginePaths ForEditor();
	static EnginePaths ForGame(const std::filesystem::path& gameDir);
};

struct ProjectPaths
{
	std::filesystem::path m_AssetsDir;
	std::filesystem::path m_ScriptsDir;		// the project's own script DLLs
	std::filesystem::path m_RegistryFile;
	std::filesystem::path m_GraphsDir;		// .egh files

	static ProjectPaths ForEditor(const std::filesystem::path& projectFile, const ProjectConfig& config);
	static ProjectPaths ForGame(const std::filesystem::path& gameDir);
};
```

- **`ForGame` is used by the exporter and by the game.** The exporter copies files to the paths that the game reads them from, so the two can't get out of step.
- **`gameDir` is the folder of the exe** (`SDL_GetBasePath()`), not the working directory. This solves P3.
- **The Runtime always uses `ForGame`**, and the Editor and Testing always use `ForEditor`. This is decided at compile time, by the project that calls it (section 4.5).

| Subsystem | Uses today | Uses then |
|---|---|---|
| Asset manager, editor and later the runtime version | `Project::GetAssestsDir()`, registry name built from the project name | `m_AssetsDir`, `m_RegistryFile` |
| `ScriptRuntime` | `ResourceManager`, `MONO_LIB_PATH` | `m_CoreScript`, `m_ScriptsDir`, `m_MonoDir` |
| `Renderer2D`, `Scene` (built-in shaders) | `GetResourcesDir() / "shaders/..."` | `m_ShadersDir` |
| `ShaderImporter`, `ExecTreeRegistry` | `GetResourcesSubdir(VisualScripting)` | `m_GraphsDir` |

`ExecTreeRegistry` also has to stop saving graphs while loading them (P4).

### 4.4 `config.ini`

Holds what a player or tester may want to change without the editor:

```ini
[Game]
Name=MyGame

[Window]
Width=1280
Height=720
Fullscreen=false
VSync=true
```

```cpp
// Also used for Editor/editor.ini
class ST_API ConfigFile
{
public:
	bool Load(const std::filesystem::path& filePath);
	bool Save(const std::filesystem::path& filePath) const;

	// Returns the default if the key is missing or its value is invalid
	std::string GetString(const std::string& section, const std::string& key, const std::string& defaultValue) const;
	int GetInt(const std::string& section, const std::string& key, int defaultValue) const;
	bool GetBool(const std::string& section, const std::string& key, bool defaultValue) const;

	void Set(const std::string& section, const std::string& key, const std::string& value);

private:
	std::map<std::string, std::map<std::string, std::string>> m_Sections;
};
```

- **Extending it:** a subsystem reads its own section and gives a default. No other code changes, and old files keep working.
- **A missing file is not an error**, the defaults are used.
- **It is read before the window is created.** The size (`WindowConfiguration`) and the title (`"Stimpi Editor v1.0"`) are hardcoded today, also for the Runtime.
- **The starting scene, sorting layers and physics stay in the project file.** They are part of the game, not a preference (D12).
- **Changing options inside the game** needs a second file in `%APPDATA%` that overrides this one, because a game in `Program Files` can't write to its own folder. Not needed yet.

### 4.5 The Runtime is the game

The Runtime is the base of every exported game: no editor layer and no editor features. It only runs exported games, and there is no check for this at runtime.

```mermaid
flowchart TB
    subgraph Exe["Executables, decide at compile time"]
        ED["Editor<br/>RuntimeMode::EDITOR<br/>EnginePaths, ProjectPaths::ForEditor"]
        RT["Runtime<br/>RuntimeMode::APPLICATION<br/>EnginePaths, ProjectPaths::ForGame"]
        WEB["Runtime-Web<br/>same sources as Runtime"]
    end
    DLL["Stimpi<br/>one engine, uses the paths it is given"]
    ED --> DLL
    RT --> DLL
    WEB --> DLL
```

**What is removed from the Runtime:** the `P` key, `tmp.d2s`, and the mouse-controlled editor camera (P5). It loads the starting scene and plays it, with the scene's own main camera. A scene without a main camera stays black until a script sets one (D23).

**What the engine DLL still contains:** `Stimpi.dll` is shared with the Editor, so the Runtime can't leave out engine code by a compile switch of its own. There are two steps:

| Step | How | When |
|---|---|---|
| Editor features are not *used* | They check `Runtime::IsEditorMode()`: script hot reload and file watchers, saving assets, `CommandStack` | M2 |
| Editor features are not *included* | A separate build of the engine without them, such as a static library with its own define. `ST_SCRIPT_HOT_RELOAD 0` already does this for hot reload | Later |

The Runtime uses `AssetManagerEditor` until `AssetManagerRuntime` exists.

**Debugging the Runtime** then needs a game folder, because it can no longer open the development project. Debug and Release builds accept `--game-dir=<folder>`, and `Dist` doesn't. `premake5.lua` passes it to the Visual Studio debugger, with a folder that git ignores, such as `Stimpi/Build/Game`. This only changes *where* the game is, not how it is read. After changing a scene, the game has to be exported again, but for daily work there is play mode in the Editor.

**The web build is affected too:** it compiles the sources of the Runtime, so `build_web.bat` has to create the new layout in the same milestone, or the web build stops working.

## 5. Export output

The layout is fixed and the same for every game. Only the name of the exe changes:

```
MyGame/
  MyGame.exe                   Runtime.exe, renamed
  Stimpi.dll  SDL2.dll  yaml-cpp.dll
  msvcp140.dll  vcruntime140.dll  vcruntime140_1.dll   not in Debug
  config.ini                   see section 4.4
  export_manifest.yaml         list of the exported files, see section 7
  data/
    project.d2sproj            starting scene, sorting layers, physics
    registry.d2ar              only used assets
    assets/                    only used assets
      scripts/                 Demo-Script.dll, Sandbox-Script.dll
    graphs/                    <shader handle>.egh of the used shaders
    engine/
      shaders/                 built-in shaders, all of them
      scripts/                 Stimpi-ScriptCore.dll
      mono/                    only the needed assemblies
```

- **The registry is still needed:** scenes store handles, and the registry is what turns them into paths.
- **`project.d2sproj` has no paths** and no export settings.
- **Packing later:** `data/` can become one file next to the exe. The script and Mono DLLs may have to stay separate files.
- **Web:** the same `data/` folder, embedded in the page (section 4.5).

### Size

Most of the size today is not used by the game:

| Folder | Now | Needed |
|---|---|---|
| `mono/` | 78 MB | About 12 MB: `mscorlib`, `System`, `System.Core`, `System.Xml`, `System.Configuration`, `System.Security`, `System.Numerics`, `Mono.Security` |
| `resources/scripts/` | 25 MB, mostly the Roslyn compiler | 44 KB, `Stimpi-ScriptCore.dll` |
| `assets/` | 2.2 MB | Less, depends on the scenes |

The needed assemblies were found by following references from the three script DLLs. Assemblies that are only loaded by name at runtime don't show up this way, so this list has to be tested with a real export. Mono itself is linked into `Stimpi.dll` and needs no DLL.

## 6. Design

### Overview

```mermaid
flowchart LR
    subgraph Existing
        P["Project<br/>settings, paths"]
        AM["AssetManagerEditor<br/>asset registry"]
    end
    subgraph New
        PE["ProjectExporter"]
        DC["AssetDependencyCollector"]
        M["ExportManifest"]
    end
    UI["Editor<br/>export window"] --> PE
    P --> PE
    AM --> DC
    PE --> DC
    DC --> M
    PE --> M
    M -->|preview, warnings| UI
    M -->|Export| OUT["MyGame/"]
```

The new classes go in `Stimpi/src/Stimpi/Export/`, so `Testing` can use them. Only the window is in `Editor`.

### Classes

```mermaid
classDiagram
    class ProjectExporter {
        -shared_ptr~Project~ m_Project
        -ExportOptions m_Options
        +BuildManifest() ExportManifest
        +Export(manifest) bool
    }
    class AssetDependencyCollector {
        -vector m_Pending
        -unordered_set m_Visited
        +AddRoot(path)
        +AddScript(path)
        +Collect(manifest)
    }
    class ExportManifest {
        +vector m_Files
        +AssetRegistry m_Registry
        +vector m_Warnings
        +vector m_Errors
    }
    class ExportFile {
        +ExportFileType m_Type
        +path m_Source
        +path m_Destination
        +string m_ReferencedBy
    }
    class ExportConfig {
        +string m_GameName
        +vector m_AlwaysInclude
    }
    class ExportOptions {
        +path m_OutputDir
        +ExportBuildConfig m_BuildConfig
        +path m_MonoDir
    }
    class Project
    class ProjectConfig
    class AssetManagerEditor

    ProjectConfig *-- ExportConfig
    Project *-- ProjectConfig
    ProjectExporter --> Project : reads
    ProjectExporter *-- ExportOptions
    ProjectExporter ..> AssetDependencyCollector : uses
    ProjectExporter ..> ExportManifest : creates
    AssetDependencyCollector ..> AssetManagerEditor : reads registry
    ExportManifest *-- ExportFile
```

### Data

```cpp
// Saved in .d2sproj, as ProjectConfig::m_ExportConfig
struct ExportConfig
{
	std::string m_GameName = "Game";
	std::vector<FilePath> m_AlwaysInclude;	// assets and scenes that nothing references
	ConfigFile m_GameConfig;				// written to config.ini
};

enum class ExportBuildConfig { Debug, Release, Dist };

// Chosen for each export and not saved in the project, because it depends on the PC
struct ExportOptions
{
	std::filesystem::path m_OutputDir;
	ExportBuildConfig m_BuildConfig = ExportBuildConfig::Release;	// selects the folder in bin/
	std::filesystem::path m_MonoDir;		// empty: the one that the Editor uses
};

enum class ExportFileType { Binary, Asset, EngineResource, Script, Mono };

struct ExportFile
{
	ExportFileType m_Type;
	std::filesystem::path m_Source;			// absolute
	std::filesystem::path m_Destination;	// relative to the output dir
	std::string m_ReferencedBy;				// the first asset or script DLL that uses it, to explain why it is exported
};

// A file of the last export that was changed after it
enum class ChangedFileAction { Ask, Keep, Replace };
struct ExportChangedFile
{
	std::filesystem::path m_Path;			// relative to the output dir
	ChangedFileAction m_Action = ChangedFileAction::Ask;	// Export() fails if nothing is chosen
};

struct ExportManifest
{
	std::vector<ExportFile> m_Files;
	AssetRegistry m_Registry;				// only the exported assets
	std::vector<ExportChangedFile> m_ChangedFiles;
	std::vector<std::string> m_Warnings;	// the export can continue
	std::vector<std::string> m_Errors;		// the export can't continue
};
```

### Interfaces

```cpp
// Finds every asset that is used by the root assets, directly or through other assets
class ST_API AssetDependencyCollector
{
public:
	explicit AssetDependencyCollector(const Project& project);

	bool AddRoot(const std::filesystem::path& assetPath, const std::string& referencedBy);	// false if not registered
	void AddScript(const std::filesystem::path& assemblyPath);
	void Collect(ExportManifest& manifest);

private:
	void ScanScript(...);	// paths and shader names in the code
	void ScanYaml(...);

	std::vector<PendingAsset> m_Pending;		// handle, and what references it
	std::unordered_set<AssetHandle> m_Visited;	// each asset is scanned once, also stops cycles
};

class ST_API ProjectExporter
{
public:
	ProjectExporter(std::shared_ptr<Project> project, const ExportOptions& options);

	ExportManifest BuildManifest() const;			// only reads
	bool Export(const ExportManifest& manifest);	// copies and writes files
	const std::string& GetError() const;			// why Export() returned false

private:
	void AddAssets(ExportManifest& manifest) const;	// and the script DLLs, which are searched too
	void AddEngineResources(ExportManifest& manifest) const;
	void AddMono(ExportManifest& manifest) const;
	void AddBinaries(ExportManifest& manifest) const;

	std::shared_ptr<Project> m_Project;		// only read
	ExportOptions m_Options;
};
```

## 7. Export steps

```mermaid
sequenceDiagram
    actor User
    participant W as Export window
    participant E as ProjectExporter
    participant C as AssetDependencyCollector
    participant D as Disk

    User->>W: Project > Export
    W->>E: BuildManifest()
    E->>C: AddRoot(starting scene, always included)
    C->>D: read scenes, prefabs, animations
    C-->>E: used assets, warnings
    E->>E: add resources, scripts, binaries
    E-->>W: ExportManifest
    W-->>User: files, size, warnings, errors
    User->>W: confirm
    W->>E: Export(manifest)
    E->>D: write export_manifest.yaml
    E->>D: copy files
    E->>D: write project, registry, config.ini
    E-->>W: result
```

The exporter reads assets from disk, and the settings from the open project. If the open scene is part of the export and has unsaved changes, the export window warns, and asks whether to save it before it exports. Unsaved settings are exported too, which it also shows.

### Finding used assets

These references exist today, except for the dashed ones:

```mermaid
flowchart LR
    SC["Scene .d2s"] -->|PrefabComponent| PF["Prefab .fab"]
    SC -->|script field PrefabHandle| PF
    SC -->|SpriteComponent| TX["Texture"]
    SC -->|animation component| AN["Animation .anim"]
    SC -->|material| SH["Shader"]
    PF --> PF
    PF --> TX
    PF --> AN
    PF --> SH
    AN -->|by path| TX
    SH -->|by handle| GR["Shader graph .egh"]
    SC -.->|handle in a component, planned| SC
    DL["Script DLLs"] -.->|scene name in the code, planned| SC
```

Scenes, prefabs and animations are scanned value by value. The rules, in this order:

| Value | Action |
|---|---|
| Is a handle in the registry | Add the asset |
| Is the path of a registered asset | Add the asset |
| Key is `Shader` or ends in `Handle`, value isn't 0 and isn't in the registry | Warning: missing asset |
| Looks like the path of an asset, such as `a.png`, but isn't registered | Warning: missing asset |

**The script DLLs are searched too (D22).** Scripts already load assets by name, such as `AddAnimation("animations\\explosion01.anim")` and `SetMaterial("shader2.shader")`. In `DemoScene`, the scene references the same assets, so nothing would be missing there. An asset that is only named in the code would be. Every string literal that is the path of a registered asset, or the file name of a registered shader, adds that asset. Names of scenes are not searched yet (question 14).

- **Why not a list of known keys:** a new component would have to be added to the exporter too, and forgetting it would only show up as a missing asset in the exported game. The opposite mistake, an entity UUID that equals an asset handle, only copies a file too many, and is practically impossible with 64-bit random values.
- **Paths are needed, not only handles.** All 27 textures in the `.anim` files are stored as paths. Old scenes such as `PhysicsTest.d2s` have paths like `../assets/textures/Capture.JPG`. The collector should resolve them against the assets folder, as `SpriteComponent` does.
- **Paths are normalized before comparing.** `StartingScene` uses `/`, the registry uses `\`.
- **Shaders** are not YAML and are not scanned. Their `.egh` file is added and scanned, a graph can hold a handle. The exported registry must not contain unused shaders, because `Scene` loads every registered shader when it is created.

### Finding the scenes

**The scenes don't have to be selected by hand.** The engine refers to scenes by handle, and C# scripts by name. The details of the API are decided later, in the scene management document. This is the direction:

```mermaid
flowchart LR
    CS["C#<br/>SceneManager.LoadScene(&quot;Level2&quot;)"] -->|name| GL["Script glue"]
    GL -->|"FindAssetByName(SCENE, name)"| AM["Asset manager"]
    AM -->|handle| GL
    GL -->|"LoadScene(handle)"| SM["SceneManager, C++"]
```

- **The name is looked up in the asset registry**, with a new function in `AssetManagerBase`, so it also works with `AssetManagerRuntime`. Today the registry can only be searched by path.
- **Several scenes can have the same name**, as long as their paths are different. Loading by name takes the first one found. "First" needs a fixed order, such as sorted by path: the registry is an `unordered_map`, so its own order can differ between the Editor and the exported game.
- **A second function loads one exact scene**, by an identifier such as the handle or a generated index.
- **Renaming a scene file breaks scripts that use its name.** References by handle are not affected.

How the exporter finds each kind of reference:

| Reference | How it is found |
|---|---|
| Handle, such as the target scene of a transition component | Like any other asset, no extra code |
| Name in the code: `LoadScene("Level2")`, or a `const string` | By searching the script DLLs for the names of the registered scenes |
| Name built while the game runs: `LoadScene("Level" + n)` | **Not found.** It has to be added to `m_AlwaysInclude` |
| Handle or index written as a number in the code | **Not found**, a number can't be recognized as a scene. Same solution, unless the identifier comes from a saved field |

**Searching the DLLs:** a C# compiler stores every string literal in the DLL unchanged, together with its length. The exporter looks for exactly these bytes, for each registered scene name. If several scenes have that name, all of them are exported, so the game finds the same first one as the Editor. It needs neither Mono nor the C# source. A test with `Sandbox-Script.dll` found all 15 string literals that were compared with its source, and a shortened literal did not match.

- **It can find too much:** any string that equals a scene name counts, also in a script that no exported scene uses. The result is a scene that isn't needed, not a broken game.
- **It can't find names that are built at runtime**, so two checks help:
  - The export window shows the scenes that were found and where each is used, through `m_ReferencedBy`. For names, this is the script DLL.
  - In the exported game, loading a scene that isn't there logs an error with its name, and the current scene keeps running.
- **Until scripts can load scenes**, a game is the starting scene plus `m_AlwaysInclude`. The DLL search is added together with the C# function.

**What comes first, scene management or the exporter? The exporter** (D19). Scene management has little effect on it:

| Scene feature | Effect on the exporter |
|---|---|
| Transition trigger, such as a component with a target scene | None, if the scene is saved as a handle |
| Loading a scene by name from C# | The DLL search above |
| Preloading, unloading | None, it changes when a scene is loaded, not which files exist |
| Several scenes at once (`MultiScenes.txt`) | None, for the same reason |
| Packing each scene separately, to load faster | Affects packing, not version 1 |

Points for the scene management document:

- **The API:** by name, and by an exact identifier. If that is a generated index, it has to stay the same when scenes are added, and be the same in the Editor and the exported game. Handles already are.
- **A script that loads a scene is still running in the old one**, and destroying that scene also unloads its Mono domain. The change has to wait until the end of the frame.
- **`SceneImporter` returns an empty scene**, it doesn't read the file. Loading by handle has to do that, or take only the path from the registry.

The connection to the *preparation steps* is stronger: scene management changes `SceneManager`, which loads scenes by file path today, and should load them by handle. It is easier to do after M1, because then the active project and its assets are clearly owned. After M1, the exporter (M3 to M6) and scene management don't depend on each other, apart from the DLL search.

A game with several levels needs both. Until then, the exporter is tested with `DemoScene`, and the collector's tests use a scene file with a reference to another scene.

### Writing the output

A second export to the same folder has to remove files that are no longer needed, without deleting anything else. `export_manifest.yaml` lists what the previous export wrote, with a checksum of each file:

```mermaid
flowchart TD
    A{"Output folder<br/>empty or new?"} -->|yes| COPY["Write export_manifest.yaml,<br/>then the files"]
    A -->|no| B{"Has<br/>export_manifest.yaml?"}
    B -->|no| STOP["Error, nothing is changed"]
    B -->|yes| C{"Changed files have a decision,<br/>new files don't replace others,<br/>all sources exist?"}
    C -->|no| STOP
    C -->|yes| DEL["Delete only the files listed in it,<br/>except for those to keep"]
    DEL --> COPY
```

Paths in that file must be relative and stay inside the output folder, otherwise the export stops. If one of the new files exists and isn't in the list, it is someone else's file, and the export stops too, before anything is deleted.

**A file that was changed after the export is not replaced without asking**, such as a `config.ini` that was edited to try something. The export window asks each time whether to keep or replace it. "Keep" is the default for `config.ini`, "replace" for all other files. A file that is kept stays in the list with its old checksum, so the next export asks again.

### The export window

`Project > Export` in the Editor (`ExportWindow`):

- **Game:** the name, the window settings of `config.ini`, and the assets that are always included. They are saved in the project file.
- **Output:** the folder and the configuration. They depend on the PC, so they are saved in `editor.ini`, for each project. The default folder is `Build/Game` next to the project file, the one that the Runtime is started with in Visual Studio.
- **Content:** errors, warnings, and all files with their size and what uses them.

An export is not possible while the scene is played. The Mono folder (`ExportOptions::m_MonoDir`) is not in the window, it is always the one of the Editor.

`Build/` is in the folder of the `Sandbox` project, so only the assets and `resources` folders can't be used as output, not the whole project folder.

**This file is temporary.** Once the assets are packed, the output is a few files with known names, and a new export replaces them. `ExportManifest`, the struct in memory, stays: it is the list of what to pack.

## 8. Changes to existing classes

| Class | Change |
|---|---|
| `ProjectConfig` | Add `ExportConfig m_ExportConfig`, remove `m_ProjectDir` |
| `Project` | Static class becomes an object, one per project (section 4.1) |
| `ResourceManager` | Becomes `ProjectManager`, file functions move out (section 4.1) |
| `ScriptRuntime` | Gets its paths from `ProjectPaths` and `EnginePaths`, and can change them when the project changes |
| `ExecTreeRegistry` | Loading a graph no longer saves it |
| `Window` | Size and title come from the application, for the Runtime from `config.ini` |
| `RuntimeApplication`, `RuntimeLayer` | Always run an exported game: find its folder, read `config.ini`, play the starting scene (section 4.5) |
| `EditorApplication` | Opens the last used project |
| `build_web.bat` | Creates the layout of section 5 |
| `ProjectSerializer` | Read and write `ExportConfig`. Projects without it get the defaults. An old `ProjectDir` is ignored |
| `AssetManagerEditor` | Add `const AssetRegistry& GetAssetRegistry() const`. Make the registry serializer take any `AssetRegistry`. Loading no longer registers shaders globally |
| `AssetManagerBase` | Add `FindAssetByName(AssetType, name)`, together with scene management |
| `SceneManager` | Load scenes by handle, together with scene management |
| `MainMenuBar` | Open the export window from the existing `Project > Export` item |
| `SceneManager` | `HasUnsavedChanges()`, compares the scene with how it was loaded or saved |
| `EditorSettings` | Settings for each project |

## 9. Errors and warnings

| Case | Result |
|---|---|
| Starting scene is missing, not registered, or outside the assets folder | Error |
| Starting scene has no main camera | Warning, a script can set it (D23) |
| Runtime exe, a DLL or a needed Mono assembly is missing | Error |
| Output folder has files that aren't from an export | Error |
| Output folder is inside the assets or `resources` folder | Error |
| Output folder has another file with the name of an exported one | Error, nothing is changed |
| An exported file was changed after the last export | The export window asks. Without an answer: error, nothing is changed |
| The exported game is still running | Error, nothing is changed |
| A setting can't be written to `config.ini`, such as a line break in the name | Error |
| An asset has a name with characters such as umlauts | Warning: may not be found on a PC with another language |
| A scene references an unregistered asset | Warning |
| A used asset is registered, but its file is missing | Warning |
| A used asset is outside the assets folder | Warning, not exported |
| An asset is referenced by an absolute path, which only works on this PC | Warning |
| An asset in `m_AlwaysInclude` doesn't exist | Warning |
| Exporting Debug binaries | Warning: only runs on PCs with Visual Studio |

If copying fails halfway, `Export()` returns `false` and reports the file. The next export cleans up, so `export_manifest.yaml` has to be written *before* the files are copied, and again with the checksums at the end.

## 10. Tests

In `Testing`, with small projects made in a temporary folder:

- **`Project`:** loading a second project leaves nothing of the first in the registries. A project that fails to load leaves the first one open.
- **`ConfigFile`:** missing file, missing key, invalid value, unknown section.
- **Collector:** each arrow in the reference diagram, prefabs and scenes that reference each other, a missing asset, paths with both separators, an unused asset that must be left out.
- **Manifest:** has the starting scene, no duplicate destinations, and all destinations are relative.
- **Export:** the exported project loads from `ProjectPaths::ForGame`, with another working directory. A second export removes old files and keeps unknown ones.

By hand: run the exported game in Windows Sandbox, which has neither Visual Studio nor the repo.

## 11. Milestones

| | Content | Done when |
|---|---|---|
| **M1** Preparation, done | `Project` object, `ProjectManager`, file functions moved (4.1), `ProjectDir` removed (P2) | The editor and Runtime work as before, and the tests pass |
| **M2** Preparation, done | `EnginePaths`, `ProjectPaths`, `config.ini`, last used project (4.1, 4.3, 4.4), P3 and P4. The Runtime only runs exported games (4.5, P5) | The Runtime and the web build play `DemoScene` from the layout of section 5. `CreateGameFolder.bat` created that folder until M5 |
| **M3**, done | Data types, collector, `BuildManifest()` | Tests pass, and the manifest of `DemoScene` looks right. It has 48 assets, and a folder with only the files it lists plays the game |
| **M4**, done | `Export()`, and the checks of the output folder (`ExportFolder`) | The exported `DemoScene` runs on the dev PC with the repo folder renamed. Done without renaming it: it runs from another folder and working directory |
| **M5**, done | Export window and settings in the editor. It warns about unsaved changes and asks about changed files. `CreateGameFolder.bat` only creates the data of the web build now. The exporter refuses a folder that was made by the script, it has to be deleted once | An export needs no code changes |
| **M6**, done except for the Windows Sandbox | yaml-cpp is built for each configuration (P1), no console in Release and Dist (P6), VC++ runtime included (P7) | The game runs in Windows Sandbox. Not tried yet, it isn't enabled on the dev PC. Checked instead: Release and Dist games load no DLLs except for their own and those of Windows |
| Later | Switching projects, moving the engine files (4.2), scene management: by handle in C++, by name in C#, with the DLL search in the exporter (own document, any time after M1), `AssetManagerRuntime` and packing, an engine build without editor features (4.5), installer | |

Switching projects isn't needed for the export. M1 makes it possible, the steps in the diagram of section 4.1 can follow at any time.

## 12. Decisions

| # | Decision | Reason | Date |
|---|---|---|---|
| D1 | Preparation steps come before the exporter | The exporter would otherwise be built on paths and a `Project` class that change right after | 31 Dec 2026 |
| D2 | An exported game has fixed paths and a `config.ini` | Every subsystem can find its files without settings | 31 Dec 2026 |
| D3 | `Project` represents one project, `ResourceManager` becomes `ProjectManager` | Several projects can be in development, with switching between them | 31 Dec 2026 |
| D4 | `export_manifest.yaml` is only used until assets are packed | A packed export has a few files with known names | 31 Dec 2026 |
| D5 | Export settings are saved in `.d2sproj` | Like the graphics and physics settings | 1 Jan 2027 |
| D6 | The exported scenes are the ones found from the starting scene, without a selection in the editor | Nothing to keep up to date by hand. Handles are found in asset files, names in the script DLLs (section 7) | 1 Jan 2027 |
| D7 | All DLLs in `assets/scripts/` are exported | They are small | 1 Jan 2027 |
| D8 | The list of Mono assemblies is fixed in version 1 | Simple. To be revisited when a script needs another assembly | 1 Jan 2027 |
| D9 | Prefabs are not registered automatically for now | It doesn't affect the exporter, see below | 1 Jan 2027 |
| D10 | The three VC++ runtime DLLs are copied next to the exe | Enough for the first version. An installer may do it differently | 1 Jan 2027 |
| D11 | Debug binaries can be exported, with a warning | Helps to debug the export. The choice is one option, `ExportOptions::m_BuildConfig`, so it is easy to change or remove | 1 Jan 2027 |
| D12 | `config.ini` only has settings that a player may change | Everything else is part of the game, and stays in `project.d2sproj` | 1 Jan 2027 |
| D13 | The Editor opens the last used project | No fixed path in the code | 1 Jan 2027 |
| D14 | The Runtime always runs an exported game, decided at compile time | It is the base of the game, and has no editor layer or features | 1 Jan 2027 |
| D15 | The engine refers to scenes by handle. C# scripts can load and switch scenes by name | Names are easier for game code, and the asset manager can turn them into handles | 1 Jan 2027 |
| D16 | The Runtime is debugged with `--game-dir=<folder>`, in Debug and Release builds only | It keeps running only exported games | 1 Jan 2027 |
| D17 | An engine build without editor features comes after version 1 | Not using them is enough at first | 1 Jan 2027 |
| D18 | Opening another project asks to restart the Editor, until switching works | Prevents mixed asset registries with little work | 1 Jan 2027 |
| D19 | Order: M1, M2, the exporter, then scene management | Scene management has little effect on the exporter | 1 Jan 2027 |
| D20 | Scene names don't have to be unique, loading by name takes the first one found. Another function takes an exact identifier. Details follow with scene management | Unique paths are enough, and names stay simple | 1 Jan 2027 |
| D21 | A texture that is picked outside the assets folder is copied to `assets/textures`, and the copy is logged | All assets of a project are then in its folder, which an export needs. Later the Editor can ask how to import a file, with a setting for the default | 1 Jan 2027 |
| D22 | *Proposed while implementing M3:* the script DLLs are searched for asset paths and shader names | Scripts already load animations and shaders this way | 1 Jan 2027 |
| D23 | A starting scene without a main camera is a warning | A script can also set the main camera | 1 Jan 2027 |
| D24 | Changed files of an export are asked about each time, "keep" is the default for `config.ini` | It is the file that is edited by hand | 1 Jan 2027 |
| D25 | The Runtime keeps its console in Debug | The log is needed for debugging. In Release and Dist it can be written to a file, in cmd with `Game.exe > log.txt` | 2 Jan 2027 |

**D9, why it doesn't affect the exporter:** a prefab without a handle can't be referenced by a scene, so there is nothing to export. The opposite case, a scene that references a handle missing from the registry, is reported as a warning. No scene has that problem today.

## 13. Open questions

Questions 1 to 13 are answered, see D5 to D19.

14. **Is searching the script DLLs for scene names ok (section 7)?** Proposed: yes. The alternative is to add every scene that is loaded by name to `m_AlwaysInclude` by hand. This doesn't affect M1 to M6, it can be decided with scene management.
