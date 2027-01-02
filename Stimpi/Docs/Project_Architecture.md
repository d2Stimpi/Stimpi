# Projects and Export: Technical Documentation

- **Scope:** how a project is opened, saved and used, every path the engine works with, and how a project is exported to a playable game.
- **Code:** `Stimpi/src/Stimpi/Core/` (`Project*`, `Paths`), `Stimpi/src/Stimpi/Export/`, `Editor/src/Gui/Panels/ExportWindow`, `Runtime/src/`.
- **Date:** 2027-01-02, branch `main`.
- **Audience:** developers who change the engine or the editor, and anyone who wants to know what a path is for.

Code snippets are shortened. The file named with each snippet has the full version. The reasons behind the design are in [Ideas/ProjectExporter.md](Ideas/ProjectExporter.md).

## Contents

1. [Overview](#1-overview)
2. [Architecture](#2-architecture)
3. [Opening and saving a project](#3-opening-and-saving-a-project)
4. [Path reference](#4-path-reference)
5. [Asset paths and handles](#5-asset-paths-and-handles)
6. [Settings files](#6-settings-files)
7. [Exporting a game](#7-exporting-a-game)
8. [Finding the files a game needs](#8-finding-the-files-a-game-needs)
9. [Writing the output folder](#9-writing-the-output-folder)
10. [Running an exported game](#10-running-an-exported-game)
11. [How to](#11-how-to)
12. [Messages and what to do](#12-messages-and-what-to-do)
13. [Tests](#13-tests)
14. [Known limitations](#14-known-limitations)

---

## 1. Overview

A **project** is a `.d2sproj` file and the folders next to it. The Editor opens it. The **exporter** copies what the game needs into a new folder, together with the Runtime. That folder is the **game**, which runs without the Editor and the repo.

```mermaid
flowchart LR
    subgraph Repo["Repo, used by the Editor"]
        P["Sandbox.d2sproj<br/>assets/, resources/"]
        E["Engine files<br/>shaders, ScriptCore, Mono"]
        B["bin/...<br/>built Runtime"]
    end
    X["ProjectExporter"]
    subgraph Game["Game folder"]
        G["Game.exe, DLLs, config.ini"]
        D["data/"]
    end
    P --> X
    E --> X
    B --> X
    X --> G
    X --> D
```

Three ideas explain most of the code:

- **The same engine code runs in both places.** Only the paths differ, and they all come from `Core/Paths.h`, which has one layout for the Editor and one for a game.
- **Assets are referenced by handle, not by path.** The asset registry translates a handle to a path relative to the assets folder, so that folder can be anywhere.
- **An export first makes a list, then writes.** The list (`ExportManifest`) can be shown and checked before anything is changed on disk.

## 2. Architecture

```mermaid
classDiagram
    class ProjectManager {
        <<static>>
        +OpenProject(projectFile) bool
        +OpenGame(gameDir) bool
        +GetActiveProject() Project
        +RegisterOnProjectChangedListener(listener)
    }
    class Project {
        -path m_FilePath
        +Load(projectFile)$ Project
        +LoadGame(gameDir)$ Project
        +Save() bool
        +HasUnsavedSettings() bool
        +GetPaths() ProjectPaths
        +GetEditorAssetManager() AssetManagerEditor
    }
    class ProjectConfig {
        m_Name
        m_StartingScene
        m_AssetsSubDir
        m_ExportConfig
    }
    class ProjectPaths {
        m_AssetsDir
        m_ScriptsDir
        m_RegistryFile
        m_GraphsDir
    }
    class EnginePaths {
        m_ShadersDir
        m_CoreScript
        m_MonoDir
        m_BinDir
        +Get()$ EnginePaths
    }
    class AssetManagerEditor {
        -AssetRegistry m_AssetRegistry
        -AssetMap m_LoadedAssets
    }
    class AssetManager {
        <<static>>
        +GetAsset(handle)
        +GetEditorAssetManager()
    }

    ProjectManager o-- "0..1" Project : active
    Project *-- ProjectConfig
    Project *-- ProjectPaths
    Project *-- AssetManagerEditor
    AssetManager ..> ProjectManager : forwards to the active project
    ProjectManager ..> EnginePaths : sets it in OpenGame
```

| Class | File | Job |
|---|---|---|
| `ProjectManager` | `Core/ProjectManager` | Has the active project. There is only one, because the renderer, the script runtime and the shader and graph registries are shared by the whole process |
| `Project` | `Core/Project` | One project: its settings, paths and assets |
| `ProjectConfig` | `Core/Project.h` | The settings that are saved in the `.d2sproj` |
| `ProjectSerializer` | `Core/ProjectSerializer` | Reads and writes the `.d2sproj`. `SerializeGame` leaves out what a game doesn't need |
| `ProjectPaths` | `Core/Paths` | Where the files of a **project** are |
| `EnginePaths` | `Core/Paths` | Where the files of the **engine** are, the same for every project |
| `AssetManagerEditor` | `Asset/AssetManagerEditor` | The asset registry and the loaded assets of one project. Games use it too |
| `AssetManager` | `Asset/AssetManager` | Short access to the assets of the active project |
| `EditorSettings` | `Editor/src/EditorSettings` | Settings of the Editor on this PC (`editor.ini`) |

The export classes are in [section 7](#7-exporting-a-game).

**Getting to the project and its assets:**

```cpp
auto project = ProjectManager::GetActiveProject();             // nullptr until one is open
auto assetsDir = project->GetAssetsDir();

auto texture = AssetManager::GetAsset<Texture>(handle);        // loads it on first use
auto& metadata = AssetManager::GetEditorAssetManager()->GetAssetMetadata(handle);
```

Code that is given a certain `Project`, like the exporter, uses `project->GetEditorAssetManager()`. That project doesn't have to be the active one.

## 3. Opening and saving a project

Loading and activating are separate steps. `Project::Load` only reads files, so it is safe to call it while another project is open, for example to check a file. `ProjectManager` then makes the project active, which changes global state.

```mermaid
sequenceDiagram
    participant App as Editor or Runtime
    participant PM as ProjectManager
    participant P as Project
    participant R as Registries

    App->>PM: OpenProject(file) or OpenGame(gameDir)
    break a project is already open
        PM-->>App: false
    end
    PM->>P: Load(file) or LoadGame(gameDir)
    P->>P: read the .d2sproj
    P->>P: paths: ForEditor or ForGame
    P->>P: check the assets folder, read the registry
    P-->>PM: Project, or nullptr on failure
    opt OpenGame
        PM->>PM: EnginePaths::Set(ForGame(gameDir))
    end
    PM->>PM: project becomes the active one
    PM->>R: register its shaders and shader graphs
    PM->>App: call the project changed listeners
    PM-->>App: true
```

**What makes loading fail:** a project file that is missing or can't be read, a missing assets folder, or a broken registry. A *missing* registry is fine, a new project has none. Mistakes in the `Export` section are only logged, so the project can still be opened and repaired.

**Who opens what:**

| Application | Opens |
|---|---|
| Editor | The last used project from `editor.ini`. If there is none or it can't be opened, `../Sandbox.d2sproj` |
| Runtime | The game in its own folder, or the one from `--game-dir` |
| Testing | `../Sandbox.d2sproj`, and small projects in a temporary folder with `Project::Load` |
| Web build | The game in the root of its virtual file system |

**Switching projects isn't supported yet.** `File > Open > Project` checks the file with `Project::Load`, saves its path in `editor.ini`, and asks the user to restart the Editor.

**Saving** (`File > Save > Project`) writes three files:

| File | Written by |
|---|---|
| The `.d2sproj` | `Project::Save` |
| The asset registry | `Project::Save`, only in the Editor, and also if the project file couldn't be written. Otherwise saved scenes could use handles that are lost |
| The node graph registry | `NGraphRegistry`, called by the menu |

Scenes are saved separately, see `SceneManager::SaveScene`.

## 4. Path reference

### 4.1 Which kind of path is it?

```mermaid
flowchart TD
    Q1{"Is it the same for<br/>every project?"}
    Q1 -->|yes| EP["EnginePaths::Get()"]
    Q1 -->|no| Q2{"Does a game<br/>need it?"}
    Q2 -->|yes| PP["Project::GetPaths()"]
    Q2 -->|no| PR["Project::GetResourcesDir()<br/>only in the Editor"]
```

| | `EnginePaths` | `ProjectPaths` |
|---|---|---|
| Access | `EnginePaths::Get()` | `ProjectManager::GetActiveProject()->GetPaths()` |
| In the Editor | Relative to the **working directory** | Absolute, from the folder of the `.d2sproj` |
| In a game | Absolute, from the game folder | Absolute, from the game folder |
| Set by | `ForEditor()` at start, `ForGame()` in `OpenGame` | `Project::Load` or `Project::LoadGame` |

Because the engine paths are relative in the Editor, the Editor and Testing have to be started in a folder next to `resources/`, such as `Stimpi/Editor/`. That is the default in Visual Studio. A game can be started from any folder.

The whole layout is in one file, `Core/Paths.cpp`:

```cpp
ProjectPaths ProjectPaths::ForEditor(const std::filesystem::path& projectFilePath, const ProjectConfig& config)
{
    auto projectDir = projectFilePath.parent_path();

    ProjectPaths paths;
    paths.m_AssetsDir = projectDir / config.m_AssetsSubDir;
    paths.m_ScriptsDir = paths.m_AssetsDir / "scripts";
    paths.m_RegistryFile = projectDir / "resources" / (config.m_Name + "_Registry.d2ar");
    paths.m_GraphsDir = projectDir / "resources" / "vs";
    return paths;
}

ProjectPaths ProjectPaths::ForGame(const std::filesystem::path& gameDir)
{
    auto dataDir = gameDir / "data";

    ProjectPaths paths;
    paths.m_AssetsDir = dataDir / "assets";
    paths.m_ScriptsDir = paths.m_AssetsDir / "scripts";
    paths.m_RegistryFile = dataDir / "registry.d2ar";
    paths.m_GraphsDir = dataDir / "graphs";
    return paths;
}
```

**Rule:** don't put these paths together anywhere else. `CreateGameFolder.bat` is the exception, it has the game layout a second time for the web build and has to be changed together with `Paths.cpp`.

### 4.2 Engine paths

| Member | Editor (from the working directory) | Game | What it is, and who uses it |
|---|---|---|---|
| `m_ShadersDir` | `../resources/shaders` | `data/engine/shaders` | The engine's own shaders: default sprite and solid color shader (`Scene`), circles, lines and framebuffer (`Renderer2D`), checkerboard (`EditorLayer`). Not the shaders of the project |
| `m_CoreScript` | `../resources/scripts/Stimpi-ScriptCore.dll` | `data/engine/scripts/Stimpi-ScriptCore.dll` | The C# scripting API. Loaded by `ScriptRuntime` |
| `m_MonoDir` | `../mono/lib/mono/4.5` | `data/engine/mono` | The .NET assemblies, such as `mscorlib.dll`. Given to Mono before it starts (`ScriptRuntime::StartMono`) |
| `m_BinDir` | `../bin` | *empty* | What Visual Studio has built. Only the exporter uses it, to find the Runtime |

`GetRuntimeDir("Release")` returns `../bin/Release-x64-x86_64/Runtime`, the folder that the exe and DLLs of an export are copied from.

### 4.3 Project paths

`<project>` is the folder of the `.d2sproj`, for Sandbox `Stimpi/`.

| Member | Editor | Game | What it is, and who uses it |
|---|---|---|---|
| `m_AssetsDir` | `<project>/<AssetsSubDir>` | `data/assets` | The root of all assets. Paths in the registry are relative to it. Used by the importers, the content browser and the asset manager |
| `m_ScriptsDir` | `<assets>/scripts` | `data/assets/scripts` | The project's script DLLs, such as `Demo-Script.dll`. Loaded by `ScriptRuntime` |
| `m_RegistryFile` | `<project>/resources/<Name>_Registry.d2ar` | `data/registry.d2ar` | The asset registry: handle, type and path of each asset |
| `m_GraphsDir` | `<project>/resources/vs` | `data/graphs` | Shader graphs, `<shader handle>.egh`. Read by `ShaderImporter` and `ExecTreeRegistry`. In the Editor also the node graphs (`.ngh`) |

More paths of a `Project`:

| Function | Path | Notes |
|---|---|---|
| `GetFilePath()` | The `.d2sproj`, in a game `data/project.d2sproj` | Absolute |
| `GetProjectDir()` | The folder of the project file | Never saved, so a project can be moved |
| `GetAssetsDir()` | Same as `GetPaths().m_AssetsDir` | |
| `GetStartingScenePath()` | `<assets>/scenes/<StartingScene>` | `StartingScene` is relative to `scenes/`, such as `Demo/DemoScene.d2s` |
| `GetResourcesDir()` | `<project>/resources` | Only in the Editor, a game has no such folder |
| `GetResourcesSubdir(...)` | `resources/icons` or `resources/misc` | Only in the Editor. `misc` has temporary prefab files |
| `GetGraphsRegistryPath()` | `resources/<Name>_GraphsRegistry.d2ar` | Only in the Editor, the list of node graphs |

### 4.4 The two layouts side by side

```
Stimpi/                                  Game/
  Sandbox.d2sproj         -------------->  data/project.d2sproj      written new, without editor settings
  assets/                 -------------->  data/assets/              only the assets that are used
    scripts/*.dll         -------------->    scripts/*.dll           all of them
  resources/
    Sandbox_Registry.d2ar -------------->  data/registry.d2ar        written new, only the exported assets
    vs/<handle>.egh       -------------->  data/graphs/              only of exported shaders
    vs/<handle>.ngh                        -
    Sandbox_GraphsRegistry.d2ar            -
    shaders/              -------------->  data/engine/shaders/
    scripts/Stimpi-ScriptCore.dll ------>  data/engine/scripts/
    icons/, misc/                          -
  mono/lib/mono/4.5/      -------------->  data/engine/mono/         8 assemblies
  bin/<Config>-x64-x86_64/Runtime/
    Runtime.exe           -------------->  <GameName>.exe
    *.dll                 -------------->  *.dll
                                           config.ini                made from the export settings
                                           export_manifest.yaml      list of the exported files
```

In this repo the engine and the Sandbox project share `resources/`. Shaders, `Stimpi-ScriptCore.dll` and icons belong to the engine, the registries and `vs/` to the project. A project in another folder has its own `resources/` for the second group, and still uses the engine's files.

### 4.5 Other files and folders

| Path | Relative to | What it is |
|---|---|---|
| `editor.ini` | Working directory | Settings of the Editor on this PC, not in git |
| `imgui.ini` | Working directory | Window positions, written by ImGui |
| `tmp.d2s` | Working directory | The scene from before Play was pressed. Loaded again on Stop |
| `../resources/icons/`, `../resources/misc/fonts/` | Working directory | Icons and the font of the Editor. Written directly in `EditorResources.h` and `EditorLayer.cpp`, not in `EnginePaths` |
| `<project>/Build/Game` | | The default output folder of an export, not in git. Visual Studio starts Runtime with it |
| `config.ini` | Game folder | The settings of a game, see [section 6](#6-settings-files) |
| `export_manifest.yaml` | Game folder | The files of the last export, see [section 9](#9-writing-the-output-folder). The game doesn't read it |
| `bin/<Config>-<Platform>-x86_64/` | `Stimpi/` | Build output |
| `/data` | Root of the virtual file system | The game data in the web build |

### 4.6 From a path in a file to a file on disk

```mermaid
flowchart LR
    S["Scene<br/>AssetHandle: 7287..."] -->|handle| R["Registry<br/>textures/Level_01_004.png"]
    R -->|"m_AssetsDir / path"| ED["Editor<br/>Stimpi/assets/textures/..."]
    R -->|"m_AssetsDir / path"| GA["Game<br/>data/assets/textures/..."]
```

The scene and the path are the same in the Editor and the game. Only `m_AssetsDir` is different.

## 5. Asset paths and handles

The registry is a YAML file with one entry for each asset:

```yaml
AssetRegistry:
  Asset:
    Handle: 7287444439292230160
    Metadata:
      AssetType: TEXTURE
      FilePath: textures\Level_01_004.png
```

- **Paths are saved relative to the assets folder.** `RegisterAsset` also accepts an absolute path, for example from a file dialog, and converts it. It refuses a file outside of the assets folder.
- **Older registries can have absolute paths.** They are converted when the registry is loaded, if the file is in the assets folder.
- **Registering a file twice returns the same handle.**
- **A texture from elsewhere is copied into the project** by `TextureImporter::ImportTextureFile`, to `assets/textures/`. If another file with that name exists, the copy gets a number, such as `wall_1.png`. A file with the same content is used again.

```cpp
// From Editor/src/Gui/Panels/SceneHierarchyWindow.cpp, after the user has chosen a file
AssetHandle handle = TextureImporter::ImportTextureFile(*AssetManager::GetEditorAssetManager(), filePath);
```

Scripts use names instead of handles:

| C# call | Name | Looked up in |
|---|---|---|
| `AddAnimation("animations\\explosion01.anim")` | Path relative to the assets folder | Asset registry |
| `SetMaterial("shader2.shader")` | File name of a shader | `ShaderRegistry`. If two shaders have the same file name, only the first one is found |

## 6. Settings files

| File | Has | Written by | In git |
|---|---|---|---|
| `<Name>.d2sproj` | Settings of the project and of its export | `File > Save > Project` | Yes |
| `editor.ini` | Last project, export folder and configuration | Editor | No |
| `config.ini` | Window settings of a game | Exporter, then the player | No |

### The project file

```yaml
Project:
  Name: Sandbox
  StartingScene: Demo/DemoScene.d2s     # relative to assets/scenes
  AssetsSubDir: assets                  # relative to the project file
  Graphics: ...
  Physics: ...
  SortingLayers: ...
  Export:
    GameName: Game                      # the name of the exe, and the window title
    AlwaysInclude:                      # relative to the assets folder
      - animations/boss.anim
    GameConfig:                         # becomes config.ini
      Window:
        Width: 1280
```

`data/project.d2sproj` in a game has no `AssetsSubDir` and no `Export`, because its folder layout is fixed.

**Careful with `Name`:** it is a part of the names of both registry files. After changing it by hand, rename `<Name>_Registry.d2ar` and `<Name>_GraphsRegistry.d2ar` too. Otherwise the project opens with an empty registry, and saving it writes a new one.

### editor.ini

What depends on the PC isn't saved in the project, but here:

```ini
[Editor]
LastProject=C:\Games\Demo\Demo.d2sproj

[Project C:\Games\Demo\Demo.d2sproj]
ExportBuildConfig=Release
ExportDir=C:\Games\Demo\Build\Game
```

### config.ini

```ini
[Game]
Name=Game

[Window]
Fullscreen=false
Height=720
VSync=true
Width=1280
```

The exporter writes every setting, also those with the default value, so a player can find them. If the file, a key or a valid value is missing, the game uses the default (`RuntimeConfig.cpp`, `ConfigFile`). Lines that start with `;` or `#` are comments.

## 7. Exporting a game

### 7.1 Classes

```mermaid
classDiagram
    class ExportWindow {
        -ExportOptions m_Options
        -ExportManifest m_Manifest
    }
    class ExportOptions {
        m_OutputDir
        m_BuildConfig
        m_MonoDir
    }
    class ProjectExporter {
        +BuildManifest() ExportManifest
        +Export(manifest) bool
        +GetError() string
    }
    class ExportManifest {
        m_Files
        m_Registry
        m_ChangedFiles
        m_Warnings
        m_Errors
    }
    class AssetDependencyCollector {
        +AddRoot(asset, referencedBy) bool
        +AddScript(dll)
        +Collect(manifest)
    }
    class ExportFolder {
        +GetChangedFiles()
        +KeepFile(file)
        +ReplaceFile(file)
        +Prepare(files)
        +AddFile(file) path
        +Finish()
    }

    ExportWindow --> ProjectExporter
    ExportWindow *-- ExportOptions
    ExportWindow *-- ExportManifest
    ProjectExporter ..> ExportManifest : creates, writes
    ProjectExporter ..> AssetDependencyCollector : finds assets
    ProjectExporter ..> ExportFolder : manages the output
    AssetDependencyCollector ..> ExportManifest : adds to
```

| Class | Job |
|---|---|
| `ExportWindow` | `Project > Export`: settings, preview and questions. Has no export logic of its own |
| `ProjectExporter` | Decides what a game consists of, and writes it |
| `ExportManifest` | The result of the search: files, registry, warnings and errors. Only data |
| `AssetDependencyCollector` | Follows references from the starting scene to every asset that is used |
| `ExportFolder` | Protects the output folder. Deletes only what an earlier export wrote |

Without the window, an export is:

```cpp
ExportOptions options;
options.m_OutputDir = "C:/Games/Demo";
options.m_BuildConfig = ExportBuildConfig::Release;

ProjectExporter exporter(ProjectManager::GetActiveProject(), options);
ExportManifest manifest = exporter.BuildManifest();     // only reads

if (!exporter.Export(manifest))                         // writes, fails if the manifest has errors
    ST_ERROR("{}", exporter.GetError());
```

### 7.2 The whole export

```mermaid
flowchart TD
    A["User clicks Export"] --> B["BuildManifest() again,<br/>files can have changed"]
    B --> C{{"Errors?"}}
    C -->|yes| C1["Show them, stop"]
    C -->|no| D{{"Open scene is exported<br/>and has unsaved changes?"}}
    D -->|yes| D1{{"Ask the user"}}
    D1 -->|Cancel| Z["Stop"]
    D1 -->|Save and export| D2["Save the scene,<br/>BuildManifest() again"]
    D1 -->|Export without them| E
    D2 --> E
    D -->|no| E{{"Files of the last export<br/>were changed?"}}
    E -->|yes| E1{{"Ask for each:<br/>Keep or Replace"}}
    E1 -->|Cancel| Z
    E1 -->|Export| F
    E -->|no| F["Export(manifest)"]
    F --> G["Show the folder,<br/>or the error"]
```

1. **The list is made again on every click**, because files can have changed since the window was opened.
2. **Errors stop the export, warnings don't.** The button is disabled as long as there are errors, and while the scene is played.
3. **Scenes are exported from their files.** Unsaved changes in the open scene would be missing, so the window asks. It only does this if the scene is a part of the export.
4. **Project settings are exported from memory.** Unsaved ones are included, and the window shows a hint.
5. **Changed files:** if someone edited `config.ini` in the output folder, a new export would overwrite it. The window suggests to keep `config.ini` and to replace everything else.

### 7.3 Building the manifest

```mermaid
flowchart TD
    S1["AddAssets<br/>scenes, textures, scripts..."] --> S2["AddEngineResources<br/>shaders, ScriptCore"]
    S2 --> S3["AddMono<br/>8 .NET assemblies"]
    S3 --> S4["AddBinaries<br/>exe and DLLs"]
    S4 --> S5["CheckGameConfig<br/>can config.ini be written?"]
    S5 --> S6["CheckOutputDir<br/>usable? changed files?"]
    S6 --> M["ExportManifest"]
```

Each step adds files, or a message. Each file has its source, its destination in the game, and what uses it:

```cpp
struct ExportFile
{
    ExportFileType m_Type = ExportFileType::Asset;  // Binary, Asset, EngineResource, Script or Mono
    std::filesystem::path m_Source;                 // absolute
    std::filesystem::path m_Destination;            // relative to the output dir
    std::string m_ReferencedBy;                     // the first asset or script DLL that uses it
};
```

Source and destination use the two layouts of section 4. `ForGame({})`, with an empty game folder, gives relative destinations:

```cpp
// ProjectExporter::AddMono
auto monoDir = m_Options.m_MonoDir.empty() ? EnginePaths::Get().m_MonoDir : m_Options.m_MonoDir;
for (auto& assembly : s_MonoAssemblies)
    AddRequiredFile(manifest, ExportFileType::Mono, monoDir / assembly, EnginePaths::ForGame({}).m_MonoDir / assembly);
```

### 7.4 Build configurations

The exporter doesn't build anything. It copies the Runtime that is in `bin/`.

| | Debug | Release | Dist |
|---|---|---|---|
| `Runtime.exe`, `Stimpi.dll`, `SDL2.dll`, `yaml-cpp.dll` | Yes | Yes | Yes |
| VC++ runtime (`msvcp140.dll`, `vcruntime140.dll`, `vcruntime140_1.dll`) | No | Yes | Yes |
| Runs on a PC without Visual Studio | **No**, with a warning | Yes | Yes |
| Console window | Yes | No | No |
| `--game-dir` argument | Yes | Yes | No |

The VC++ runtime is copied from Visual Studio to `bin/` when Runtime is built (`Runtime/premake5.lua`). Microsoft doesn't allow distributing the debug version.

## 8. Finding the files a game needs

`AssetDependencyCollector` starts with the starting scene and the always included assets, and follows every reference:

```mermaid
flowchart TD
    R["Starting scene<br/>Always included assets"] --> Q["Waiting list"]
    Q --> N{"Next asset"}
    N --> V["Add it to the manifest<br/>and to the game's registry"]
    V --> T{"Type?"}
    T -->|scene, prefab, animation| Y["Search the YAML file"]
    T -->|shader| G["Add its graph .egh,<br/>search that too"]
    T -->|texture| N
    Y -->|new assets| Q
    G -->|new assets| Q
    N -->|list is empty| S{"Scripts searched?"}
    S -->|no| D["Search the text in<br/>all script DLLs"]
    D -->|new assets| Q
    S -->|yes| E["Done"]
```

**It reads files without loading them.** Each value in a YAML file is compared with the registry. The collector doesn't know any component, so a new one with an asset handle works without changes here.

| Value in the file | Result |
|---|---|
| A handle in the registry | The asset is added |
| The path of a registered asset | The asset is added |
| An unknown number, and the key is `Shader` or ends in `Handle` | Warning: the asset is not registered |
| Looks like an asset path, such as `a.png`, but isn't registered | Warning, except for the key `Tag`, which is a name |

**Scripts:** all DLLs in `assets/scripts/` are exported. `ReadScriptStrings` reads the text literals from a DLL, without Mono. A text that is the path of a registered asset, or the file name of a registered shader, adds that asset.

```csharp
AddAnimation("animations\\explosion01.anim");       // found
AddAnimation("animations\\" + name + ".anim");      // not found: add it to the always included assets
```

The search can find more than the game needs, which only makes the game larger. It can miss assets whose name is put together in code. `AlwaysInclude` is for those.

For `DemoScene`, the Release export has 74 files in the manifest, 48 of them registered assets, and is about 22 MB in size.

## 9. Writing the output folder

`ExportFolder` makes sure that an export never deletes files it doesn't know. `export_manifest.yaml` in the game folder lists every file that was written, with its checksum:

```yaml
ExportManifest:
  Files:
    - Path: data/assets/scripts/Demo-Script.dll
      Checksum: 1f6166c3423b4351
```

```mermaid
sequenceDiagram
    participant E as ProjectExporter
    participant F as ExportFolder
    participant D as Output folder

    E->>F: ExportFolder(dir)
    F->>D: read export_manifest.yaml, compare checksums
    Note over E: check that all source files exist
    E->>F: KeepFile / ReplaceFile for each changed file
    E->>F: Prepare(new files)
    F->>F: check for conflicts
    F->>D: delete the files of the last export
    F->>D: write the new list, without checksums
    loop each file that isn't kept
        E->>F: AddFile(file)
        F-->>E: absolute path
        E->>D: copy
    end
    E->>D: write project.d2sproj, registry.d2ar, config.ini
    E->>F: Finish()
    F->>D: write the list with checksums
```

**Which folders can be used:**

```mermaid
flowchart TD
    A{"Folder exists?"} -->|no| OK["Can be used"]
    A -->|yes| B{"Has export_manifest.yaml?"}
    B -->|yes| OK
    B -->|no| C{"Is empty?"}
    C -->|yes| OK
    C -->|no| NO["Refused"]
```

A folder inside of the project's `assets/` or `resources/` is refused too, as the game would become a part of the project.

**What is safe, and why:**

- **Checks come first.** Missing files, conflicts and undecided changes are found before anything is deleted, so the last export stays.
- **A running game stops the export.** The exe and DLLs are deleted first. If Windows refuses that, the data is still there.
- **Your own files stay.** Files that aren't in the list, such as saved games, are never deleted or replaced. If one is in the way, the export stops.
- **The list isn't trusted.** Paths that lead out of the folder are refused, also through a link.
- **An interrupted export can be repeated.** The new list is written before the first copy, so the next export knows what to delete.
- **A kept file is reported again next time.** Its old checksum stays in the list.

## 10. Running an exported game

```mermaid
flowchart TD
    A["Game.exe"] --> B["GetGameDir()<br/>folder of the exe,<br/>or --game-dir"]
    B --> C["Read config.ini"]
    C --> D["ProjectManager::OpenGame(gameDir)"]
    D --> E["Create the window, OpenGL and Mono"]
    E --> F["RuntimeLayer: load the starting scene, play"]
    D -->|no project| X["Error message, exit"]
    E -->|no OpenGL 3.3, no mscorlib.dll| X
    F -->|scene can't be loaded| X
```

```cpp
// Runtime/src/RuntimeApplication.cpp
Application* CreateApplication()
{
    auto gameDir = GetGameDir();
    Window::SetWindowConfiguration(ReadWindowConfiguration(gameDir / "config.ini"));

    if (!ProjectManager::OpenGame(gameDir))
        throw std::runtime_error("No game found. Export one in the Editor, Project > Export");

    return new RuntimeApplication();
}
```

- **The order matters.** The window needs its settings, and `ScriptRuntime` needs the paths, so both are set before the application is created.
- **The Runtime only plays exported games**, never a `.d2sproj` of the repo.
- **Errors at the start are shown in a message box** (`Core/EntryPoint.h`), because Release and Dist have no console. Errors while playing are shown the same way, except in Debug, where the debugger should stop.
- **The log can be written to a file:** `Game.exe > log.txt` in cmd, `.\Game.exe | Out-File log.txt` in PowerShell.

**The web build** doesn't use the exporter. `build_web.bat` calls `CreateGameFolder.bat data <folder>`, which copies the whole `assets/` folder of Sandbox into the same `data/` layout. The engine files for Mono are missing there, because .NET brings its own.

## 11. How to

**Export and debug a game in Visual Studio**

1. Build the solution in the configuration you need.
2. In the Editor, open `Project > Export`, keep the default folder `Build/Game`, and export.
3. Set `Runtime` as the start project and run it. It is started with `--game-dir=../Build/Game`.
4. Export again after changing an asset.

**Add a path**

1. Decide with [section 4.1](#41-which-kind-of-path-is-it) whether it belongs to `EnginePaths` or `ProjectPaths`, and add a member.
2. Set it in `ForEditor` **and** `ForGame` in `Paths.cpp`.
3. If a game needs the files, add them to the manifest in `ProjectExporter`, with `ForGame({})` for the destination.
4. If the web build needs them, add them to `CreateGameFolder.bat`.
5. Extend `ProjectExporterTest`. `MinimalGame` checks the exact number of files.

**Add a setting to config.ini**

1. Read it in `ReadWindowConfiguration` (`Runtime/src/RuntimeConfig.cpp`), with a default value.
2. Add its default to `ProjectExporter::CreateGameConfig`, so it is in every exported file.
3. To edit it in the Editor, add it to `ExportWindow::GameSettings`.

**Add a project setting**

1. Add it to `ProjectConfig`, and to both directions in `ProjectSerializer`.
2. If a game doesn't need it, write it only `if (!isGame)`.

**Add an asset type that references others**

1. Add its extension to `AssetUtils::GetAssetType`.
2. If the file is YAML, add the type to the `switch` in `AssetDependencyCollector::CollectAsset`, next to `SCENE`. End the keys of handles with `Handle`, so a missing asset gives a warning.

## 12. Messages and what to do

| Message | Cause | Solution |
|---|---|---|
| `File not found: ...\Runtime.exe` | This configuration isn't built | Build `Runtime`, or choose another configuration |
| `The output folder has files that are not from an export` | The folder has other files, or was made by an old version of `CreateGameFolder.bat` | Choose another folder, or delete it |
| `Failed to delete ... Is the game still running?` | The game is open | Close it and export again |
| `The starting scene is not a registered asset` | The scene isn't in the registry | Register it in the content browser, then save the project |
| `The starting scene has no main camera` | A warning. Nothing is shown, unless a script sets the camera | Set `IsMain` on a camera |
| `... is used by ..., but the file doesn't exist` | A warning. The asset was moved or deleted | Repair the reference |
| `... uses ..., which is not a registered asset` | A warning. A script names an asset that isn't registered | Register it, or ignore the message if the text isn't an asset |
| `No game found. Export one in the Editor` | The Runtime was started without a game | Export first, or use `--game-dir` |
| `Can't open ..., another project is already open` | Projects can't be switched | Restart the Editor |

## 13. Tests

| File | Covers |
|---|---|
| `ProjectTest.cpp` | Loading, moving and saving projects, two projects at the same time, paths in the registry, the layout of a game |
| `ProjectExporterTest.cpp` | Finding assets, errors and warnings, writing, keeping and replacing files, failed exports, and an export of Sandbox in each built configuration |
| `ConfigFileTest.cpp` | Reading and writing `.ini` files |
| `FileSystemTest.cpp` | Comparing files |

Run from `Stimpi/Testing/`:

```powershell
..\bin\Debug-x64-x86_64\Testing\Testing.exe --gtest_filter=Project*:*Export*:ConfigFileTest.*
```

Not covered by tests: `ProjectManager::OpenGame`, `RuntimeLayer`, `EditorSettings` and the export window.

## 14. Known limitations

- **Projects can't be switched** without restarting the Editor. The "project changed" listener of the Editor is registered after the project was opened, so it is never called yet.
- **`AssetManagerRuntime` is a stub.** A game uses `AssetManagerEditor`, and its assets are loose files.
- **Scene names in scripts aren't searched.** A scene that only a script loads has to be always included.
- **Characters outside of the Windows code page** in folder or asset names can keep a game from finding its files. The exporter refuses such a folder, and warns about asset names that aren't ASCII.
- **Only the platform `x64` can be exported**, `GetRuntimeDir` doesn't know `x64-NoDomain`.
- **Windows outside of 16:9** show a stretched image.
- **Not tested on another PC** or in Windows Sandbox so far. On the dev PC, Release and Dist games load only their own DLLs and those of Windows.
